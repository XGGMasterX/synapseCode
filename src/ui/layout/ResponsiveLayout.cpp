#include "synapse/ui/layout/ResponsiveLayout.hpp"

#include <algorithm>

namespace synapse::ui::layout {

LayoutMetrics ResponsiveLayout::compute(
    const ImVec2& viewportSize,
    bool showLeftPanel,
    bool showRightPanel) const {
    LayoutMetrics m;
    const float width = std::max(viewportSize.x, 360.0f);
    const float height = std::max(viewportSize.y, 320.0f);

    if (width >= 1280.0f) {
        m.breakpoint = Breakpoint::Wide;
    } else if (width >= 880.0f) {
        m.breakpoint = Breakpoint::Medium;
    } else {
        m.breakpoint = Breakpoint::Compact;
    }

    m.topBarHeight = (m.breakpoint == Breakpoint::Compact) ? 92.0f : 56.0f;
    m.statusBarHeight = 34.0f;
    m.outerPadding = 8.0f;
    m.gap = 8.0f;

    const float usableWidth = std::max(width - 2.0f * m.outerPadding, 200.0f);
    m.workspaceHeight = std::max(
        height - m.topBarHeight - m.statusBarHeight - 2.0f * m.outerPadding - 2.0f * m.gap,
        160.0f);

    if (m.breakpoint == Breakpoint::Compact) {
        m.leftColumnWidth = usableWidth;
        m.centerColumnWidth = usableWidth;
        m.rightColumnWidth = usableWidth;
        return m;
    }

    if (m.breakpoint == Breakpoint::Medium) {
        m.leftColumnWidth = showLeftPanel ? std::clamp(usableWidth * 0.27f, 220.0f, 300.0f) : 0.0f;
        m.rightColumnWidth = showRightPanel ? std::clamp(usableWidth * 0.34f, 280.0f, 380.0f) : 0.0f;
        const float gaps = (showLeftPanel ? m.gap : 0.0f) + (showRightPanel ? m.gap : 0.0f);
        m.centerColumnWidth = std::max(usableWidth - m.leftColumnWidth - m.rightColumnWidth - gaps, 240.0f);
        return m;
    }

    m.leftColumnWidth = showLeftPanel ? std::clamp(usableWidth * 0.21f, 250.0f, 340.0f) : 0.0f;
    m.rightColumnWidth = showRightPanel ? std::clamp(usableWidth * 0.27f, 320.0f, 440.0f) : 0.0f;
    const float gaps = (showLeftPanel ? m.gap : 0.0f) + (showRightPanel ? m.gap : 0.0f);
    m.centerColumnWidth = std::max(usableWidth - m.leftColumnWidth - m.rightColumnWidth - gaps, 360.0f);
    return m;
}

}
