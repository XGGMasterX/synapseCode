#pragma once

#include <imgui.h>

namespace synapse::ui::views {

class IView {
public:
    virtual ~IView() = default;
    virtual void render(const ImVec2& size) = 0;
};

}
