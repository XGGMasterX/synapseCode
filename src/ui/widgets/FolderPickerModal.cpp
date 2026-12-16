#include "synapse/ui/widgets/FolderPickerModal.hpp"
#include "synapse/core/platform/PlatformUtils.hpp"

#include <algorithm>
#include <cctype>
#include <imgui_stdlib.h>

namespace synapse::ui::widgets {

namespace {

std::string toLowerCopy(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

}

FolderPickerModal::FolderPickerModal(
    core::i18n::ILocalizationService& i18n,
    const core::filesystem::IFileSystem& fileSystem,
    const BoxWidgets& boxes,
    const theme::ThemeEngine& theme)
    : i18n_(i18n),
      fileSystem_(fileSystem),
      boxes_(boxes),
      theme_(theme) {}

void FolderPickerModal::open(
    const std::filesystem::path& startDir,
    const std::string& title,
    std::function<void(const std::filesystem::path&)> onSelected) {
    title_ = title;
    onSelected_ = std::move(onSelected);
    filterInput_.clear();

    std::filesystem::path initial = startDir;
    if (initial.empty() || !fileSystem_.isDirectory(initial)) {
        if (!initial.empty() && initial.has_parent_path() && fileSystem_.isDirectory(initial.parent_path())) {
            initial = initial.parent_path();
        } else {
            initial = core::platform::homeDirectory();
        }
    }
    if (initial.empty() || !fileSystem_.isDirectory(initial)) {
        std::error_code ec;
        initial = std::filesystem::current_path(ec);
    }

    navigateTo(initial);
    openRequested_ = true;
}

std::string FolderPickerModal::detectProjectTag(const std::filesystem::path& dir) const {
    if (fileSystem_.isRegularFile(dir / "CMakeLists.txt")) {
        return "CMake";
    }
    if (fileSystem_.isRegularFile(dir / "build.gradle") ||
        fileSystem_.isRegularFile(dir / "build.gradle.kts") ||
        fileSystem_.isRegularFile(dir / "settings.gradle") ||
        fileSystem_.isRegularFile(dir / "settings.gradle.kts")) {
        return "Gradle";
    }
    if (fileSystem_.isDirectory(dir / ".git")) {
        return "Git";
    }
    return {};
}

void FolderPickerModal::navigateTo(const std::filesystem::path& dir) {
    if (dir.empty() || !fileSystem_.isDirectory(dir)) {
        return;
    }
    std::error_code ec;
    const auto canon = std::filesystem::weakly_canonical(dir, ec);
    currentDir_ = ec ? dir : canon;
    pathInput_ = currentDir_.generic_string();
    selectedDir_.clear();
    refreshEntries();
}

void FolderPickerModal::refreshEntries() {
    entries_.clear();
    const auto list = fileSystem_.listDirectory(currentDir_, true);
    for (const auto& item : list) {
        if (!item.isDirectory) {
            continue;
        }
        if (!showHidden_ && !item.name.empty() && item.name[0] == '.') {
            continue;
        }
        DirRow row;
        row.path = item.path;
        row.name = item.name;
        row.projectTag = detectProjectTag(item.path);
        entries_.push_back(std::move(row));
    }
}

void FolderPickerModal::render() {
    if (openRequested_) {
        ImGui::OpenPopup("##SynapseFolderPickerModal");
        openRequested_ = false;
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImVec2 modalSize(
        std::clamp(viewport->WorkSize.x * 0.62f, 520.0f, 780.0f),
        std::clamp(viewport->WorkSize.y * 0.68f, 380.0f, 560.0f));
    ImGui::SetNextWindowSize(modalSize, ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (!ImGui::BeginPopupModal(
            "##SynapseFolderPickerModal",
            nullptr,
            ImGuiWindowFlags_NoTitleBar)) {
        return;
    }

    const auto& p = theme_.palette();
    const std::string headerTitle = title_.empty() ? i18n_.translate("picker.title") : title_;
    boxes_.boxHeaderBar(headerTitle, i18n_.translate("picker.hint"));
    ImGui::Spacing();

    const bool hasParent = currentDir_.has_parent_path() && currentDir_.parent_path() != currentDir_;
    if (boxes_.boxButton("..##FPUp", ImVec2(32.0f, 24.0f), false, !hasParent)) {
        navigateTo(currentDir_.parent_path());
    }
    ImGui::SameLine(0.0f, 6.0f);
    const float hiddenW = 86.0f;
    ImGui::SetNextItemWidth(std::max(ImGui::GetContentRegionAvail().x - hiddenW - 8.0f, 160.0f));
    if (ImGui::InputText("##FPPathBar", &pathInput_, ImGuiInputTextFlags_EnterReturnsTrue)) {
        if (fileSystem_.isDirectory(pathInput_)) {
            navigateTo(pathInput_);
        }
    }
    ImGui::SameLine(0.0f, 6.0f);
    if (ImGui::Checkbox(i18n_.translate("picker.hidden").c_str(), &showHidden_)) {
        refreshEntries();
    }

    ImGui::Spacing();
    const float footerH = 62.0f;
    const float bodyH = std::max(ImGui::GetContentRegionAvail().y - footerH, 160.0f);
    const float placesW = 148.0f;

    ImGui::BeginChild("##FPPlaces", ImVec2(placesW, bodyH), ImGuiChildFlags_Borders);
    {
        ImGui::TextColored(p.textMuted, "%s", i18n_.translate("picker.places").c_str());
        ImGui::Separator();
        ImGui::Spacing();

        auto placeButton = [&](const std::string& label, const std::filesystem::path& target) {
            if (target.empty() || !fileSystem_.isDirectory(target)) {
                return;
            }
            const bool active = (currentDir_ == target);
            if (boxes_.boxListRow("##FPPlace_" + label, label, "", active)) {
                navigateTo(target);
            }
        };

        const auto home = core::platform::homeDirectory();
        placeButton(i18n_.translate("picker.home"), home);
        if (!home.empty()) {
            placeButton("Desktop", home / "Desktop");
            placeButton("Documents", home / "Documents");
            placeButton("Projects", home / "Projects");
            placeButton("Desktop/Projects", home / "Desktop" / "Projects");
        }
#ifdef _WIN32
        for (char letter = 'C'; letter <= 'Z'; ++letter) {
            std::string drive;
            drive.push_back(letter);
            drive += ":/";
            placeButton(drive, drive);
        }
#else
        placeButton("/", "/");
#endif
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, 8.0f);

    ImGui::BeginChild("##FPListPanel", ImVec2(0.0f, bodyH), ImGuiChildFlags_Borders);
    {
        const std::string fltHint = i18n_.translate("picker.filter");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##FPFilter", fltHint.c_str(), &filterInput_);
        ImGui::Spacing();

        const std::string needle = toLowerCopy(filterInput_);
        ImGui::BeginChild("##FPDirScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
        bool anyShown = false;
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            const auto& row = entries_[i];
            if (!needle.empty() && toLowerCopy(row.name).find(needle) == std::string::npos) {
                continue;
            }
            anyShown = true;
            const bool isSelected = (!selectedDir_.empty() && selectedDir_ == row.path);
            const ImVec4* tagColor = row.projectTag.empty() ? nullptr : &p.accent;
            if (boxes_.boxTreeRow(
                    "##FPDir_" + std::to_string(i),
                    0,
                    row.name,
                    "",
                    true,
                    false,
                    isSelected,
                    tagColor,
                    row.projectTag)) {
                selectedDir_ = row.path;
            }
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                navigateTo(row.path);
                break;
            }
        }
        if (!anyShown) {
            ImGui::TextColored(p.textMuted, "%s", i18n_.translate("picker.empty").c_str());
        }
        ImGui::EndChild();
    }
    ImGui::EndChild();

    ImGui::Spacing();
    const std::filesystem::path effectiveSelection = selectedDir_.empty() ? currentDir_ : selectedDir_;
    ImGui::TextColored(p.textSecondary, "%s: %s",
                       i18n_.translate("picker.selected").c_str(),
                       effectiveSelection.generic_string().c_str());

    ImGui::Spacing();
    bool confirmed = boxes_.boxButton(
        i18n_.translate("picker.select") + "##FPSelectBtn",
        ImVec2(150.0f, 26.0f),
        true,
        effectiveSelection.empty());
    ImGui::SameLine(0.0f, 8.0f);
    if (!selectedDir_.empty()) {
        if (boxes_.boxButton(i18n_.translate("picker.enter_folder") + "##FPEnterBtn", ImVec2(110.0f, 26.0f))) {
            navigateTo(selectedDir_);
        }
        ImGui::SameLine(0.0f, 8.0f);
    }
    bool cancelled = boxes_.boxButton(
        i18n_.translate("explorer.cancel") + "##FPCancelBtn",
        ImVec2(96.0f, 26.0f));
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        cancelled = true;
    }

    if (confirmed && !effectiveSelection.empty()) {
        auto cb = std::move(onSelected_);
        onSelected_ = {};
        ImGui::CloseCurrentPopup();
        if (cb) {
            cb(effectiveSelection);
        }
    } else if (cancelled) {
        onSelected_ = {};
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

}
