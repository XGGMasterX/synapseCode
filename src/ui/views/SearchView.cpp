#include "synapse/ui/views/SearchView.hpp"

#include <algorithm>
#include <imgui_stdlib.h>

namespace synapse::ui::views {

SearchView::SearchView(
    core::i18n::ILocalizationService& i18n,
    core::project::WorkspaceService& workspace,
    core::editor::EditorService& editor,
    core::ax::AgentToolRegistry& toolRegistry,
    const widgets::BoxWidgets& boxes,
    const theme::ThemeEngine& theme,
    std::function<void(std::size_t)> onMatchOpened)
    : i18n_(i18n),
      workspace_(workspace),
      editor_(editor),
      toolRegistry_(toolRegistry),
      boxes_(boxes),
      theme_(theme),
      onMatchOpened_(std::move(onMatchOpened)) {}

void SearchView::runSearch() {
    matches_.clear();
    lastExecutedQuery_ = query_;
    if (query_.empty()) {
        return;
    }
    const auto res = toolRegistry_.execute("code.search", {{"query", query_}, {"maxResults", 80}});
    if (!res.ok || !res.data.contains("matches") || !res.data["matches"].is_array()) {
        return;
    }
    for (const auto& m : res.data["matches"]) {
        matches_.push_back(SearchMatch{
            m.value("file", ""),
            m.value("line", static_cast<std::size_t>(1)),
            m.value("preview", ""),
        });
    }
}

void SearchView::render(const ImVec2& size) {
    if (!boxes_.beginBox("##SearchBox", size, false, ImVec2(0.0f, 0.0f))) {
        boxes_.endBox();
        return;
    }

    const std::string meta = lastExecutedQuery_.empty()
                                 ? ""
                                 : i18n_.format("search.matches_count", {{"count", std::to_string(matches_.size())}});
    boxes_.boxHeaderBar(i18n_.translate("search.title"), meta);

    ImGui::BeginChild("##SearchInputWrap", ImVec2(0.0f, 34.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(6.0f, 5.0f));
    ImGui::SetNextItemWidth(std::max(ImGui::GetContentRegionAvail().x - 6.0f, 40.0f));
    const std::string placeholder = i18n_.translate("search.placeholder");
    if (ImGui::InputTextWithHint(
            "##WorkspaceSearchInput",
            placeholder.c_str(),
            &query_,
            ImGuiInputTextFlags_EnterReturnsTrue)) {
        runSearch();
    }
    ImGui::EndChild();

    const auto& p = theme_.palette();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 2.0f));
    ImGui::BeginChild("##SearchResultsScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
    if (lastExecutedQuery_.empty()) {
        ImGui::SetCursorPos(ImVec2(10.0f, 8.0f));
        ImGui::TextWrapped("%s", i18n_.translate("search.empty").c_str());
    } else if (matches_.empty()) {
        ImGui::SetCursorPos(ImVec2(10.0f, 8.0f));
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("search.no_results").c_str());
    } else {
        for (std::size_t i = 0; i < matches_.size(); ++i) {
            const auto& m = matches_[i];
            if (boxes_.boxListRow(
                    "##sr_" + std::to_string(i),
                    m.file,
                    ":" + std::to_string(m.line),
                    false)) {
                const auto fullPath = workspace_.rootPath() / m.file;
                if (editor_.openFile(fullPath) && onMatchOpened_) {
                    onMatchOpened_(m.line);
                }
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    boxes_.endBox();
}

}
