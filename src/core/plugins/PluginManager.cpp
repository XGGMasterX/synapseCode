#include "synapse/core/plugins/PluginManager.hpp"
#include "synapse/core/platform/PlatformUtils.hpp"

#include <algorithm>
#include <cstdlib>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace synapse::core::plugins {

namespace {

void* openDynamicLibrary(const std::filesystem::path& path, std::string* outError) {
#ifdef _WIN32
    HMODULE mod = ::LoadLibraryW(path.c_str());
    if (mod == nullptr && outError != nullptr) {
        *outError = "LoadLibraryW failed with code " + std::to_string(::GetLastError());
    }
    return reinterpret_cast<void*>(mod);
#else
    void* handle = ::dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr && outError != nullptr) {
        const char* err = ::dlerror();
        *outError = err != nullptr ? err : "dlopen failed";
    }
    return handle;
#endif
}

void* resolveDynamicSymbol(void* handle, const char* symbol) {
#ifdef _WIN32
    return reinterpret_cast<void*>(::GetProcAddress(reinterpret_cast<HMODULE>(handle), symbol));
#else
    return ::dlsym(handle, symbol);
#endif
}

void closeDynamicLibrary(void* handle) {
    if (handle == nullptr) {
        return;
    }
#ifdef _WIN32
    ::FreeLibrary(reinterpret_cast<HMODULE>(handle));
#else
    ::dlclose(handle);
#endif
}

}

struct PluginManager::LoadedModule {
    void* handle{nullptr};
    LoadedPluginInfo info;
    SynapsePluginExecuteFn executeFn{nullptr};
    SynapsePluginShutdownFn shutdownFn{nullptr};

    ~LoadedModule() {
        if (shutdownFn != nullptr) {
            shutdownFn();
        }
        if (handle != nullptr) {
            closeDynamicLibrary(handle);
        }
    }
};

namespace {

class PluginCommandAxTool final : public ax::IAgentTool {
public:
    PluginCommandAxTool(PluginManager& manager, PluginCommandInfo cmd)
        : manager_(manager), cmd_(std::move(cmd)) {}

    ax::AgentToolSpec spec() const override {
        return ax::AgentToolSpec{
            "plugin." + cmd_.fullId,
            "plugin",
            cmd_.description.empty() ? cmd_.title : cmd_.description,
            {{"type", "object"}, {"properties", nlohmann::json::object()}},
        };
    }

    ax::AgentResult execute(const nlohmann::json& args) override {
        const auto res = manager_.executeCommand(cmd_.pluginId, cmd_.commandId, args.dump());
        if (!res.ok) {
            return ax::AgentResult::failure(res.error);
        }
        return ax::AgentResult::success({{"plugin", cmd_.pluginId}, {"command", cmd_.commandId}, {"executed", true}});
    }

private:
    PluginManager& manager_;
    PluginCommandInfo cmd_;
};

}

PluginManager::PluginManager(
    const filesystem::IFileSystem& fileSystem,
    project::WorkspaceService& workspaceService,
    editor::EditorService& editorService,
    diff::AgentChangeReviewService* reviewService,
    ax::AgentToolRegistry* toolRegistry)
    : fileSystem_(fileSystem),
      workspaceService_(workspaceService),
      editorService_(editorService),
      reviewService_(reviewService),
      toolRegistry_(toolRegistry) {}

PluginManager::~PluginManager() {
    unloadAll();
}

std::vector<std::filesystem::path> PluginManager::defaultSearchDirectories(const std::filesystem::path& workspaceRoot) {
    std::vector<std::filesystem::path> dirs;
    if (!workspaceRoot.empty()) {
        dirs.push_back(workspaceRoot / ".synapsecode" / "plugins");
        dirs.push_back(workspaceRoot / ".local" / "plugins");
    }
    if (const auto home = platform::homeDirectory(); !home.empty()) {
        dirs.push_back(home / ".config" / "synapsecode" / "plugins");
    }
#ifdef _WIN32
    if (const char* appData = std::getenv("APPDATA"); appData != nullptr && appData[0] != '\0') {
        dirs.push_back(std::filesystem::path(appData) / "SynapseCode" / "plugins");
    }
#endif
    return dirs;
}

