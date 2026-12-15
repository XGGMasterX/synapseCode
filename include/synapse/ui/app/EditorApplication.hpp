#pragma once

#include <filesystem>

namespace synapse::ui::app {

class EditorApplication {
public:
    explicit EditorApplication(std::filesystem::path initialWorkspace);
    int run();

private:
    static std::filesystem::path resolveI18nDirectory();

    std::filesystem::path initialWorkspace_;
};

}
