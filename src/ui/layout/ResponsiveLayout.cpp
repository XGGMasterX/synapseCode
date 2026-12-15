#include "synapse/ui/layout/ResponsiveLayout.hpp"

#include <algorithm>

namespace synapse::ui::layout {

LayoutMetrics ResponsiveLayout::compute(
    const ImVec2& viewportSize,
    bool showLeftSidebar,
    bool showRightSidebar,
    bool showBottomPanel,
    float desiredLeftWidth,
    float desiredRightWidth,
    float desiredBottomHeight) const {
    LayoutMetrics m;
    const float width = std::max(viewportSize.x, 400.0f);
    const float height = std::max(viewportSize.y, 320.0f);

    if (width >= 1240.0f) {
        m.breakpoint = Breakpoint::Wide;
    } else if (width >= 820.0f) {
        m.breakpoint = Breakpoint::Medium;
    } else {
        m.breakpoint = Breakpoint::Compact;
    }

    m.topBarHeight = 32.0f;
    m.statusBarHeight = 24.0f;
    m.activityBarWidth = 42.0f;
    m.splitterThickness = 5.0f;
    m.outerPadding = 5.0f;
    m.gap = 5.0f;

    const float usableWidth = std::max(width - 2.0f * m.outerPadding, 240.0f);
    m.workspaceHeight = std::max(
        height - m.topBarHeight - m.statusBarHeight - 2.0f * m.outerPadding - 2.0f * m.gap,
        160.0f);

    const float afterRailWidth = std::max(usableWidth - m.activityBarWidth - m.gap, 180.0f);

    if (m.breakpoint == Breakpoint::Compact) {
        m.leftColumnWidth = afterRailWidth;
        m.centerColumnWidth = afterRailWidth;
        m.rightColumnWidth = afterRailWidth;
    } else {
        const float maxLeft = std::min(420.0f, afterRailWidth * 0.35f);
        const float maxRight = std::min(480.0f, afterRailWidth * 0.38f);
        m.leftColumnWidth = showLeftSidebar ? std::clamp(desiredLeftWidth, 180.0f, std::max(180.0f, maxLeft)) : 0.0f;
        m.rightColumnWidth = showRightSidebar ? std::clamp(desiredRightWidth, 240.0f, std::max(240.0f, maxRight)) : 0.0f;

        const float splittersW =
            (showLeftSidebar ? m.splitterThickness : 0.0f) +
            (showRightSidebar ? m.splitterThickness : 0.0f);

        m.centerColumnWidth = std::max(
            afterRailWidth - m.leftColumnWidth - m.rightColumnWidth - splittersW,
            240.0f);
    }

    if (showBottomPanel) {
        const float maxBottom = std::max(110.0f, m.workspaceHeight * 0.50f);
        m.bottomPanelHeight = std::clamp(desiredBottomHeight, 100.0f, maxBottom);
        m.editorHeight = std::max(m.workspaceHeight - m.bottomPanelHeight - m.splitterThickness, 120.0f);
    } else {
        m.bottomPanelHeight = 0.0f;
        m.editorHeight = m.workspaceHeight;
    }

    return m;
}

}
