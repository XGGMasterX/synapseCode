#pragma once

#include <imgui.h>

namespace synapse::ui::layout {

enum class Breakpoint {
    Compact,
    Medium,
    Wide
};

enum class CompactTab {
    Explorer,
    Editor,
    Project,
    Ax
};

struct LayoutMetrics {
    Breakpoint breakpoint{Breakpoint::Wide};
    float topBarHeight{54.0f};
    float statusBarHeight{34.0f};
    float gap{8.0f};
    float outerPadding{8.0f};
    float leftColumnWidth{280.0f};
    float rightColumnWidth{360.0f};
    float centerColumnWidth{600.0f};
    float workspaceHeight{600.0f};
};

class ResponsiveLayout {
public:
    LayoutMetrics compute(
        const ImVec2& viewportSize,
        bool showLeftPanel,
        bool showRightPanel) const;
};

}
