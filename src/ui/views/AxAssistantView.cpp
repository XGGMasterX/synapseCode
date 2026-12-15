#include "synapse/ui/views/AxAssistantView.hpp"

#include <algorithm>
#include <imgui_stdlib.h>

namespace synapse::ui::views {

AxAssistantView::AxAssistantView(
    core::i18n::ILocalizationService& i18n,
    core::project::WorkspaceService& workspace,
    core::editor::EditorService& editor,
    core::ax::AgentToolRegistry& toolRegistry,
    const core::ax::IAgentProvider& agentProvider,
    const core::ipc::IIpcServer* ipcServer,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme)
    : i18n_(i18n),
      workspace_(workspace),
      editor_(editor),
      toolRegistry_(toolRegistry),
      agentProvider_(agentProvider),
      ipcServer_(ipcServer),
      boxes_(boxes),
      theme_(theme) {}

std::optional<nlohmann::json> AxAssistantView::extractAxAction(const std::string& text) {
    const std::string fence = "```synapse-ax";
    const std::size_t start = text.find(fence);
    if (start == std::string::npos) {
        return std::nullopt;
    }
    const std::size_t bodyStart = text.find('\n', start + fence.size());
    if (bodyStart == std::string::npos) {
        return std::nullopt;
    }
    const std::size_t end = text.find("```", bodyStart + 1);
    if (end == std::string::npos) {
        return std::nullopt;
    }
    try {
        const auto parsed = nlohmann::json::parse(text.substr(bodyStart + 1, end - bodyStart - 1));
        if (parsed.is_object() && parsed.contains("tool") && parsed["tool"].is_string()) {
            return parsed;
        }
    } catch (const nlohmann::json::exception&) {
    }
    return std::nullopt;
}

void AxAssistantView::runTool(const std::string& toolName, const nlohmann::json& args) {
    const auto result = toolRegistry_.execute(toolName, args);
    stream_.push_back(StreamEntry{
        toolName,
        result.ok,
        result.toJson().dump(2),
        std::nullopt});
    if (stream_.size() > 30) {
        stream_.erase(stream_.begin());
    }
}

void AxAssistantView::render(const ImVec2& size) {
    if (!boxes_.beginBox("##AxAssistantBox", size, false, ImVec2(0.0f, 0.0f))) {
        boxes_.endBox();
        return;
    }

    const auto& p = theme_.palette();
    const std::string headerStatus = (ipcServer_ != nullptr && ipcServer_->isRunning())
                                         ? "IPC"
                                         : i18n_.translate("ax.status_ready");
    boxes_.boxHeaderBar(i18n_.translate("ax.title"), headerStatus);

    const float composerH = 138.0f;
    const float feedH = std::max(ImGui::GetContentRegionAvail().y - composerH, 60.0f);

    std::optional<nlohmann::json> pendingActionToRun;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 8.0f));
    if (ImGui::BeginChild("##AxFeedScroll", ImVec2(0.0f, feedH), ImGuiChildFlags_None)) {
        if (stream_.empty()) {
            ImGui::TextColored(p.textMuted, "%s", i18n_.translate("ax.subtitle").c_str());
        } else {
            for (std::size_t i = 0; i < stream_.size(); ++i) {
                const auto& entry = stream_[i];
                if (boxes_.beginSubBox(("##AxMsg_" + std::to_string(i)).c_str())) {
                    ImGui::TextColored(
                        entry.ok ? p.textPrimary : p.statusError,
                        "%s",
                        entry.title.c_str());
                    ImGui::Separator();
                    if (theme_.codeFont() != nullptr) {
                        ImGui::PushFont(theme_.codeFont());
                    }
                    ImGui::TextWrapped("%s", entry.body.c_str());
                    if (theme_.codeFont() != nullptr) {
                        ImGui::PopFont();
                    }
                    if (entry.extractedAction.has_value()) {
                        ImGui::Spacing();
                        const std::string toolName = (*entry.extractedAction)["tool"].get<std::string>();
                        if (boxes_.boxButton(
                                i18n_.translate("ax.run_tool") + ": " + toolName + "##StageAct_" + std::to_string(i),
                                ImVec2(-1.0f, 22.0f),
                                true)) {
                            pendingActionToRun = *entry.extractedAction;
                        }
                    }
                }
                boxes_.endSubBox();
                ImGui::Spacing();
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    if (pendingActionToRun.has_value()) {
        runTool(
            (*pendingActionToRun)["tool"].get<std::string>(),
            pendingActionToRun->contains("args") ? (*pendingActionToRun)["args"] : nlohmann::json::object());
    }

    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.headerBg);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 6.0f));
    if (ImGui::BeginChild(
            "##AxComposerBox",
            ImVec2(0.0f, composerH),
            ImGuiChildFlags_None,
            ImGuiWindowFlags_NoScrollbar)) {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 pos = ImGui::GetWindowPos();
        draw->AddLine(pos, ImVec2(pos.x + ImGui::GetWindowWidth(), pos.y), ImGui::GetColorU32(p.borderSubtle));

        if (boxes_.boxButton(i18n_.translate("ax.mode_tool") + "##AxModeTool", ImVec2(0.0f, 22.0f), !agentMode_)) {
            agentMode_ = false;
        }
        ImGui::SameLine(0.0f, 4.0f);
        if (boxes_.boxButton(i18n_.translate("ax.mode_agent") + "##AxModeAgent", ImVec2(0.0f, 22.0f), agentMode_)) {
            agentMode_ = true;
        }

        const auto specs = toolRegistry_.listSpecs();
        if (!agentMode_ && !specs.empty()) {
            selectedToolIndex_ = std::clamp(selectedToolIndex_, 0, static_cast<int>(specs.size()) - 1);
            ImGui::SameLine(0.0f, 6.0f);
            ImGui::SetNextItemWidth(std::max(ImGui::GetContentRegionAvail().x, 80.0f));
            if (ImGui::BeginCombo("##AxToolPick", specs[static_cast<std::size_t>(selectedToolIndex_)].name.c_str())) {
                for (int i = 0; i < static_cast<int>(specs.size()); ++i) {
                    const bool selected = (i == selectedToolIndex_);
                    if (ImGui::Selectable(specs[static_cast<std::size_t>(i)].name.c_str(), selected)) {
                        selectedToolIndex_ = i;
                    }
                    if (selected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
        }

        const std::string hint = agentMode_
                                     ? i18n_.translate("ax.prompt_placeholder")
                                     : i18n_.translate("ax.args_label");
        ImGui::TextColored(p.textMuted, "%s", hint.c_str());
        ImGui::InputTextMultiline("##AxComposerInput", &composerInput_, ImVec2(-1.0f, 44.0f));

        const std::string actionLabel = agentMode_
                                            ? i18n_.translate("ax.send_prompt")
                                            : i18n_.translate("ax.run_tool");
        if (boxes_.boxButton(actionLabel + "##AxSubmitBtn", ImVec2(-1.0f, 24.0f), true,
                             agentMode_ && composerInput_.empty())) {
            if (agentMode_) {
                core::ax::AgentPromptRequest req;
                req.prompt = composerInput_;
                req.workspaceRoot = workspace_.rootPath();
                req.projectContext = workspace_.metadata().toJson();
                if (const auto* active = editor_.activeDocument(); active != nullptr) {
                    req.activeFile = active->path().generic_string();
                }
                const auto resp = agentProvider_.sendPrompt(req);
                const std::string body = resp.ok ? resp.output : resp.error;
                stream_.push_back(StreamEntry{
                    agentProvider_.name(),
                    resp.ok,
                    body,
                    resp.ok ? extractAxAction(body) : std::nullopt});
                composerInput_.clear();
            } else if (!specs.empty()) {
                try {
                    const auto parsed = nlohmann::json::parse(composerInput_.empty() ? "{}" : composerInput_);
                    runTool(specs[static_cast<std::size_t>(selectedToolIndex_)].name, parsed);
                } catch (const nlohmann::json::exception& ex) {
                    stream_.push_back(StreamEntry{"json.error", false, ex.what(), std::nullopt});
                }
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    boxes_.endBox();
}

}
