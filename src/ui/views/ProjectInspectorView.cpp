#include "synapse/ui/views/ProjectInspectorView.hpp"

#include <imgui_stdlib.h>

namespace synapse::ui::views {

ProjectInspectorView::ProjectInspectorView(
    core::i18n::ILocalizationService& i18n,
    core::project::WorkspaceService& workspace,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme)
    : i18n_(i18n),
      workspace_(workspace),
      boxes_(boxes),
      theme_(theme) {}

void ProjectInspectorView::syncFromWorkspace() {
    const auto& cfg = workspace_.config();
    activeTargetInput_ = cfg.activeTarget;
    buildTypeInput_ = cfg.buildType;
    buildDirInput_ = cfg.buildDirectory;
    agentCliInput_ = cfg.agentCliCommand;
    tabSizeInput_ = cfg.tabSize;
    syncedRoot_ = workspace_.rootPath().generic_string();
}

void ProjectInspectorView::render(const ImVec2& size) {
    if (!boxes_.beginBox("##ProjectBox", size, false, ImVec2(0.0f, 0.0f))) {
        boxes_.endBox();
        return;
    }

    if (syncedRoot_ != workspace_.rootPath().generic_string()) {
        syncFromWorkspace();
    }

    const auto& meta = workspace_.metadata();
    const auto& p = theme_.palette();

    boxes_.boxHeaderBar(i18n_.translate("project.title"), meta.projectName);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 6.0f));
    if (ImGui::BeginChild("##ProjectScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None)) {
        if (boxes_.boxCollapsibleSection("##SecOverview", i18n_.translate("project.overview"), overviewOpen_)) {
            boxes_.boxKeyValueRow(i18n_.translate("project.ecosystem"), core::project::toString(meta.ecosystem));
            boxes_.boxKeyValueRow(i18n_.translate("project.build_system"), core::project::toString(meta.buildSystem));
            boxes_.boxKeyValueRow(
                i18n_.translate("project.standard"),
                meta.languageStandard.empty() ? i18n_.translate("project.none_detected") : meta.languageStandard);
            if (!meta.version.empty()) {
                boxes_.boxKeyValueRow("Version", meta.version);
            }
            ImGui::Spacing();
        }

        if (boxes_.boxCollapsibleSection(
                "##SecTargets",
                i18n_.translate("project.targets") + " (" + std::to_string(meta.targets.size()) + ")",
                targetsOpen_)) {
            if (meta.targets.empty()) {
                ImGui::TextColored(p.textMuted, "  %s", i18n_.translate("project.none_detected").c_str());
            } else {
                for (const auto& target : meta.targets) {
                    const bool isActive = target.name == workspace_.config().activeTarget;
                    if (boxes_.boxListRow(
                            "##ptgt_" + target.name + "_" + target.kind,
                            target.name,
                            target.kind,
                            isActive)) {
                        activeTargetInput_ = target.name;
                        workspace_.updateConfig("activeTarget", target.name);
                        configFeedback_ = i18n_.translate("project.config_saved");
                    }
                }
            }
            ImGui::Spacing();
        }

        if (boxes_.boxCollapsibleSection(
                "##SecDeps",
                i18n_.translate("project.dependencies") + " (" + std::to_string(meta.dependencies.size()) + ")",
                depsOpen_)) {
            if (meta.dependencies.empty()) {
                ImGui::TextColored(p.textMuted, "  %s", i18n_.translate("project.none_detected").c_str());
            } else {
                for (const auto& dep : meta.dependencies) {
                    const std::string rightText = dep.version.empty() ? dep.scope : dep.version;
                    boxes_.boxListRow("##pdep_" + dep.name + "_" + dep.scope, dep.name, rightText, false);
                }
            }
            ImGui::Spacing();
        }

        if (boxes_.boxCollapsibleSection("##SecConfig", i18n_.translate("project.configuration"), configOpen_)) {
            if (boxes_.beginSubBox("##ConfigFormBox")) {
                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("project.active_target").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##CfgTarget", &activeTargetInput_);

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("project.build_type").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##CfgBuildType", &buildTypeInput_);

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("project.build_dir").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##CfgBuildDir", &buildDirInput_);

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("project.tab_size").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::SliderInt("##CfgTabSize", &tabSizeInput_, 2, 8);

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("project.agent_cli").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##CfgAgentCli", &agentCliInput_);

                ImGui::Spacing();
                if (boxes_.boxButton(i18n_.translate("project.apply_config") + "##ApplyCfg", ImVec2(-1.0f, 24.0f), true)) {
                    workspace_.updateConfig("activeTarget", activeTargetInput_);
                    workspace_.updateConfig("buildType", buildTypeInput_);
                    workspace_.updateConfig("buildDirectory", buildDirInput_);
                    workspace_.updateConfig("tabSize", tabSizeInput_);
                    workspace_.updateConfig("agentCliCommand", agentCliInput_);
                    configFeedback_ = i18n_.translate("project.config_saved");
                }

                if (!configFeedback_.empty()) {
                    ImGui::TextColored(p.textSecondary, "%s", configFeedback_.c_str());
                }
            }
            boxes_.endSubBox();
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    boxes_.endBox();
}

}
