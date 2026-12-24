#include "game/settings.h"

#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
bool check(bool condition, const char* message) {
    if (!condition)
        std::cerr << message << '\n';
    return condition;
}
}

int main() {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "tilidie-settings-test.json";
    GameSettings expected;
    expected.width = 1920;
    expected.height = 1080;
    expected.fullscreen = true;
    expected.fpsCap = 60;
    expected.mouseSensitivity = 1.4f;
    std::string error;
    if (!check(saveSettings(path.string(), expected, error), "settings save failed"))
        return 1;

    GameSettings loaded;
    if (!check(loadSettings(path.string(), loaded, error), "settings load failed"))
        return 1;
    if (!check(loaded.width == expected.width && loaded.height == expected.height &&
               loaded.fullscreen == expected.fullscreen && loaded.fpsCap == expected.fpsCap &&
               loaded.mouseSensitivity == expected.mouseSensitivity,
               "settings round trip changed values"))
        return 1;

    {
        std::ofstream invalid(path, std::ios::trunc);
        invalid << R"({"width": 100, "height": 720, "fullscreen": false, "fpsCap": null, "mouseSens": 1.0})";
    }
    if (!check(!loadSettings(path.string(), loaded, error), "invalid settings were accepted"))
        return 1;
    if (!check(loaded.width == expected.width, "failed settings load modified active settings"))
        return 1;

    std::error_code removeError;
    std::filesystem::remove(path, removeError);
    if (removeError) {
        std::cerr << "test settings file could not be removed: " << removeError.message() << '\n';
        return 1;
    }
    return 0;
}
