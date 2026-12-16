#include "synapse/ui/views/StatusBarView.hpp"

#include <algorithm>
#include <cctype>

namespace synapse::ui::views {

namespace {

std::string formatRepositoryLabel(const core::git::GitRepoSummary& gitSum) {
    std::string url = gitSum.remoteUrl;
    while (!url.empty() && (url.back() == '/' || url.back() == '\r' || url.back() == '\n')) {
        url.pop_back();
    }
    if (url.size() >= 4 && url.compare(url.size() - 4, 4, ".git") == 0) {
        url.erase(url.size() - 4);
    }
    if (!url.empty()) {
        std::string pathPart;
        const std::size_t schemePos = url.find("://");
        if (schemePos != std::string::npos) {
            const std::size_t slashPos = url.find('/', schemePos + 3);
            if (slashPos != std::string::npos) {
                pathPart = url.substr(slashPos + 1);
            }
        } else {
            const std::size_t colonPos = url.find(':');
            if (colonPos != std::string::npos) {
                pathPart = url.substr(colonPos + 1);
            }
        }
        if (!pathPart.empty()) {
            return pathPart;
        }
    }
    if (!gitSum.repoRoot.empty()) {
        return gitSum.repoRoot.filename().string();
    }
    return {};
}

}

StatusBarView::StatusBarView(
    core::i18n::ILocalizationService& i18n,
    core::project::WorkspaceService& workspace,
    core::editor::EditorService& editor,
    const core::git::IGitService& gitService,
    const core::diff::AgentChangeReviewService& reviewService,
    const core::build::AsyncBuildService& buildService,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme)
    : i18n_(i18n),
      workspace_(workspace),
      editor_(editor),
      gitService_(gitService),
      reviewService_(reviewService),
      buildService_(buildService),
      boxes_(boxes),
      theme_(theme) {}

void StatusBarView::render(
    const ImVec2& size,
    layout::Breakpoint,
    core::editor::CursorPosition cursor,
    const std::string& banner) {
    const auto& p = theme_.palette();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.headerBg);
    ImGui::PushStyleColor(ImGuiCol_Border, p.borderSubtle);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 3.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(2.0f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));

    if (ImGui::BeginChild(
            "##StatusBarBox",
            size,
            ImGuiChildFlags_Borders,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        const auto& meta = workspace_.metadata();
        const auto& cfg = workspace_.config();
        const auto& gitSum = gitService_.summary();
        const auto* activeDoc = editor_.activeDocument();

        if (gitSum.isRepo) {
            const std::string repoLabel = formatRepositoryLabel(gitSum);
            if (!repoLabel.empty()) {
                boxes_.statusSegment("##StRepo", repoLabel, false, false);
                ImGui::SameLine(0.0f, 0.0f);
            }
            if (!gitSum.branch.empty()) {
                std::string branchText = gitSum.branch;
                if (gitSum.ahead > 0) {
                    branchText += " +" + std::to_string(gitSum.ahead);
                }
                if (gitSum.behind > 0) {
                    branchText += " -" + std::to_string(gitSum.behind);
                }
                boxes_.statusSegment("##StBranch", branchText, false, true);
                ImGui::SameLine(0.0f, 0.0f);
            }
        }

        const std::string projectSummary =
            core::project::toString(meta.buildSystem) +
            (meta.languageStandard.empty() ? "" : (" / " + meta.languageStandard));

        boxes_.statusSegment("##StProj", projectSummary, false, false);
        if (!cfg.activeTarget.empty()) {
            ImGui::SameLine(0.0f, 0.0f);
            boxes_.statusSegment("##StTarget", cfg.activeTarget + " (" + cfg.buildType + ")", false, false);
        }
        const auto pendingCount = reviewService_.pendingFiles().size();
        if (pendingCount > 0) {
            ImGui::SameLine(0.0f, 0.0f);
            boxes_.statusSegment("##StAiPending", "AI: " + std::to_string(pendingCount), false, true);
        }
        const auto buildSt = buildService_.status();
        if (buildSt.running) {
            ImGui::SameLine(0.0f, 0.0f);
            boxes_.statusSegment("##StBuildRun", buildSt.activeAction + "...", false, true);
        } else if (buildSt.hasCompleted) {
            ImGui::SameLine(0.0f, 0.0f);
            const std::string buildBadge = buildSt.cancelled
                                               ? i18n_.translate("build.status_cancelled")
                                               : (buildSt.lastExitCode == 0
                                                      ? i18n_.translate("build.status_ok")
                                                      : i18n_.translate("build.status_failed"));
            boxes_.statusSegment("##StBuildDone", buildBadge, false, buildSt.lastExitCode != 0);
        }
        if (!banner.empty()) {
            ImGui::SameLine(0.0f, 0.0f);
            boxes_.statusSegment("##StBanner", banner, false, false);
        }

        const std::string cursorText = i18n_.format("editor.cursor_label", {
            {"line", std::to_string(cursor.line)},
            {"col", std::to_string(cursor.column)},
        });
        const std::string spacesText = i18n_.format("editor.spaces_label", {
            {"size", std::to_string(cfg.tabSize)},
        });
        const std::string encodingText = i18n_.translate("status.encoding");
        const std::string langText = activeDoc != nullptr ? activeDoc->languageId() : "plaintext";

        std::string localeText = i18n_.activeLocale();
        for (char& ch : localeText) {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }

        const float rightW =
            (ImGui::CalcTextSize(cursorText.c_str()).x + 14.0f) +
            (ImGui::CalcTextSize(spacesText.c_str()).x + 14.0f) +
            (ImGui::CalcTextSize(encodingText.c_str()).x + 14.0f) +
            (ImGui::CalcTextSize(langText.c_str()).x + 14.0f) +
            (ImGui::CalcTextSize(localeText.c_str()).x + 14.0f);

        const float winW = ImGui::GetWindowWidth();
        if (winW - rightW > ImGui::GetCursorPosX() + 8.0f) {
            ImGui::SameLine();
            ImGui::SetCursorPosX(winW - rightW - 2.0f);

            boxes_.statusSegment("##StCursor", cursorText, false, false);
            ImGui::SameLine(0.0f, 0.0f);
            boxes_.statusSegment("##StSpaces", spacesText, false, false);
            ImGui::SameLine(0.0f, 0.0f);
            boxes_.statusSegment("##StEnc", encodingText, false, false);
            ImGui::SameLine(0.0f, 0.0f);
            boxes_.statusSegment("##StLang", langText, false, true);
            ImGui::SameLine(0.0f, 0.0f);
            if (boxes_.statusSegment("##StLocale", localeText, true, true)) {
                const auto locales = i18n_.availableLocales();
                if (locales.size() >= 2) {
                    std::size_t nextIdx = 0;
                    for (std::size_t i = 0; i < locales.size(); ++i) {
                        if (locales[i].code == i18n_.activeLocale()) {
                            nextIdx = (i + 1) % locales.size();
                            break;
                        }
                    }
                    i18n_.setLocale(locales[nextIdx].code);
                    workspace_.updateConfig("locale", locales[nextIdx].code);
                }
            }
        }
    }
    ImGui::EndChild();

    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

}
