#include "synapse/cli/CliDispatcher.hpp"
#include "synapse/core/ipc/UnixSocketIpc.hpp"

#include <sstream>

namespace synapse::cli {

CliDispatcher::CliDispatcher(
    core::project::WorkspaceService& workspaceService,
    core::ax::AgentToolRegistry& toolRegistry,
    const core::ipc::IIpcClient* ipcClient)
    : workspaceService_(workspaceService),
      toolRegistry_(toolRegistry),
      ipcClient_(ipcClient) {}

core::ax::AgentResult CliDispatcher::executeTool(
    const std::string& toolName,
    const nlohmann::json& args,
    const std::filesystem::path& workspaceRoot,
    bool offline) {
    if (!offline && ipcClient_ != nullptr && !workspaceRoot.empty()) {
        std::error_code ec;
        const auto canon = std::filesystem::weakly_canonical(workspaceRoot, ec);
        const auto sockPath = core::ipc::UnixSocketIpcServer::defaultSocketPath(ec ? workspaceRoot : canon);
        const auto ipcResp = ipcClient_->sendRequest(sockPath, {
            {"method", "ax.exec"},
            {"tool", toolName},
            {"args", args},
        });
        if (ipcResp.has_value() && ipcResp->is_object()) {
            return core::ax::AgentResult{
                ipcResp->value("ok", false),
                ipcResp->contains("data") ? (*ipcResp)["data"] : nlohmann::json::object(),
                ipcResp->value("error", ""),
            };
        }
    }
    return toolRegistry_.execute(toolName, args);
}

std::string CliDispatcher::usageText() {
    return
        "SynapseCode CLI\n"
        "\n"
        "Usage:\n"
        "  synapse-cli inspect [path] [--project-root dir] [--json] [--offline]\n"
        "  synapse-cli targets [path] [--executables] [--no-tests] [--project-root dir] [--json]\n"
        "  synapse-cli artifacts [path] [--project-root dir] [--json]\n"
        "  synapse-cli plan [configure|build|run|test] [path] [--project-root dir] [--json]\n"
        "  synapse-cli tree [path] [--depth N] [--json]\n"
        "  synapse-cli read <file> [--start N] [--end M] [--workspace path] [--json]\n"
        "  synapse-cli patch <file> --old <text> --new <text> [--workspace path] [--json] [--offline]\n"
        "  synapse-cli search <query> [path] [--subpath dir] [--limit N] [--json]\n"
        "  synapse-cli config get [key] [--workspace path] [--json]\n"
        "  synapse-cli config set <key> <value> [--workspace path] [--json] [--offline]\n"
        "  synapse-cli toolchain [path] [--project-root dir] [--json]\n"
        "  synapse-cli configure|build|run|test [path] [--project-root dir] [--json] [--offline]\n"
        "  synapse-cli git status|branches [path] [--workspace path] [--json]\n"
        "  synapse-cli git diff <file> [--workspace path] [--json]\n"
        "  synapse-cli github prs|issues [path] [--workspace path] [--json]\n"
        "  synapse-cli ax manifest [--workspace path] [--offline]\n"
        "  synapse-cli ax exec <tool> [--args '<json>'] [--workspace path] [--offline]\n"
        "  synapse-cli ax repl [--workspace path] [--offline]\n";
}

nlohmann::json CliDispatcher::parseScalarOrJson(const std::string& raw) {
    try {
        return nlohmann::json::parse(raw);
    } catch (const nlohmann::json::exception&) {
        return nlohmann::json(raw);
    }
}

std::string CliDispatcher::formatInspectHuman(const nlohmann::json& data) {
    const auto& proj = data["project"];
    std::ostringstream out;
    out << "Project:      " << proj.value("projectName", "") << "\n";
    out << "Workspace:    " << data.value("workspaceRoot", proj.value("rootPath", "")) << "\n";
    out << "Build Root:   " << data.value("projectRoot", proj.value("rootPath", "")) << "\n";
    out << "Ecosystem:    " << proj.value("ecosystem", "Unknown") << "\n";
    out << "Build System: " << proj.value("buildSystem", "Unknown") << "\n";
    if (!proj.value("languageStandard", "").empty()) {
        out << "Standard:     " << proj.value("languageStandard", "") << "\n";
    }
    if (!proj.value("version", "").empty()) {
        out << "Version:      " << proj.value("version", "") << "\n";
    }
    if (data.contains("config") && data["config"].is_object()) {
        out << "ActiveTarget: " << data["config"].value("activeTarget", "") << "\n";
    }
    if (proj.contains("targets") && proj["targets"].is_array() && !proj["targets"].empty()) {
        out << "Targets (" << proj["targets"].size() << "):\n";
        std::size_t shown = 0;
        for (const auto& t : proj["targets"]) {
            if (++shown > 20) {
                out << "  ... (" << (proj["targets"].size() - 20) << " more; use 'synapse-cli targets')\n";
                break;
            }
            out << "  - " << t.value("name", "") << " (" << t.value("kind", "") << ")\n";
        }
    }
    if (proj.contains("dependencies") && proj["dependencies"].is_array() && !proj["dependencies"].empty()) {
        out << "Dependencies:\n";
        for (const auto& d : proj["dependencies"]) {
            out << "  - " << d.value("name", "");
            if (!d.value("version", "").empty()) {
                out << " [" << d.value("version", "") << "]";
            }
            out << " (" << d.value("scope", "") << ")\n";
        }
    }
    return out.str();
}

std::string CliDispatcher::formatTreeHuman(const nlohmann::json& node, int indent) {
    std::ostringstream out;
    out << std::string(static_cast<std::size_t>(indent * 2), ' ')
        << (node.value("type", "") == "directory" ? "[D] " : "    ")
        << node.value("name", "") << "\n";
    if (node.contains("children") && node["children"].is_array()) {
        for (const auto& child : node["children"]) {
            out << formatTreeHuman(child, indent + 1);
        }
    }
    return out.str();
}

CliResponse CliDispatcher::dispatch(const std::vector<std::string>& args) {
    if (args.empty() || args[0] == "help" || args[0] == "--help" || args[0] == "-h") {
        return CliResponse{0, usageText(), {}};
    }

    bool jsonOutput = false;
    bool offline = false;
    bool executablesOnly = false;
    bool excludeTests = false;
    std::string workspacePath = ".";
    std::string projectRootArg;
    std::string subpathArg;
    std::vector<std::string> positional;
    std::string oldText;
    std::string newText;
    std::string rawToolArgs = "{}";
    int startLine = 0;
    int endLine = 0;
    int maxDepth = 6;
    int limitResults = 50;

    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg == "--json") {
            jsonOutput = true;
        } else if (arg == "--offline") {
            offline = true;
        } else if (arg == "--executables") {
            executablesOnly = true;
        } else if (arg == "--no-tests") {
            excludeTests = true;
        } else if (arg == "--workspace" && i + 1 < args.size()) {
            workspacePath = args[++i];
        } else if (arg == "--project-root" && i + 1 < args.size()) {
            projectRootArg = args[++i];
        } else if (arg == "--subpath" && i + 1 < args.size()) {
            subpathArg = args[++i];
        } else if (arg == "--old" && i + 1 < args.size()) {
            oldText = args[++i];
        } else if (arg == "--new" && i + 1 < args.size()) {
            newText = args[++i];
        } else if (arg == "--args" && i + 1 < args.size()) {
            rawToolArgs = args[++i];
        } else if (arg == "--start" && i + 1 < args.size()) {
            startLine = std::stoi(args[++i]);
        } else if (arg == "--end" && i + 1 < args.size()) {
            endLine = std::stoi(args[++i]);
        } else if (arg == "--depth" && i + 1 < args.size()) {
            maxDepth = std::stoi(args[++i]);
        } else if (arg == "--limit" && i + 1 < args.size()) {
            limitResults = std::stoi(args[++i]);
        } else {
            positional.push_back(arg);
        }
    }

    if (positional.empty()) {
        return CliResponse{1, {}, usageText()};
    }

    const std::string& cmd = positional[0];

    if (cmd == "inspect") {
        const std::string path = positional.size() > 1 ? positional[1] : workspacePath;
        nlohmann::json toolArgs{{"path", path}};
        if (!projectRootArg.empty()) {
            toolArgs["projectRoot"] = projectRootArg;
        }
        const auto result = executeTool("project.inspect", toolArgs, path, offline);
        if (!result.ok) {
            return CliResponse{1, jsonOutput ? result.toJson().dump(2) + "\n" : "", result.error + "\n"};
        }
        return CliResponse{
            0,
            jsonOutput ? result.toJson().dump(2) + "\n" : formatInspectHuman(result.data),
            {}};
    }

    if (cmd == "targets") {
        const std::string path = positional.size() > 1 ? positional[1] : workspacePath;
        workspaceService_.openWorkspace(path, projectRootArg);
        nlohmann::json toolArgs{{"excludeTests", excludeTests}};
        if (executablesOnly) {
            toolArgs["kind"] = "executable";
        }
        const auto result = executeTool("project.targets", toolArgs, path, offline);
        if (!result.ok) {
            return CliResponse{1, jsonOutput ? result.toJson().dump(2) + "\n" : "", result.error + "\n"};
        }
        if (jsonOutput) {
            return CliResponse{0, result.toJson().dump(2) + "\n", {}};
        }
        std::ostringstream out;
        out << "Active target: " << result.data.value("activeTarget", "") << "\n";
        for (const auto& t : result.data["targets"]) {
            out << (t.value("active", false) ? "* " : "  ")
                << t.value("name", "") << " (" << t.value("kind", "") << ") ["
                << t.value("definedIn", "") << "]\n";
        }
        return CliResponse{0, out.str(), {}};
    }

    if (cmd == "artifacts") {
        const std::string path = positional.size() > 1 ? positional[1] : workspacePath;
        workspaceService_.openWorkspace(path, projectRootArg);
        const auto result = executeTool("project.artifacts", {{"maxResults", limitResults}}, path, offline);
        if (!result.ok) {
            return CliResponse{1, jsonOutput ? result.toJson().dump(2) + "\n" : "", result.error + "\n"};
        }
        if (jsonOutput) {
            return CliResponse{0, result.toJson().dump(2) + "\n", {}};
        }
        std::ostringstream out;
        out << "Build dir: " << result.data.value("buildDirectory", "") << "\n";
        for (const auto& a : result.data["artifacts"]) {
            out << "  - " << a.value("relativePath", "") << "\n";
        }
        return CliResponse{0, out.str(), {}};
    }

    if (cmd == "plan") {
        const std::string action = positional.size() > 1 ? positional[1] : "run";
        const std::string path = positional.size() > 2 ? positional[2] : workspacePath;
        workspaceService_.openWorkspace(path, projectRootArg);
        const auto result = executeTool("project.plan", {{"action", action}}, path, offline);
        if (jsonOutput) {
            return CliResponse{result.ok ? 0 : 1, result.toJson().dump(2) + "\n", {}};
        }
        if (!result.ok) {
            return CliResponse{1, {}, result.error + "\n"};
        }
        std::ostringstream out;
        out << "Action:  " << result.data.value("action", action) << "\n";
        out << "WorkDir: " << result.data.value("workingDir", "") << "\n";
        out << "Command: " << result.data.value("command", "") << "\n";
        return CliResponse{0, out.str(), {}};
    }

    if (cmd == "tree") {
        const std::string path = positional.size() > 1 ? positional[1] : workspacePath;
        const auto result = executeTool("project.tree", {{"path", path}, {"maxDepth", maxDepth}}, path, offline);
        if (!result.ok) {
            return CliResponse{1, jsonOutput ? result.toJson().dump(2) + "\n" : "", result.error + "\n"};
        }
        return CliResponse{
            0,
            jsonOutput ? result.toJson().dump(2) + "\n" : formatTreeHuman(result.data),
            {}};
    }

    if (cmd == "read") {
        if (positional.size() < 2) {
            return CliResponse{1, {}, "Missing <file> argument\n"};
        }
        workspaceService_.openWorkspace(workspacePath);
        nlohmann::json toolArgs{{"path", positional[1]}};
        if (startLine > 0) {
            toolArgs["startLine"] = startLine;
            if (endLine > 0) {
                toolArgs["endLine"] = endLine;
            }
        }
        const auto result = executeTool("code.read", toolArgs, workspacePath, offline);
        if (!result.ok) {
            return CliResponse{1, jsonOutput ? result.toJson().dump(2) + "\n" : "", result.error + "\n"};
        }
        return CliResponse{
            0,
            jsonOutput ? result.toJson().dump(2) + "\n" : result.data.value("content", "") + "\n",
            {}};
    }

    if (cmd == "patch") {
        if (positional.size() < 2 || oldText.empty()) {
            return CliResponse{1, {}, "Usage: synapse-cli patch <file> --old <text> --new <text>\n"};
        }
        workspaceService_.openWorkspace(workspacePath);
        const auto result = executeTool("code.patch", {
            {"path", positional[1]},
            {"oldText", oldText},
            {"newText", newText},
        }, workspacePath, offline);
        if (!result.ok) {
            return CliResponse{1, jsonOutput ? result.toJson().dump(2) + "\n" : "", result.error + "\n"};
        }
        return CliResponse{
            0,
            jsonOutput ? result.toJson().dump(2) + "\n" : "Patched " + positional[1] + "\n",
            {}};
    }

    if (cmd == "search") {
        if (positional.size() < 2) {
            return CliResponse{1, {}, "Missing <query> argument\n"};
        }
        const std::string path = positional.size() > 2 ? positional[2] : workspacePath;
        workspaceService_.openWorkspace(path);
        nlohmann::json toolArgs{{"query", positional[1]}, {"maxResults", limitResults}};
        if (!subpathArg.empty()) {
            toolArgs["subpath"] = subpathArg;
        }
        const auto result = executeTool("code.search", toolArgs, path, offline);
        if (!result.ok) {
            return CliResponse{1, jsonOutput ? result.toJson().dump(2) + "\n" : "", result.error + "\n"};
        }
        if (jsonOutput) {
            return CliResponse{0, result.toJson().dump(2) + "\n", {}};
        }
        std::ostringstream out;
        for (const auto& m : result.data["matches"]) {
            out << m.value("file", "") << ":" << m.value("line", 0) << ": " << m.value("preview", "") << "\n";
        }
        return CliResponse{0, out.str(), {}};
    }

    if (cmd == "config") {
        if (positional.size() < 2) {
            return CliResponse{1, {}, "Usage: synapse-cli config get|set ...\n"};
        }
        workspaceService_.openWorkspace(workspacePath);
        const std::string& sub = positional[1];
        if (sub == "get") {
            nlohmann::json toolArgs = nlohmann::json::object();
            if (positional.size() > 2) {
                toolArgs["key"] = positional[2];
            }
            const auto result = executeTool("project.config.get", toolArgs, workspacePath, offline);
            if (!result.ok) {
                return CliResponse{1, jsonOutput ? result.toJson().dump(2) + "\n" : "", result.error + "\n"};
            }
            return CliResponse{
                0,
                jsonOutput ? result.toJson().dump(2) + "\n" : result.data.dump(2) + "\n",
                {}};
        }
        if (sub == "set") {
            if (positional.size() < 4) {
                return CliResponse{1, {}, "Usage: synapse-cli config set <key> <value>\n"};
            }
            const auto result = executeTool("project.config.set", {
                {"key", positional[2]},
                {"value", parseScalarOrJson(positional[3])},
            }, workspacePath, offline);
            if (!result.ok) {
                return CliResponse{1, jsonOutput ? result.toJson().dump(2) + "\n" : "", result.error + "\n"};
            }
            return CliResponse{
                0,
                jsonOutput ? result.toJson().dump(2) + "\n" : "Updated " + positional[2] + "\n",
                {}};
        }
        return CliResponse{1, {}, "Unknown config subcommand: " + sub + "\n"};
    }

    if (cmd == "toolchain") {
        const std::string path = positional.size() > 1 ? positional[1] : workspacePath;
        workspaceService_.openWorkspace(path, projectRootArg);
        const auto result = executeTool("project.toolchain", nlohmann::json::object(), path, offline);
        if (!result.ok) {
            return CliResponse{1, jsonOutput ? result.toJson().dump(2) + "\n" : "", result.error + "\n"};
        }
        return CliResponse{0, result.toJson().dump(2) + "\n", {}};
    }

    if (cmd == "configure" || cmd == "build" || cmd == "run" || cmd == "test") {
        const std::string path = positional.size() > 1 ? positional[1] : workspacePath;
        workspaceService_.openWorkspace(path, projectRootArg);
        const auto result = executeTool("project." + cmd, {{"async", false}}, path, offline);
        if (jsonOutput) {
            return CliResponse{result.ok ? 0 : 1, result.toJson().dump(2) + "\n", {}};
        }
        std::string combined = result.data.value("stdout", "");
        const std::string errText = result.data.value("stderr", "");
        if (!errText.empty()) {
            combined += errText;
        }
        return CliResponse{result.ok ? 0 : 1, combined, result.ok ? "" : result.error + "\n"};
    }

    if (cmd == "git") {
        if (positional.size() < 2) {
            return CliResponse{1, {}, "Usage: synapse-cli git status|diff|branches\n"};
        }
        const std::string& sub = positional[1];
        if (sub == "status") {
            const std::string path = positional.size() > 2 ? positional[2] : workspacePath;
            workspaceService_.openWorkspace(path, projectRootArg);
            const auto result = executeTool("git.status", nlohmann::json::object(), path, offline);
            return CliResponse{result.ok ? 0 : 1, result.toJson().dump(2) + "\n", result.ok ? "" : result.error + "\n"};
        }
        if (sub == "branches") {
            const std::string path = positional.size() > 2 ? positional[2] : workspacePath;
            workspaceService_.openWorkspace(path, projectRootArg);
            const auto result = executeTool("git.branches", nlohmann::json::object(), path, offline);
            return CliResponse{result.ok ? 0 : 1, result.toJson().dump(2) + "\n", result.ok ? "" : result.error + "\n"};
        }
        if (sub == "diff") {
            if (positional.size() < 3) {
                return CliResponse{1, {}, "Usage: synapse-cli git diff <file>\n"};
            }
            workspaceService_.openWorkspace(workspacePath, projectRootArg);
            const auto result = executeTool("git.diff", {{"path", positional[2]}}, workspacePath, offline);
            if (!result.ok) {
                return CliResponse{1, {}, result.error + "\n"};
            }
            return CliResponse{
                0,
                jsonOutput ? result.toJson().dump(2) + "\n" : result.data.value("diff", "") + "\n",
                {}};
        }
        return CliResponse{1, {}, "Unknown git subcommand: " + sub + "\n"};
    }

    if (cmd == "github") {
        if (positional.size() < 2) {
            return CliResponse{1, {}, "Usage: synapse-cli github prs|issues\n"};
        }
        const std::string& sub = positional[1];
        if (sub == "prs" || sub == "issues") {
            const std::string path = positional.size() > 2 ? positional[2] : workspacePath;
            workspaceService_.openWorkspace(path, projectRootArg);
            const auto result = executeTool("github." + sub, nlohmann::json::object(), path, offline);
            return CliResponse{result.ok ? 0 : 1, result.toJson().dump(2) + "\n", result.ok ? "" : result.error + "\n"};
        }
        return CliResponse{1, {}, "Unknown github subcommand: " + sub + "\n"};
    }

    if (cmd == "ax") {
        if (positional.size() < 2) {
            return CliResponse{1, {}, "Usage: synapse-cli ax manifest|exec|repl\n"};
        }
        const std::string& sub = positional[1];
        if (sub == "manifest") {
            const auto result = executeTool("ax.manifest", nlohmann::json::object(), workspacePath, offline);
            return CliResponse{0, result.toJson().dump(2) + "\n", {}};
        }
        if (sub == "exec") {
            if (positional.size() < 3) {
                return CliResponse{1, {}, "Usage: synapse-cli ax exec <tool> [--args '<json>']\n"};
            }
            workspaceService_.openWorkspace(workspacePath, projectRootArg);
            nlohmann::json parsedArgs;
            try {
                parsedArgs = nlohmann::json::parse(rawToolArgs);
            } catch (const nlohmann::json::exception& ex) {
                return CliResponse{1, {}, std::string("Invalid JSON in --args: ") + ex.what() + "\n"};
            }
            const auto result = executeTool(positional[2], parsedArgs, workspacePath, offline);
            return CliResponse{result.ok ? 0 : 1, result.toJson().dump(2) + "\n", {}};
        }
        return CliResponse{1, {}, "Unknown ax subcommand: " + sub + "\n"};
    }

    return CliResponse{1, {}, "Unknown command: " + cmd + "\n" + usageText()};
}

int CliDispatcher::runRepl(std::istream& input, std::ostream& output, bool offline) {
    std::string line;
    while (std::getline(input, line)) {
        if (line.empty()) {
            continue;
        }
        if (line == "exit" || line == "quit") {
            break;
        }
        try {
            const auto req = nlohmann::json::parse(line);
            if (!req.is_object() || !req.contains("tool") || !req["tool"].is_string()) {
                output << core::ax::AgentResult::failure("Request must contain string field 'tool'").toJson().dump()
                       << "\n";
                output.flush();
                continue;
            }
            const nlohmann::json args = req.contains("args") ? req["args"] : nlohmann::json::object();
            const auto res = executeTool(
                req["tool"].get<std::string>(),
                args,
                workspaceService_.rootPath(),
                offline);
            output << res.toJson().dump() << "\n";
            output.flush();
        } catch (const nlohmann::json::exception& ex) {
            output << core::ax::AgentResult::failure(std::string("Invalid JSON: ") + ex.what()).toJson().dump()
                   << "\n";
            output.flush();
        }
    }
    return 0;
}

}
