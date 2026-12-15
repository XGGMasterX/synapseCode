#include "synapse/ui/views/BottomPanelView.hpp"

#include <algorithm>
#include <imgui_stdlib.h>
#include <sstream>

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

    auto buildActiveTabText = [&]() -> std::string {
        if (activeTab_ == 0) {
            return buildService_.outputLog();
        }
        if (activeTab_ == 1) {
            std::ostringstream ss;
            for (const auto& entry : consoleLog_) {
                ss << "> " << entry.command << "\n" << entry.output;
                if (!entry.output.empty() && entry.output.back() != '\n') {
                    ss << "\n";
                }
            }
            return ss.str();
        }
        std::ostringstream ss;
        for (const auto& rec : toolRegistry_.history()) {
            ss << "[" << (rec.result.ok ? "ok" : "err") << "] " << rec.toolName << "\n";
        }
        return ss.str();
    };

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
            ImGui::SetCursorPos(ImVec2(std::max(ImGui::GetCursorPosX(), rightCursor - 2.0f * (rightBtnW + 4.0f)), 3.0f));
            if (boxes_.boxButton(i18n_.translate("build.stop") + "##StopBottom", ImVec2(rightBtnW, 22.0f), true)) {
                buildService_.stop();
            }
        }
        ImGui::SameLine();
        ImGui::SetCursorPos(ImVec2(std::max(ImGui::GetCursorPosX(), rightCursor - (rightBtnW + 4.0f)), 3.0f));
        if (boxes_.boxButton(i18n_.translate("panel.copy") + "##CopyBottom", ImVec2(rightBtnW, 22.0f), false)) {
            const std::string textToCopy = buildActiveTabText();
            if (!textToCopy.empty()) {
                ImGui::SetClipboardText(textToCopy.c_str());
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

    auto renderSelectableLog = [&](const char* widgetId, std::string content, const ImVec2& areaSize) {
        if (theme_.codeFont() != nullptr) {
            ImGui::PushFont(theme_.codeFont());
        }
        ImGui::PushStyleColor(ImGuiCol_FrameBg, p.boxBg);
        ImGui::PushStyleColor(ImGuiCol_Text, p.textPrimary);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 6.0f));
        ImGui::InputTextMultiline(
            widgetId,
            &content,
            areaSize,
            ImGuiInputTextFlags_ReadOnly);
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
        if (theme_.codeFont() != nullptr) {
            ImGui::PopFont();
        }
    };

    if (activeTab_ == 0) {
        std::string log = buildService_.outputLog();
        if (log.empty()) {
            log = i18n_.translate("build.empty_output");
        }
        renderSelectableLog("##BuildSelectableLog", std::move(log), ImGui::GetContentRegionAvail());
    } else if (activeTab_ == 1) {
        const float logH = std::max(ImGui::GetContentRegionAvail().y - 34.0f, 40.0f);
        renderSelectableLog("##CliSelectableLog", buildActiveTabText(), ImVec2(-1.0f, logH));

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
        renderSelectableLog("##OutputSelectableLog", buildActiveTabText(), ImGui::GetContentRegionAvail());
    }

    boxes_.endBox();
}

}
