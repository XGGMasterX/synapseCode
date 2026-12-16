#pragma once

#include <filesystem>
#include <string>

namespace synapse::core::platform {

std::filesystem::path currentExecutablePath();
std::filesystem::path resolveResourcesDirectory();
bool isExecutableFile(const std::filesystem::path& path);
std::string findExecutableInPath(const std::string& name);
std::filesystem::path homeDirectory();
std::filesystem::path userConfigDirectory();
std::string sharedLibraryExtension();
std::string gradleWrapperName();
std::string executableSuffix();

}