bool PluginManager::hostSetDocumentContent(void* handle, const char* path, const char* content, size_t len) {
    auto* self = static_cast<PluginManager*>(handle);
    if (self == nullptr || content == nullptr) {
        return false;
    }
    const std::string updated(content, len);
    if (path != nullptr && path[0] != '\0') {
        const auto* active = self->editorService_.activeDocument();
        if (active == nullptr || active->path().generic_string() != std::string(path)) {
            if (!self->editorService_.openFile(path)) {
                return false;
            }
        }
    }
    if (self->editorService_.activeDocument() == nullptr) {
        return false;
    }
    if (self->editorService_.activeDocument()->content() == updated) {
        return true;
    }
    return self->editorService_.applyEdit(updated, "plugin");
}

bool PluginManager::hostStageAgentReview(
    void* handle,
    const char* path,
    const char* content,
    size_t len,
    const char* source) {
    auto* self = static_cast<PluginManager*>(handle);
    if (self == nullptr || path == nullptr || content == nullptr) {
        return false;
    }
    const std::string updated(content, len);
    if (self->reviewService_ == nullptr) {
        return hostSetDocumentContent(handle, path, content, len);
    }
    std::string base;
    if (const auto* active = self->editorService_.activeDocument();
        active != nullptr && active->path().generic_string() == std::string(path)) {
        base = active->content();
    } else {
        base = self->fileSystem_.readText(path).value_or("");
    }
    self->reviewService_->stageAgentChange(path, base, updated, source != nullptr ? source : "plugin");
    self->editorService_.openFile(path);
    return true;
}

void PluginManager::hostLogMessage(void* handle, const char* message) {
    auto* self = static_cast<PluginManager*>(handle);
    if (self != nullptr && message != nullptr) {
        self->lastLog_ = message;
    }
}

bool PluginManager::loadLibrary(const std::filesystem::path& libraryPath, std::string* outError) {
    void* handle = openDynamicLibrary(libraryPath, outError);
    if (handle == nullptr) {
        return false;
    }

    auto abiFn = reinterpret_cast<SynapsePluginAbiVersionFn>(resolveDynamicSymbol(handle, "synapse_plugin_abi_version"));
    auto descFn = reinterpret_cast<SynapsePluginDescribeFn>(resolveDynamicSymbol(handle, "synapse_plugin_describe"));
    auto initFn = reinterpret_cast<SynapsePluginInitFn>(resolveDynamicSymbol(handle, "synapse_plugin_init"));
    auto countFn = reinterpret_cast<SynapsePluginCommandCountFn>(resolveDynamicSymbol(handle, "synapse_plugin_command_count"));
    auto cmdAtFn = reinterpret_cast<SynapsePluginCommandAtFn>(resolveDynamicSymbol(handle, "synapse_plugin_command_at"));
    auto execFn = reinterpret_cast<SynapsePluginExecuteFn>(resolveDynamicSymbol(handle, "synapse_plugin_execute"));
    auto shutdownFn = reinterpret_cast<SynapsePluginShutdownFn>(resolveDynamicSymbol(handle, "synapse_plugin_shutdown"));

    if (abiFn == nullptr || descFn == nullptr || initFn == nullptr ||
        countFn == nullptr || cmdAtFn == nullptr || execFn == nullptr || shutdownFn == nullptr) {
        closeDynamicLibrary(handle);
        if (outError != nullptr) {
            *outError = "Missing required plugin ABI symbols";
        }
        return false;
    }

    if (abiFn() != SYNAPSE_PLUGIN_ABI_VERSION) {
        closeDynamicLibrary(handle);
        if (outError != nullptr) {
            *outError = "Incompatible plugin ABI version";
        }
        return false;
    }

    const SynapsePluginDescriptor* desc = descFn();
    if (desc == nullptr || desc->abiVersion != SYNAPSE_PLUGIN_ABI_VERSION || desc->id == nullptr) {
        closeDynamicLibrary(handle);
        if (outError != nullptr) {
            *outError = "Invalid plugin descriptor";
        }
        return false;
    }

    const std::string pluginId = desc->id;
    for (const auto& existing : modules_) {
        if (existing->info.id == pluginId) {
            closeDynamicLibrary(handle);
            return false;
        }
    }

    const SynapseHostCallbacks host{
        this,
        &PluginManager::hostSetDocumentContent,
        &PluginManager::hostStageAgentReview,
        &PluginManager::hostLogMessage,
    };
    if (!initFn(&host)) {
        closeDynamicLibrary(handle);
        if (outError != nullptr) {
            *outError = "Plugin initialization failed";
        }
        return false;
    }

    auto mod = std::make_unique<LoadedModule>();
    mod->handle = handle;
    mod->executeFn = execFn;
    mod->shutdownFn = shutdownFn;
    mod->info.id = pluginId;
    mod->info.name = desc->name != nullptr ? desc->name : pluginId;
    mod->info.version = desc->version != nullptr ? desc->version : "0.1.0";
    mod->info.description = desc->description != nullptr ? desc->description : "";
    mod->info.libraryPath = libraryPath;

    const size_t cmdCount = countFn();
    for (size_t i = 0; i < cmdCount; ++i) {
        const SynapseCommandSpec* spec = cmdAtFn(i);
        if (spec == nullptr || spec->id == nullptr) {
            continue;
        }
        PluginCommandInfo cmdInfo;
        cmdInfo.pluginId = pluginId;
        cmdInfo.commandId = spec->id;
        cmdInfo.fullId = pluginId + "." + cmdInfo.commandId;
        cmdInfo.title = spec->title != nullptr ? spec->title : cmdInfo.commandId;
        cmdInfo.description = spec->description != nullptr ? spec->description : "";
        cmdInfo.shortcutHint = spec->shortcutHint != nullptr ? spec->shortcutHint : "";
        if (toolRegistry_ != nullptr) {
            toolRegistry_->registerTool(std::make_unique<PluginCommandAxTool>(*this, cmdInfo));
        }
        mod->info.commands.push_back(std::move(cmdInfo));
    }

    modules_.push_back(std::move(mod));
    return true;
}

