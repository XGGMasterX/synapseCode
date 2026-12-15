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
    Search,
    SourceControl,
    Editor,
    Project,
    Ax
};

struct LayoutMetrics {
    Breakpoint breakpoint{Breakpoint::Wide};
    float topBarHeight{32.0f};
    float statusBarHeight{24.0f};
    float activityBarWidth{42.0f};
    float splitterThickness{5.0f};
    float gap{5.0f};
    float outerPadding{5.0f};
    float leftColumnWidth{250.0f};
    float rightColumnWidth{330.0f};
    float centerColumnWidth{600.0f};
    float workspaceHeight{600.0f};
    float editorHeight{400.0f};
    float bottomPanelHeight{190.0f};
};

class ResponsiveLayout {
public:
    LayoutMetrics compute(
        const ImVec2& viewportSize,
        bool showLeftSidebar,
        bool showRightSidebar,
        bool showBottomPanel,
        float desiredLeftWidth,
        float desiredRightWidth,
        float desiredBottomHeight) const;
};

}
