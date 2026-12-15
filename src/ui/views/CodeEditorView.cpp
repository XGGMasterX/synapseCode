#include "synapse/ui/views/CodeEditorView.hpp"

#include <algorithm>
#include <filesystem>

namespace synapse::ui::views {

namespace {

std::string formatBreadcrumbs(
    const std::filesystem::path& workspaceRoot,
    const std::filesystem::path& filePath) {
    std::error_code ec;
    const auto rel = workspaceRoot.empty()
                         ? filePath
                         : std::filesystem::relative(filePath, workspaceRoot, ec);
    const auto displayPath = ec ? filePath : rel;
    std::string out;
    bool first = true;
    for (const auto& part : displayPath) {
        if (!first) {
            out += "  /  ";
        }
        out += part.string();
        first = false;
    }
    return out;
}

}

CodeEditorView::CodeEditorView(
    core::i18n::ILocalizationService& i18n,
    core::project::WorkspaceService& workspace,
    core::editor::EditorService& editor,
    const core::syntax::SyntaxTokenizerRegistry& tokenizers,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme)
    : i18n_(i18n),
      workspace_(workspace),
      editor_(editor),
      boxes_(boxes),
      theme_(theme),
      codeWidget_(tokenizers, theme) {}

void CodeEditorView::jumpToLine(std::size_t oneBasedLine) {
    codeWidget_.jumpToLine(oneBasedLine);
}

core::editor::CursorPosition CodeEditorView::cursorPosition() const noexcept {
    return codeWidget_.cursorPosition();
}

void CodeEditorView::render(const ImVec2& size) {
    if (!boxes_.beginBox("##CodeEditorBox", size, false, ImVec2(0.0f, 0.0f))) {
        boxes_.endBox();
        return;
    }

    const auto& p = theme_.palette();
    const auto& tabs = editor_.tabs();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.headerBg);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    if (ImGui::BeginChild(
            "##EditorTabStrip",
            ImVec2(0.0f, 28.0f),
            ImGuiChildFlags_None,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 stripPos = ImGui::GetWindowPos();
        const float stripW = ImGui::GetWindowWidth();
        draw->AddLine(
            ImVec2(stripPos.x, stripPos.y + 27.0f),
            ImVec2(stripPos.x + stripW, stripPos.y + 27.0f),
            ImGui::GetColorU32(p.borderSubtle));

        std::optional<std::size_t> tabToClose;
        for (std::size_t i = 0; i < tabs.size(); ++i) {
            const bool isActive = editor_.activeIndex().has_value() && *editor_.activeIndex() == i;
            bool closeRequested = false;
            if (boxes_.boxTab(
                    "##tab_" + std::to_string(i),
                    tabs[i].document->displayName(),
                    isActive,
                    tabs[i].document->isDirty(),
                    &closeRequested)) {
                editor_.setActiveTab(i);
            }
            if (closeRequested) {
                tabToClose = i;
            }
            if (i + 1 < tabs.size()) {
                ImGui::SameLine(0.0f, 0.0f);
            }
        }
        if (tabToClose.has_value()) {
            editor_.closeTab(*tabToClose);
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    const auto* activeDoc = editor_.activeDocument();
    if (activeDoc == nullptr) {
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const std::string title = i18n_.translate("editor.empty_title");
        const std::string hint = i18n_.translate("editor.empty_hint");
        const ImVec2 titleSz = ImGui::CalcTextSize(title.c_str());
        const ImVec2 hintSz = ImGui::CalcTextSize(hint.c_str());
        ImGui::SetCursorPos(ImVec2(
            std::max(16.0f, (avail.x - titleSz.x) * 0.5f),
            std::max(40.0f, avail.y * 0.42f)));
        ImGui::TextColored(p.textSecondary, "%s", title.c_str());
        ImGui::SetCursorPos(ImVec2(
            std::max(16.0f, (avail.x - hintSz.x) * 0.5f),
            ImGui::GetCursorPosY() + 4.0f));
        ImGui::TextColored(p.textMuted, "%s", hint.c_str());
        boxes_.endBox();
        return;
    }

    const std::string breadcrumb = formatBreadcrumbs(workspace_.rootPath(), activeDoc->path());
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.boxBg);
    if (ImGui::BeginChild(
            "##BreadcrumbBar",
            ImVec2(0.0f, 22.0f),
            ImGuiChildFlags_None,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 bPos = ImGui::GetWindowPos();
        const float bw = ImGui::GetWindowWidth();
        draw->AddLine(
            ImVec2(bPos.x, bPos.y + 21.0f),
            ImVec2(bPos.x + bw, bPos.y + 21.0f),
            ImGui::GetColorU32(p.borderSubtle));
        ImGui::SetCursorPos(ImVec2(12.0f, 3.0f));
        ImGui::TextColored(p.textMuted, "%s", breadcrumb.c_str());
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    const std::string docPath = activeDoc->path().generic_string();
    if (syncedPath_ != docPath || syncedContent_ != activeDoc->content()) {
        syncedPath_ = docPath;
        syncedContent_ = activeDoc->content();
        codeWidget_.setText(syncedContent_);
    }
    codeWidget_.setTabSize(workspace_.config().tabSize);

    const ImVec2 editorAvail = ImGui::GetContentRegionAvail();
    if (codeWidget_.render("##CodeCanvas", activeDoc->languageId(), editorAvail)) {
        syncedContent_ = codeWidget_.text();
        editor_.applyEdit(syncedContent_, "edit");
    }

    boxes_.endBox();
}

}
