#include "synapse/ui/views/BottomPanelView.hpp"

#include <algorithm>
#include <imgui_stdlib.h>

namespace synapse::ui::views {

BottomPanelView::BottomPanelView(
    core::i18n::ILocalizationService& i18n,
    cli::CliDispatcher& cliDispatcher,
    core::ax::AgentToolRegistry& toolRegistry,
    core::build::AsyncBuildService& buildService,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme)
    : i18n_(i18n),
      cliDispatcher_(cliDispatcher),
      toolRegistry_(toolRegistry),
      buildService_(buildService),
      boxes_(boxes),
      theme_(theme) {}

void BottomPanelView::focusBuildTab() noexcept {
    activeTab_ = 0;
}

std::vector<std::string> BottomPanelView::splitArgs(const std::string& line) {
    std::vector<std::string> tokens;
    std::string current;
    bool inQuotes = false;
    char quoteChar = '\0';

    for (char ch : line) {
        if (inQuotes) {
            if (ch == quoteChar) {
                inQuotes = false;
            } else {
                current.push_back(ch);
            }
        } else if (ch == '"' || ch == '\'') {
            inQuotes = true;
            quoteChar = ch;
        } else if (ch == ' ' || ch == '\t') {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) {
        tokens.push_back(current);
    }
    return tokens;
}

void BottomPanelView::executeCommand(const std::string& raw) {
    const auto args = splitArgs(raw);
    if (args.empty()) {
        return;
    }
    const auto resp = cliDispatcher_.dispatch(args);
    std::string body = resp.output;
    if (!resp.error.empty()) {
        if (!body.empty() && body.back() != '\n') {
            body += "\n";
        }
        body += resp.error;
    }
    consoleLog_.push_back(ConsoleLine{raw, resp.exitCode == 0, body});
    if (consoleLog_.size() > 60) {
        consoleLog_.erase(consoleLog_.begin());
    }
}

void BottomPanelView::render(const ImVec2& size) {
    if (!boxes_.beginBox("##BottomPanelBox", size, false, ImVec2(0.0f, 0.0f))) {
        boxes_.endBox();
        return;
    }

    const auto& p = theme_.palette();
    const auto buildStatus = buildService_.status();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.headerBg);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    if (ImGui::BeginChild(
            "##BottomPanelTabs",
            ImVec2(0.0f, 28.0f),
            ImGuiChildFlags_None,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 pos = ImGui::GetWindowPos();
        const float w = ImGui::GetWindowWidth();
        draw->AddLine(
            ImVec2(pos.x, pos.y + 27.0f),
            ImVec2(pos.x + w, pos.y + 27.0f),
            ImGui::GetColorU32(p.borderSubtle));

        if (boxes_.boxTab("##BTabBuild", i18n_.translate("panel.build_tab"), activeTab_ == 0, buildStatus.running)) {
            activeTab_ = 0;
        }
        ImGui::SameLine(0.0f, 0.0f);
        if (boxes_.boxTab("##BTabCli", i18n_.translate("panel.cli_tab"), activeTab_ == 1, false)) {
            activeTab_ = 1;
        }
        ImGui::SameLine(0.0f, 0.0f);
        if (boxes_.boxTab("##BTabOut", i18n_.translate("panel.output_tab"), activeTab_ == 2, false)) {
            activeTab_ = 2;
        }

        const float rightBtnW = 58.0f;
        float rightCursor = w - rightBtnW - 6.0f;
        if (activeTab_ == 0 && buildStatus.running) {
            ImGui::SameLine();
            ImGui::SetCursorPos(ImVec2(std::max(ImGui::GetCursorPosX(), rightCursor - rightBtnW - 4.0f), 3.0f));
            if (boxes_.boxButton(i18n_.translate("build.stop") + "##StopBottom", ImVec2(rightBtnW, 22.0f), true)) {
                buildService_.stop();
            }
        }
        ImGui::SameLine();
        ImGui::SetCursorPos(ImVec2(std::max(ImGui::GetCursorPosX(), rightCursor), 3.0f));
        if (boxes_.boxButton(i18n_.translate("panel.clear") + "##ClearBottom", ImVec2(rightBtnW, 22.0f), false)) {
            if (activeTab_ == 0) {
                buildService_.clearOutput();
            } else if (activeTab_ == 1) {
                consoleLog_.clear();
            } else {
                toolRegistry_.clearHistory();
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    if (activeTab_ == 0) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 6.0f));
        if (ImGui::BeginChild("##BuildLogScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None)) {
            if (theme_.codeFont() != nullptr) {
                ImGui::PushFont(theme_.codeFont());
            }
            const std::string log = buildService_.outputLog();
            if (log.empty()) {
                ImGui::TextColored(p.textMuted, "%s", i18n_.translate("build.empty_output").c_str());
            } else {
                ImGui::TextUnformatted(log.c_str());
                if (buildStatus.running && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 24.0f) {
                    ImGui::SetScrollHereY(1.0f);
                }
            }
            if (theme_.codeFont() != nullptr) {
                ImGui::PopFont();
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    } else if (activeTab_ == 1) {
        const float logH = std::max(ImGui::GetContentRegionAvail().y - 34.0f, 40.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 6.0f));
        if (ImGui::BeginChild("##CliLogScroll", ImVec2(0.0f, logH), ImGuiChildFlags_None)) {
            if (theme_.codeFont() != nullptr) {
                ImGui::PushFont(theme_.codeFont());
            }
            for (const auto& entry : consoleLog_) {
                ImGui::TextColored(p.textSecondary, "> %s", entry.command.c_str());
                ImGui::TextColored(
                    entry.ok ? p.textPrimary : p.statusError,
                    "%s",
                    entry.output.c_str());
            }
            if (theme_.codeFont() != nullptr) {
                ImGui::PopFont();
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();

        ImGui::PushStyleColor(ImGuiCol_ChildBg, p.headerBg);
        if (ImGui::BeginChild(
                "##CliPromptRow",
                ImVec2(0.0f, 34.0f),
                ImGuiChildFlags_None,
                ImGuiWindowFlags_NoScrollbar)) {
            ImDrawList* draw = ImGui::GetWindowDrawList();
            const ImVec2 pos = ImGui::GetWindowPos();
            draw->AddLine(pos, ImVec2(pos.x + ImGui::GetWindowWidth(), pos.y), ImGui::GetColorU32(p.borderSubtle));

            ImGui::SetCursorPos(ImVec2(8.0f, 5.0f));
            const float inputW = std::max(ImGui::GetContentRegionAvail().x - 74.0f, 80.0f);
            ImGui::SetNextItemWidth(inputW);
            const std::string hint = i18n_.translate("panel.cli_placeholder");
            bool run = ImGui::InputTextWithHint(
                "##CliCommandInput",
                hint.c_str(),
                &commandInput_,
                ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::SameLine();
            if (boxes_.boxButton(i18n_.translate("panel.run") + "##RunCliBtn", ImVec2(58.0f, 24.0f), false,
                                 commandInput_.empty())) {
                run = true;
            }
            if (run && !commandInput_.empty()) {
                executeCommand(commandInput_);
                commandInput_.clear();
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
    } else {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 6.0f));
        if (ImGui::BeginChild("##AxHistoryScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None)) {
            if (theme_.codeFont() != nullptr) {
                ImGui::PushFont(theme_.codeFont());
            }
            for (const auto& rec : toolRegistry_.history()) {
                ImGui::TextColored(
                    rec.result.ok ? p.textSecondary : p.statusError,
                    "[%s] %s",
                    rec.result.ok ? "ok" : "err",
                    rec.toolName.c_str());
            }
            if (theme_.codeFont() != nullptr) {
                ImGui::PopFont();
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();
    }

    boxes_.endBox();
}

}
