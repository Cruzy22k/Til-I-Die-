#include "game/settings.h"

#include <nlohmann/json.hpp>
#include <cmath>
#include <fstream>

bool loadSettings(const std::string& path, GameSettings& settings, std::string& error) {
    std::ifstream file(path);
    if (!file.is_open()) {
        error = "settings file could not be opened";
        return false;
    }

    try {
        const nlohmann::json document = nlohmann::json::parse(file);
        GameSettings loaded;
        loaded.width = document.at("width").get<int>();
        loaded.height = document.at("height").get<int>();
        loaded.fullscreen = document.at("fullscreen").get<bool>();
        if (!document.at("fpsCap").is_null())
            loaded.fpsCap = document.at("fpsCap").get<int>();
        loaded.mouseSensitivity = document.at("mouseSens").get<float>();
        if (loaded.width < 640 || loaded.width > 7680 ||
            loaded.height < 480 || loaded.height > 4320 ||
            (loaded.fpsCap && (*loaded.fpsCap < 15 || *loaded.fpsCap > 360)) ||
            !std::isfinite(loaded.mouseSensitivity) ||
            loaded.mouseSensitivity < 0.1f || loaded.mouseSensitivity > 3.0f) {
            error = "settings values are outside supported limits";
            return false;
        }
        settings = loaded;
        error.clear();
        return true;
    } catch (const nlohmann::json::exception& exception) {
        error = exception.what();
        return false;
    }
}

bool saveSettings(const std::string& path, const GameSettings& settings, std::string& error) {
    nlohmann::json document{
        {"width", settings.width},
        {"height", settings.height},
        {"fullscreen", settings.fullscreen},
        {"fpsCap", settings.fpsCap ? nlohmann::json(*settings.fpsCap) : nlohmann::json(nullptr)},
        {"mouseSens", settings.mouseSensitivity}
    };
    std::ofstream file(path, std::ios::trunc);
    if (!file.is_open()) {
        error = "settings file could not be opened for writing";
        return false;
    }
    file << document.dump(2) << '\n';
    file.flush();
    if (!file) {
        error = "settings file could not be written";
        return false;
    }
    error.clear();
    return true;
}
