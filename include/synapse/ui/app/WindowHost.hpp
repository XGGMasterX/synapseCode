#pragma once

#include "synapse/ui/theme/ThemeEngine.hpp"

#include <functional>
#include <string>

struct GLFWwindow;

namespace synapse::ui::app {

class WindowHost {
public:
    WindowHost() = default;
    ~WindowHost();

    WindowHost(const WindowHost&) = delete;
    WindowHost& operator=(const WindowHost&) = delete;

    bool initialize(const std::string& title, int width, int height, theme::ThemeEngine& theme);
    void runLoop(const std::function<void()>& renderFrame, const theme::ThemeEngine* theme = nullptr);
    void shutdown();

private:
    GLFWwindow* window_{nullptr};
    bool imguiInitialized_{false};
    bool glfwInitialized_{false};
};

}
