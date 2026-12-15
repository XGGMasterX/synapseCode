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
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme)
    : i18n_(i18n),
      workspace_(workspace),
      editor_(editor),
      toolRegistry_(toolRegistry),
      agentProvider_(agentProvider),
      boxes_(boxes),
      theme_(theme) {}

void AxAssistantView::runTool(const std::string& toolName, const nlohmann::json& args) {
    const auto result = toolRegistry_.execute(toolName, args);
    stream_.insert(stream_.begin(), StreamEntry{
        toolName,
        result.ok,
        result.toJson().dump(2)});
    if (stream_.size() > 25) {
        stream_.pop_back();
    }
}

void AxAssistantView::render(const ImVec2& size) {
    if (!boxes_.beginPanelBox("##AxAssistantPanel", size, true)) {
        boxes_.endPanelBox();
        return;
    }

    const auto& p = theme_.palette();
    boxes_.sectionHeader(i18n_.translate("ax.title"), i18n_.translate("ax.status_ready"));

    if (boxes_.beginCardBox("##AxQuickCard")) {
        ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("ax.quick_actions").c_str());
        const float halfW = std::max((ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f, 90.0f);

        if (boxes_.boxButton(i18n_.translate("ax.inspect_project") + "##AxInspect", ImVec2(halfW, 28.0f), true)) {
            runTool("project.inspect", nlohmann::json::object());
        }
        ImGui::SameLine();
        if (boxes_.boxButton(i18n_.translate("ax.show_manifest") + "##AxManifest", ImVec2(halfW, 28.0f), false)) {
            runTool("ax.manifest", nlohmann::json::object());
        }

        if (boxes_.boxButton(i18n_.translate("ax.list_tree") + "##AxTree", ImVec2(halfW, 28.0f), false)) {
            runTool("project.tree", {{"maxDepth", 3}});
        }
        ImGui::SameLine();
        if (boxes_.boxButton(i18n_.translate("ax.read_config") + "##AxCfg", ImVec2(halfW, 28.0f), false)) {
            runTool("project.config.get", nlohmann::json::object());
        }
    }
    boxes_.endCardBox();

    ImGui::Spacing();
    const auto specs = toolRegistry_.listSpecs();
    if (!specs.empty()) {
        selectedToolIndex_ = std::clamp(selectedToolIndex_, 0, static_cast<int>(specs.size()) - 1);
        if (boxes_.beginCardBox("##AxRunnerCard")) {
            ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("ax.tool_runner").c_str());
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::BeginCombo("##AxToolSelect", specs[static_cast<std::size_t>(selectedToolIndex_)].name.c_str())) {
                for (int i = 0; i < static_cast<int>(specs.size()); ++i) {
                    const bool isSelected = (i == selectedToolIndex_);
                    if (ImGui::Selectable(specs[static_cast<std::size_t>(i)].name.c_str(), isSelected)) {
                        selectedToolIndex_ = i;
                    }
                    if (isSelected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }

            ImGui::TextWrapped("%s", specs[static_cast<std::size_t>(selectedToolIndex_)].description.c_str());
            ImGui::TextColored(p.textMuted, "%s", i18n_.translate("ax.args_label").c_str());
            ImGui::SetNextItemWidth(-1.0f);
            ImGui::InputTextMultiline("##AxArgsInput", &argsInput_, ImVec2(-1.0f, 54.0f));

            if (boxes_.boxButton(i18n_.translate("ax.run_tool") + "##RunAxTool", ImVec2(-1.0f, 28.0f), true)) {
                try {
                    const auto parsed = nlohmann::json::parse(argsInput_.empty() ? "{}" : argsInput_);
                    runTool(specs[static_cast<std::size_t>(selectedToolIndex_)].name, parsed);
                } catch (const nlohmann::json::exception& ex) {
                    stream_.insert(stream_.begin(), StreamEntry{
                        "parse.error",
                        false,
                        std::string("Invalid JSON arguments: ") + ex.what()});
                }
            }
        }
        boxes_.endCardBox();
    }

    ImGui::Spacing();
    if (boxes_.beginCardBox("##AxPromptCard")) {
        ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("ax.cli_bridge").c_str());
        const std::string placeholder = i18n_.translate("ax.prompt_placeholder");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##AxPromptInput", placeholder.c_str(), &promptInput_);

        if (boxes_.boxButton(i18n_.translate("ax.send_prompt") + "##SendAxPrompt", ImVec2(-1.0f, 28.0f), false,
                             promptInput_.empty())) {
            core::ax::AgentPromptRequest req;
            req.prompt = promptInput_;
            req.workspaceRoot = workspace_.rootPath();
            req.projectContext = workspace_.metadata().toJson();
            if (const auto* active = editor_.activeDocument(); active != nullptr) {
                req.activeFile = active->path().generic_string();
            }
            const auto resp = agentProvider_.sendPrompt(req);
            stream_.insert(stream_.begin(), StreamEntry{
                agentProvider_.name(),
                resp.ok,
                resp.ok ? resp.output : resp.error});
            promptInput_.clear();
        }
    }
    boxes_.endCardBox();

    ImGui::Spacing();
    boxes_.sectionHeader(i18n_.translate("ax.output_title"), std::to_string(stream_.size()));
    if (!stream_.empty()) {
        if (boxes_.boxButton(i18n_.translate("ax.clear_output") + "##ClearAxStream", ImVec2(-1.0f, 24.0f), false)) {
            stream_.clear();
        }
        ImGui::Spacing();
    }

    for (std::size_t i = 0; i < stream_.size(); ++i) {
        const auto& entry = stream_[i];
        if (boxes_.beginCardBox(("##AxEntry_" + std::to_string(i)).c_str())) {
            boxes_.badge(
                entry.ok ? i18n_.translate("ax.status_ok") : i18n_.translate("ax.status_error"),
                entry.ok ? p.success : p.danger);
            ImGui::SameLine();
            ImGui::TextColored(p.textPrimary, "%s", entry.title.c_str());
            ImGui::Separator();
            if (theme_.codeFont() != nullptr) {
                ImGui::PushFont(theme_.codeFont());
            }
            ImGui::TextWrapped("%s", entry.body.c_str());
            if (theme_.codeFont() != nullptr) {
                ImGui::PopFont();
            }
        }
        boxes_.endCardBox();
        ImGui::Spacing();
    }

    boxes_.endPanelBox();
}

}
