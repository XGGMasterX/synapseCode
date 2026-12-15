#include "synapse/ui/views/ProjectInspectorView.hpp"

#include <algorithm>
#include <imgui_stdlib.h>

namespace synapse::ui::views {

ProjectInspectorView::ProjectInspectorView(
    core::i18n::ILocalizationService& i18n,
    const core::filesystem::IFileSystem& fileSystem,
    core::project::WorkspaceService& workspace,
    core::build::AsyncBuildService& buildService,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme,
    std::function<void(core::build::BuildAction)> onBuildRequested)
    : i18n_(i18n),
      scaffolder_(fileSystem),
      workspace_(workspace),
      buildService_(buildService),
      boxes_(boxes),
      theme_(theme),
      onBuildRequested_(std::move(onBuildRequested)) {}

void ProjectInspectorView::syncFromWorkspace() {
    const auto& cfg = workspace_.config();
    activeTargetInput_ = cfg.activeTarget;
    buildTypeInput_ = cfg.buildType;
    buildDirInput_ = cfg.buildDirectory;
    exeNameInput_ = cfg.executableName;
    exePathInput_ = cfg.executablePath;
    runWorkDirInput_ = cfg.runWorkingDir;
    configureArgsInput_ = cfg.configureArgs;
    compilerInput_ = cfg.compiler;
    generatorInput_ = cfg.generator;
    presetInput_ = cfg.cmakePreset;
    jdkPathInput_ = cfg.jdkPath;
    maxJobsInput_ = cfg.maxParallelJobs;
    runArgsInput_ = cfg.runArgs;
    agentCliInput_ = cfg.agentCliCommand;
    tabSizeInput_ = cfg.tabSize;
    detectedToolchain_ = buildService_.detectToolchain();
    syncedRoot_ = workspace_.rootPath().generic_string() + "|" + workspace_.projectRoot().generic_string();
}

void ProjectInspectorView::render(const ImVec2& size) {
    if (!boxes_.beginBox("##ProjectBox", size, false, ImVec2(0.0f, 0.0f))) {
        boxes_.endBox();
        return;
    }

    const std::string syncKey = workspace_.rootPath().generic_string() + "|" + workspace_.projectRoot().generic_string();
    if (syncedRoot_ != syncKey) {
        syncFromWorkspace();
    }

    const auto& meta = workspace_.metadata();
    const auto& p = theme_.palette();
    const auto buildStatus = buildService_.status();

    boxes_.boxHeaderBar(i18n_.translate("project.title"), meta.projectName);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 6.0f));
    if (ImGui::BeginChild("##ProjectScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None)) {
        const float btnW = std::max((ImGui::GetContentRegionAvail().x - 8.0f) / 3.0f, 54.0f);
        if (buildStatus.running) {
            if (boxes_.boxButton(i18n_.translate("build.stop") + "##ProjStop", ImVec2(-1.0f, 24.0f), true)) {
                buildService_.stop();
            }
        } else {
            if (boxes_.boxButton(i18n_.translate("build.build") + "##ProjBuild", ImVec2(btnW, 24.0f), true)) {
                if (onBuildRequested_) {
                    onBuildRequested_(core::build::BuildAction::Build);
                }
            }
            ImGui::SameLine(0.0f, 4.0f);
            if (boxes_.boxButton(i18n_.translate("build.run") + "##ProjRun", ImVec2(btnW, 24.0f), false)) {
                if (onBuildRequested_) {
                    onBuildRequested_(core::build::BuildAction::Run);
                }
            }
            ImGui::SameLine(0.0f, 4.0f);
            if (boxes_.boxButton(i18n_.translate("build.test") + "##ProjTest", ImVec2(btnW, 24.0f), false)) {
                if (onBuildRequested_) {
                    onBuildRequested_(core::build::BuildAction::Test);
                }
            }
        }
        ImGui::Spacing();

        if (boxes_.boxCollapsibleSection("##SecOverview", i18n_.translate("project.overview"), overviewOpen_)) {
            boxes_.boxKeyValueRow(i18n_.translate("project.ecosystem"), core::project::toString(meta.ecosystem));
            boxes_.boxKeyValueRow(i18n_.translate("project.build_system"), core::project::toString(meta.buildSystem));
            boxes_.boxKeyValueRow(
                i18n_.translate("project.standard"),
                meta.languageStandard.empty() ? i18n_.translate("project.none_detected") : meta.languageStandard);
            if (!meta.version.empty()) {
                boxes_.boxKeyValueRow("Version", meta.version);
            }
            if (workspace_.projectRoot() != workspace_.rootPath()) {
                std::error_code ec;
                const auto rel = std::filesystem::relative(workspace_.projectRoot(), workspace_.rootPath(), ec);
                boxes_.boxKeyValueRow(
                    i18n_.translate("explorer.config_root_label"),
                    ec ? workspace_.projectRoot().filename().string() : rel.generic_string());
            }
            ImGui::Spacing();
        }

        if (boxes_.boxCollapsibleSection("##SecToolchain", i18n_.translate("build.toolchain"), toolchainOpen_)) {
            if (!detectedToolchain_.detectedCompiler.empty()) {
                boxes_.boxKeyValueRow(i18n_.translate("build.compiler"), detectedToolchain_.detectedCompiler);
            }
            if (!detectedToolchain_.detectedGenerator.empty()) {
                boxes_.boxKeyValueRow(i18n_.translate("build.generator"), detectedToolchain_.detectedGenerator);
            }
            if (!detectedToolchain_.detectedJdk.empty()) {
                boxes_.boxKeyValueRow(i18n_.translate("build.jdk"), detectedToolchain_.detectedJdk);
            }
            if (!detectedToolchain_.source.empty()) {
                boxes_.boxKeyValueRow(i18n_.translate("build.source"), detectedToolchain_.source);
            }
            if (boxes_.boxButton(i18n_.translate("build.configure") + "##ProjCfgRun", ImVec2(-1.0f, 22.0f), false,
                                 buildStatus.running)) {
                if (onBuildRequested_) {
                    onBuildRequested_(core::build::BuildAction::Configure);
                }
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

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("build.exe_name").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##CfgExeName", &exeNameInput_);

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("build.exe_path").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##CfgExePath", &exePathInput_);

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("build.run_work_dir").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##CfgRunWorkDir", &runWorkDirInput_);

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("build.configure_args").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##CfgConfigureArgs", &configureArgsInput_);

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("build.compiler").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##CfgCompiler", &compilerInput_);

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("build.generator").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##CfgGenerator", &generatorInput_);

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("build.jdk").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##CfgJdk", &jdkPathInput_);

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("build.max_jobs").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::SliderInt("##CfgMaxJobs", &maxJobsInput_, 1, 16);

                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("build.run_args").c_str());
                ImGui::SetNextItemWidth(-1.0f);
                ImGui::InputText("##CfgRunArgs", &runArgsInput_);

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
                    workspace_.updateConfig("executableName", exeNameInput_);
                    workspace_.updateConfig("executablePath", exePathInput_);
                    workspace_.updateConfig("runWorkingDir", runWorkDirInput_);
                    workspace_.updateConfig("configureArgs", configureArgsInput_);
                    workspace_.updateConfig("compiler", compilerInput_);
                    workspace_.updateConfig("generator", generatorInput_);
                    workspace_.updateConfig("cmakePreset", presetInput_);
                    workspace_.updateConfig("jdkPath", jdkPathInput_);
                    workspace_.updateConfig("maxParallelJobs", maxJobsInput_);
                    workspace_.updateConfig("runArgs", runArgsInput_);
                    workspace_.updateConfig("tabSize", tabSizeInput_);
                    workspace_.updateConfig("agentCliCommand", agentCliInput_);
                    detectedToolchain_ = buildService_.detectToolchain();
                    configFeedback_ = i18n_.translate("project.config_saved");
                }

                if (boxes_.boxButton(i18n_.translate("build.sync_cmake") + "##SyncCMakeBtn", ImVec2(-1.0f, 22.0f), false)) {
                    workspace_.updateConfig("activeTarget", activeTargetInput_);
                    workspace_.updateConfig("buildDirectory", buildDirInput_);
                    workspace_.updateConfig("executableName", exeNameInput_);
                    workspace_.updateConfig("executablePath", exePathInput_);
                    const auto res = scaffolder_.syncOrCreateCMake(
                        workspace_.projectRoot(),
                        meta.projectName,
                        workspace_.config());
                    configFeedback_ = res.message;
                    if (res.ok) {
                        workspace_.refresh();
                        syncFromWorkspace();
                    }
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
