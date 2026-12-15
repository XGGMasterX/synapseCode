#include "synapse/ui/views/ActivityBarView.hpp"

namespace synapse::ui::views {

ActivityBarView::ActivityBarView(
    core::i18n::ILocalizationService& i18n,
    const widgets::BoxWidgets& boxes)
    : i18n_(i18n), boxes_(boxes) {}

void ActivityBarView::render(const ImVec2& size, WorkbenchState& state) {
    if (!boxes_.beginBox("##ActivityRailBox", size, false, ImVec2(5.0f, 6.0f))) {
        boxes_.endBox();
        return;
    }

    const bool isCompact = state.breakpoint == layout::Breakpoint::Compact;

    const bool expActive = isCompact
                               ? (state.compactTab == layout::CompactTab::Explorer)
                               : (state.showLeftSidebar && state.leftSection == SidebarSection::Explorer);
    if (boxes_.boxActivityButton(
            "##ActExplorer",
            widgets::ActivityIcon::Explorer,
            i18n_.translate("topbar.explorer"),
            expActive)) {
        if (isCompact) {
            state.compactTab = (state.compactTab == layout::CompactTab::Explorer)
                                   ? layout::CompactTab::Editor
                                   : layout::CompactTab::Explorer;
        } else if (state.showLeftSidebar && state.leftSection == SidebarSection::Explorer) {
            state.showLeftSidebar = false;
        } else {
            state.leftSection = SidebarSection::Explorer;
            state.showLeftSidebar = true;
        }
    }

    const bool searchActive = isCompact
                                  ? (state.compactTab == layout::CompactTab::Search)
                                  : (state.showLeftSidebar && state.leftSection == SidebarSection::Search);
    if (boxes_.boxActivityButton(
            "##ActSearch",
            widgets::ActivityIcon::Search,
            i18n_.translate("topbar.search"),
            searchActive)) {
        if (isCompact) {
            state.compactTab = (state.compactTab == layout::CompactTab::Search)
                                   ? layout::CompactTab::Editor
                                   : layout::CompactTab::Search;
        } else if (state.showLeftSidebar && state.leftSection == SidebarSection::Search) {
            state.showLeftSidebar = false;
        } else {
            state.leftSection = SidebarSection::Search;
            state.showLeftSidebar = true;
        }
    }

    const bool scActive = isCompact
                              ? (state.compactTab == layout::CompactTab::SourceControl)
                              : (state.showLeftSidebar && state.leftSection == SidebarSection::SourceControl);
    if (boxes_.boxActivityButton(
            "##ActSourceControl",
            widgets::ActivityIcon::SourceControl,
            i18n_.translate("git.title"),
            scActive)) {
        if (isCompact) {
            state.compactTab = (state.compactTab == layout::CompactTab::SourceControl)
                                   ? layout::CompactTab::Editor
                                   : layout::CompactTab::SourceControl;
        } else if (state.showLeftSidebar && state.leftSection == SidebarSection::SourceControl) {
            state.showLeftSidebar = false;
        } else {
            state.leftSection = SidebarSection::SourceControl;
            state.showLeftSidebar = true;
        }
    }

    const bool projActive = isCompact
                                ? (state.compactTab == layout::CompactTab::Project)
                                : (state.showLeftSidebar && state.leftSection == SidebarSection::Project);
    if (boxes_.boxActivityButton(
            "##ActProject",
            widgets::ActivityIcon::Project,
            i18n_.translate("topbar.project"),
            projActive)) {
        if (isCompact) {
            state.compactTab = (state.compactTab == layout::CompactTab::Project)
                                   ? layout::CompactTab::Editor
                                   : layout::CompactTab::Project;
        } else if (state.showLeftSidebar && state.leftSection == SidebarSection::Project) {
            state.showLeftSidebar = false;
        } else {
            state.leftSection = SidebarSection::Project;
            state.showLeftSidebar = true;
        }
    }

    const bool axActive = isCompact
                              ? (state.compactTab == layout::CompactTab::Ax)
                              : state.showRightSidebar;
    if (boxes_.boxActivityButton(
            "##ActAx",
            widgets::ActivityIcon::Ax,
            i18n_.translate("topbar.ax_panel"),
            axActive)) {
        if (isCompact) {
            state.compactTab = (state.compactTab == layout::CompactTab::Ax)
                                   ? layout::CompactTab::Editor
                                   : layout::CompactTab::Ax;
        } else {
            state.showRightSidebar = !state.showRightSidebar;
        }
    }

    boxes_.endBox();
}

}
