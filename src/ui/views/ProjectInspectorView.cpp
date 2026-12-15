#include "synapse/ui/views/ProjectInspectorView.hpp"

#include <algorithm>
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
    if (!boxes_.beginPanelBox("##ProjectInspectorPanel", size, true)) {
        boxes_.endPanelBox();
        return;
    }

    if (syncedRoot_ != workspace_.rootPath().generic_string()) {
        syncFromWorkspace();
    }

    const auto& meta = workspace_.metadata();
    const auto& p = theme_.palette();

    boxes_.sectionHeader(i18n_.translate("project.title"), meta.projectName);

    const float availW = ImGui::GetContentRegionAvail().x;
    const float halfW = std::max((availW - 8.0f) * 0.5f, 90.0f);

    boxes_.metricTile(i18n_.translate("project.ecosystem"), core::project::toString(meta.ecosystem), halfW);
    ImGui::SameLine();
    boxes_.metricTile(i18n_.translate("project.build_system"), core::project::toString(meta.buildSystem), halfW);

    boxes_.metricTile(
        i18n_.translate("project.standard"),
        meta.languageStandard.empty() ? i18n_.translate("project.none_detected") : meta.languageStandard,
        halfW);
    ImGui::SameLine();
    boxes_.metricTile(i18n_.translate("project.targets"), std::to_string(meta.targets.size()), halfW);

    if (boxes_.boxButton(i18n_.translate("project.rescan") + "##RescanProj", ImVec2(-1.0f, 28.0f), false)) {
        workspace_.refresh();
        syncFromWorkspace();
    }

    ImGui::Spacing();
    if (boxes_.beginCardBox("##TargetsCard")) {
        ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("project.targets").c_str());
        if (meta.targets.empty()) {
            ImGui::TextColored(p.textMuted, "%s", i18n_.translate("project.none_detected").c_str());
        } else {
            for (const auto& target : meta.targets) {
                const bool isActive = target.name == workspace_.config().activeTarget;
                if (boxes_.boxTile("##tgt_" + target.name + "_" + target.kind,
                                   target.name, target.kind, isActive, 38.0f)) {
                    activeTargetInput_ = target.name;
                    workspace_.updateConfig("activeTarget", target.name);
                    configFeedback_ = i18n_.translate("project.config_saved");
                }
            }
        }
    }
    boxes_.endCardBox();

    ImGui::Spacing();
    if (boxes_.beginCardBox("##DepsCard")) {
        ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("project.dependencies").c_str());
        if (meta.dependencies.empty()) {
            ImGui::TextColored(p.textMuted, "%s", i18n_.translate("project.none_detected").c_str());
        } else {
            for (const auto& dep : meta.dependencies) {
                std::string subtitle = dep.scope;
                if (!dep.version.empty()) {
                    subtitle += " | " + dep.version;
                }
                boxes_.boxTile("##dep_" + dep.name + "_" + dep.scope, dep.name, subtitle, false, 38.0f);
            }
        }
    }
    boxes_.endCardBox();

    ImGui::Spacing();
    boxes_.sectionHeader(i18n_.translate("project.configuration"));
    if (boxes_.beginCardBox("##WorkspaceConfigCard")) {
        ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("project.active_target").c_str());
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputText("##CfgTarget", &activeTargetInput_);

        ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("project.build_type").c_str());
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputText("##CfgBuildType", &buildTypeInput_);

        ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("project.build_dir").c_str());
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputText("##CfgBuildDir", &buildDirInput_);

        ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("project.tab_size").c_str());
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::SliderInt("##CfgTabSize", &tabSizeInput_, 2, 8);

        ImGui::TextColored(p.textSecondary, "%s", i18n_.translate("project.agent_cli").c_str());
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputText("##CfgAgentCli", &agentCliInput_);

        ImGui::Spacing();
        if (boxes_.boxButton(i18n_.translate("project.apply_config") + "##ApplyCfg", ImVec2(-1.0f, 30.0f), true)) {
            workspace_.updateConfig("activeTarget", activeTargetInput_);
            workspace_.updateConfig("buildType", buildTypeInput_);
            workspace_.updateConfig("buildDirectory", buildDirInput_);
            workspace_.updateConfig("tabSize", tabSizeInput_);
            workspace_.updateConfig("agentCliCommand", agentCliInput_);
            configFeedback_ = i18n_.translate("project.config_saved");
        }

        if (!configFeedback_.empty()) {
            ImGui::Spacing();
            boxes_.badge(configFeedback_, p.success);
        }
    }
    boxes_.endCardBox();

    boxes_.endPanelBox();
}

}
