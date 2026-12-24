#pragma once

#include <optional>
#include <string>

struct GameSettings {
    int width = 1280;
    int height = 720;
    bool fullscreen = false;
    std::optional<int> fpsCap;
    float mouseSensitivity = 1.0f;
};

bool loadSettings(const std::string& path, GameSettings& settings, std::string& error);
bool saveSettings(const std::string& path, const GameSettings& settings, std::string& error);