std::size_t PluginManager::discoverAndLoad(const std::vector<std::filesystem::path>& searchDirs) {
    std::size_t loadedCount = 0;
    for (const auto& root : searchDirs) {
        std::error_code ec;
        if (!std::filesystem::is_directory(root, ec)) {
            continue;
        }
        for (auto it = std::filesystem::recursive_directory_iterator(
                 root, std::filesystem::directory_options::skip_permission_denied, ec);
             !ec && it != std::filesystem::recursive_directory_iterator();
             it.increment(ec)) {
            if (it.depth() > 3) {
                it.disable_recursion_pending();
                continue;
            }
            if (it->is_regular_file(ec) && it->path().extension() == platform::sharedLibraryExtension()) {
                if (loadLibrary(it->path())) {
                    ++loadedCount;
                }
            }
        }
    }
    return loadedCount;
}

void PluginManager::unloadAll() {
    modules_.clear();
}

std::vector<LoadedPluginInfo> PluginManager::loadedPlugins() const {
    std::vector<LoadedPluginInfo> out;
    out.reserve(modules_.size());
    for (const auto& m : modules_) {
        out.push_back(m->info);
    }
    return out;
}

std::vector<PluginCommandInfo> PluginManager::allCommands() const {
    std::vector<PluginCommandInfo> out;
    for (const auto& m : modules_) {
        for (const auto& c : m->info.commands) {
            out.push_back(c);
        }
    }
    return out;
}

PluginExecutionResult PluginManager::executeCommand(
    const std::string& pluginId,
    const std::string& commandId,
    const std::string& argsJson) {
    for (const auto& mod : modules_) {
        if (mod->info.id != pluginId) {
            continue;
        }
        const auto* doc = editorService_.activeDocument();
        SynapseDocumentView view{};
        std::string pathStr;
        if (doc != nullptr) {
            pathStr = doc->path().generic_string();
            view.path = pathStr.c_str();
            view.languageId = doc->languageId().c_str();
            view.content = doc->content().c_str();
            view.contentLength = doc->content().size();
        } else {
            view.path = "";
            view.languageId = "plaintext";
            view.content = "";
            view.contentLength = 0;
        }
        view.tabSize = workspaceService_.config().tabSize;

        char errBuf[512] = {0};
        const bool ok = mod->executeFn(
            commandId.c_str(),
            &view,
            argsJson.c_str(),
            errBuf,
            sizeof(errBuf));
        return PluginExecutionResult{ok, ok ? "" : std::string(errBuf)};
    }
    return PluginExecutionResult{false, "Plugin not loaded: " + pluginId};
}

PluginExecutionResult PluginManager::executeActiveFormat() {
    for (const auto& mod : modules_) {
        for (const auto& cmd : mod->info.commands) {
            if (cmd.commandId == "format") {
                return executeCommand(mod->info.id, cmd.commandId);
            }
        }
    }
    return PluginExecutionResult{false, "No formatting plugin command loaded"};
}

}
