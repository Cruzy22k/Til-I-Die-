#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include "engine/assets/model.h"
#include "engine/core/jobs.h"
#include "engine/render/renderer.h"
#include "engine/core/math.h"
#include "game/cold_exposure.h"
#include "game/radiation.h"
#include "game/settings.h"
#include "game/torch_battery.h"
#include "game/world.h"

namespace {
constexpr float FIXED_STEP = 1.0f / 60.0f;
constexpr float PLAYER_SPEED = 3.0f;
constexpr float PLAYER_RADIUS = 0.3f;
constexpr int MENU_ITEM_COUNT = 4;
constexpr float HORIZONTAL_FOV = 75.0f * 0.0174532925f;

enum class GameScreen {
    Title,
    Playing,
    Pause,
    DeathGrace,
    DeathMenu
};

struct Resolution {
    int width;
    int height;
};

struct Player {
    float x = 0.0f;
    float z = 0.0f;
    float yaw = 0.0f;
    float pitch = 0.2f;
    bool torchOn = true;

    void look(float mouseX, float mouseY, float sensitivity) {
        yaw += mouseX * 0.0025f * sensitivity;
        pitch = std::clamp(pitch + mouseY * 0.002f * sensitivity, -0.15f, 0.75f);
    }

    void update(const World& world, const bool* keyboard, float deltaTime,
                float movementMultiplier) {
        const Vec3 forward{std::sin(yaw), 0.0f, -std::cos(yaw)};
        const Vec3 right{std::cos(yaw), 0.0f, std::sin(yaw)};
        const float forwardAmount = static_cast<float>(keyboard[SDL_SCANCODE_W]) -
                                    static_cast<float>(keyboard[SDL_SCANCODE_S]);
        const float rightAmount = static_cast<float>(keyboard[SDL_SCANCODE_D]) -
                                  static_cast<float>(keyboard[SDL_SCANCODE_A]);
        Vec3 movement = forward * forwardAmount + right * rightAmount;
        const float length = std::sqrt(movement.x * movement.x + movement.z * movement.z);
        if (length > 0.0f) {
            movement = movement * (1.0f / length);
            world.movePlayer(x, z, movement.x * PLAYER_SPEED * movementMultiplier * deltaTime,
                             movement.z * PLAYER_SPEED * movementMultiplier * deltaTime,
                             PLAYER_RADIUS);
        }
    }

    RenderCamera camera(float aspect, float width, float height, float exposure,
                        float roomDarkness, float timeSeconds, float coldness) const {
        const Vec3 forward{std::sin(yaw), 0.0f, -std::cos(yaw)};
        const Vec3 target{x, 1.0f, z};
        const float distance = 6.0f;
        const float horizontalDistance = distance * std::cos(pitch);
        const Vec3 eye = target - forward * horizontalDistance +
                         Vec3{0.0f, distance * std::sin(pitch), 0.0f};
        const Vec3 lightPosition{x, 1.35f, z};
        const Vec3 lightDirection{
            forward.x * std::cos(pitch), -std::sin(pitch),
            forward.z * std::cos(pitch)
        };
        RenderCamera result;
        const float verticalFov = 2.0f * std::atan(
            std::tan(HORIZONTAL_FOV * 0.5f) / aspect);
        result.viewProjection = multiply(
            perspective(verticalFov, aspect, 0.1f, 100.0f),
            lookAt(eye, target, {0.0f, 1.0f, 0.0f}));
        result.lightViewProjection = multiply(
            perspective(1.0f, 1.0f, 0.15f, 24.0f),
            lookAt(lightPosition, lightPosition + lightDirection, {0.0f, 1.0f, 0.0f}));
        result.lightPosition = {lightPosition.x, lightPosition.y, lightPosition.z,
                                torchOn ? 1.0f : 0.0f};
        result.lightDirection = {lightDirection.x, lightDirection.y, lightDirection.z, 0.0f};
        result.cameraPosition = {eye.x, eye.y, eye.z, 1.0f};
        result.screenEffects = {std::clamp(exposure, 0.0f, 1.0f),
                                std::clamp(roomDarkness, 0.0f, 1.0f), timeSeconds,
                                std::clamp(coldness, 0.0f, 1.0f)};
        result.viewport = {width, height, width > 0.0f ? 1.0f / width : 0.0f,
                           height > 0.0f ? 1.0f / height : 0.0f};
        return result;
    }

    RenderObject renderObject() const {
        return {{x, 0.9f, z}, {0.45f, 1.8f, 0.45f}, {0.72f, 0.34f, 0.19f, 1.0f}};
    }
};

std::array<Resolution, 4> resolutionPresets(Resolution currentDisplay) {
    return {{{1280, 720}, {1920, 1080}, {2560, 1440}, currentDisplay}};
}

int selectedResolution(const GameSettings& settings, const std::array<Resolution, 4>& presets) {
    for (int i = 0; i < 3; ++i)
        if (settings.width == presets[i].width && settings.height == presets[i].height)
            return i;
    if (settings.width == presets[3].width && settings.height == presets[3].height)
        return 3;
    return -1;
}

void reportSettingsSave(const std::string& path, const GameSettings& settings) {
    std::string error;
    if (!saveSettings(path, settings, error))
        SDL_Log("Could not save settings '%s': %s", path.c_str(), error.c_str());
}

bool applyFullscreen(SDL_Window* window, GameSettings& settings, bool fullscreen,
                    Resolution currentDisplay) {
    if (fullscreen && !SDL_SetWindowSize(window, currentDisplay.width, currentDisplay.height)) {
        SDL_Log("Could not size window for fullscreen: %s", SDL_GetError());
        return false;
    }
    if (!SDL_SetWindowFullscreen(window, fullscreen)) {
        SDL_Log("Could not change fullscreen mode: %s", SDL_GetError());
        return false;
    }
    settings.fullscreen = fullscreen;
    if (!fullscreen && !SDL_SetWindowSize(window, settings.width, settings.height)) {
        SDL_Log("Could not restore window size: %s", SDL_GetError());
        return false;
    }
    return true;
}

void changeMenuValue(int selected, int direction, GameSettings& settings,
                     SDL_Window* window, const std::array<Resolution, 4>& presets,
                     int& resolutionPreset) {
    if (selected == 0) {
        resolutionPreset = (resolutionPreset + direction + static_cast<int>(presets.size())) %
                           static_cast<int>(presets.size());
        const Resolution next = presets[static_cast<size_t>(resolutionPreset)];
        if (!settings.fullscreen && !SDL_SetWindowSize(window, next.width, next.height)) {
            SDL_Log("Could not change window resolution: %s", SDL_GetError());
            resolutionPreset = (resolutionPreset - direction + static_cast<int>(presets.size())) %
                               static_cast<int>(presets.size());
            return;
        }
        settings.width = next.width;
        settings.height = next.height;
    } else if (selected == 1) {
        applyFullscreen(window, settings, !settings.fullscreen, presets.back());
    } else if (selected == 2) {
        const std::array<std::optional<int>, 5> caps{std::nullopt, 30, 60, 120, 144};
        size_t index = 0;
        for (size_t i = 0; i < caps.size(); ++i)
            if (caps[i] == settings.fpsCap)
                index = i;
        const int next = (static_cast<int>(index) + direction + static_cast<int>(caps.size())) %
                         static_cast<int>(caps.size());
        settings.fpsCap = caps[static_cast<size_t>(next)];
    } else if (selected == 3) {
        settings.mouseSensitivity = std::clamp(
            std::round((settings.mouseSensitivity + direction * 0.1f) * 10.0f) / 10.0f,
            0.1f, 3.0f);
    }
}

RenderUi makeMenuUi(const GameSettings& settings, int selected, float frameMs,
                    int resolutionPreset, uint32_t validationErrors,
                    const RadiationDose& radiationDose,
                    const TorchBattery& torchBattery,
                    std::array<RenderUiRect, 3>& rectangles,
                    std::array<RenderUiText, 13>& text,
                    std::array<char, 32>& resolutionText,
                    std::array<char, 32>& fpsText,
                    std::array<char, 32>& sensitivityText,
                    std::array<char, 64>& radiationText,
                    std::array<char, 64>& frameText,
                    std::array<char, 48>& validationText) {
    const std::array<float, 4> shade{0.015f, 0.025f, 0.035f, 0.76f};
    const std::array<float, 4> panel{0.075f, 0.095f, 0.11f, 0.98f};
    const std::array<float, 4> highlight{0.2f, 0.34f, 0.39f, 0.95f};
    const std::array<float, 4> primary{0.9f, 0.93f, 0.92f, 1.0f};
    const std::array<float, 4> secondary{0.66f, 0.75f, 0.76f, 1.0f};
    rectangles = {{
        {{{0.0f, 0.0f, 1.0f, 1.0f}}, shade},
        {{{0.2f, 0.14f, 0.6f, 0.72f}}, panel},
        {{{0.25f, 0.30f + selected * 0.09f, 0.5f, 0.07f}}, highlight}
    }};

    if (resolutionPreset == 3)
        std::snprintf(resolutionText.data(), resolutionText.size(), "CURRENT DISPLAY");
    else
        std::snprintf(resolutionText.data(), resolutionText.size(), "%d X %d",
                      settings.width, settings.height);
    if (settings.fpsCap)
        std::snprintf(fpsText.data(), fpsText.size(), "%d FPS", *settings.fpsCap);
    else
        std::snprintf(fpsText.data(), fpsText.size(), "UNCAPPED");
    std::snprintf(sensitivityText.data(), sensitivityText.size(), "%.1f X",
                  settings.mouseSensitivity);
    const std::string_view gearName = radiationDose.gearName(radiationDose.gear());
    std::snprintf(radiationText.data(), radiationText.size(),
                  "DOSE: %.1f GEAR: %.*s FILTER: %.0f BATTERY: %.0f SPARES: %u",
                  radiationDose.dose(), static_cast<int>(gearName.size()), gearName.data(),
                  radiationDose.filter(), torchBattery.charge(), torchBattery.spareCount());
    const float fps = frameMs > 0.0f ? 1000.0f / frameMs : 0.0f;
    std::snprintf(frameText.data(), frameText.size(), "FRAME: %.1f MS  FPS: %.0f", frameMs, fps);
    std::snprintf(validationText.data(), validationText.size(),
                  "VALIDATION ERRORS: %u", validationErrors);

    constexpr float size = 2.2f;
    text = {{
        {"SETTINGS", 0.32f, 0.21f, 2.8f, primary},
        {"RESOLUTION", 0.28f, 0.32f, size, primary},
        {resolutionText.data(), 0.59f, 0.32f, size, secondary},
        {"FULLSCREEN", 0.28f, 0.41f, size, primary},
        {settings.fullscreen ? "ON" : "OFF", 0.59f, 0.41f, size, secondary},
        {"FPS CAP", 0.28f, 0.50f, size, primary},
        {fpsText.data(), 0.59f, 0.50f, size, secondary},
        {"MOUSE SENS", 0.28f, 0.59f, size, primary},
        {sensitivityText.data(), 0.59f, 0.59f, size, secondary},
        {radiationText.data(), 0.25f, 0.68f, 1.45f, secondary},
        {frameText.data(), 0.25f, 0.73f, 1.45f, secondary},
        {validationText.data(), 0.25f, 0.77f, 1.45f, secondary},
        {"X GEAR  F TORCH TOGGLE  UP DOWN SELECT  LEFT RIGHT CHANGE  F10 CLOSE",
         0.25f, 0.82f, 1.2f, primary}
    }};
    return {rectangles, text};
}

RenderUi makeHudUi(const Player& player, float radiation, const RadiationDose& radiationDose,
                   const TorchBattery& torchBattery, float frameMs, uint32_t validationErrors,
                   bool torchOn, bool debugVisible,
                   std::array<RenderUiRect, 8>& rectangles,
                   std::array<RenderUiText, 11>& text,
                   std::array<char, 32>& doseText,
                   std::array<char, 48>& gearText,
                   std::array<char, 48>& batteryText,
                   std::array<char, 48>& fpsText,
                   std::array<char, 48>& positionText,
                   std::array<char, 64>& debugRadiationText,
                   std::array<char, 48>& debugGearText,
                   std::array<char, 32>& validationText) {
    const std::array<float, 4> panel{0.015f, 0.025f, 0.035f, 0.78f};
    const std::array<float, 4> barBackground{0.16f, 0.19f, 0.20f, 0.95f};
    const std::array<float, 4> safeDose{0.36f, 0.66f, 0.49f, 1.0f};
    const std::array<float, 4> warningDose{0.86f, 0.59f, 0.24f, 1.0f};
    const std::array<float, 4> criticalDose{0.78f, 0.24f, 0.21f, 1.0f};
    const std::array<float, 4> filterColor{0.37f, 0.66f, 0.76f, 1.0f};
    const std::array<float, 4> batteryColor{0.83f, 0.64f, 0.29f, 1.0f};
    const std::array<float, 4> primary{0.88f, 0.92f, 0.91f, 1.0f};
    const std::array<float, 4> secondary{0.61f, 0.72f, 0.73f, 1.0f};
    const float doseFraction = std::clamp(radiationDose.dose() / RadiationDose::MAX_DOSE,
                                          0.0f, 1.0f);
    const float filterFraction = std::clamp(radiationDose.filter() / RadiationDose::MAX_FILTER,
                                            0.0f, 1.0f);
    const float batteryFraction = std::clamp(
        torchBattery.charge() / TorchBattery::CAPACITY, 0.0f, 1.0f);
    const auto& doseColor = doseFraction >= 0.7f ? criticalDose
        : doseFraction >= 0.3f ? warningDose : safeDose;
    rectangles = {{
        {{{0.02f, 0.79f, 0.29f, 0.19f}}, panel},
        {{{0.035f, 0.855f, 0.26f, 0.010f}}, barBackground},
        {{{0.035f, 0.855f, 0.26f * doseFraction, 0.010f}}, doseColor},
        {{{0.035f, 0.902f, 0.26f, 0.008f}}, barBackground},
        {{{0.035f, 0.902f, 0.26f * filterFraction, 0.008f}}, filterColor},
        {{{0.035f, 0.950f, 0.26f, 0.008f}}, barBackground},
        {{{0.035f, 0.950f, 0.26f * batteryFraction, 0.008f}}, batteryColor},
        {{{0.02f, 0.02f, 0.35f, 0.245f}}, panel}
    }};

    const std::string_view gearName = radiationDose.gearName(radiationDose.gear());
    std::snprintf(doseText.data(), doseText.size(), "DOSE %.1f  RADIATION %.2f",
                  radiationDose.dose(), radiation);
    std::snprintf(gearText.data(), gearText.size(), "GEAR %.*s  FILTER %.0f",
                  static_cast<int>(gearName.size()), gearName.data(), radiationDose.filter());
    std::snprintf(batteryText.data(), batteryText.size(), "BATTERY %.0f  SPARES %u",
                  torchBattery.charge(), torchBattery.spareCount());
    const float fps = frameMs > 0.0f ? 1000.0f / frameMs : 0.0f;
    std::snprintf(fpsText.data(), fpsText.size(), "FPS %.0f  FRAME %.2f MS", fps, frameMs);
    std::snprintf(positionText.data(), positionText.size(), "POS X %.2f Z %.2f",
                  player.x, player.z);
    std::snprintf(debugRadiationText.data(), debugRadiationText.size(),
                  "RADIATION %.2f  DOSE %.1f", radiation, radiationDose.dose());
    std::snprintf(debugGearText.data(), debugGearText.size(), "GEAR %.*s  FILTER %.0f",
                  static_cast<int>(gearName.size()), gearName.data(), radiationDose.filter());
    std::snprintf(validationText.data(), validationText.size(), "VK ERRORS %u",
                  validationErrors);

    text = {{
        {"RADIATION", 0.035f, 0.800f, 1.3f, primary},
        {torchOn ? "TORCH ON" : "TORCH OFF", 0.205f, 0.802f, 1.0f, secondary},
        {doseText.data(), 0.035f, 0.829f, 1.0f, secondary},
        {gearText.data(), 0.035f, 0.877f, 1.0f, secondary},
        {batteryText.data(), 0.035f, 0.924f, 1.0f, secondary},
        {"DEBUG F9", 0.035f, 0.03f, 1.25f, primary},
        {fpsText.data(), 0.035f, 0.064f, 1.15f, secondary},
        {positionText.data(), 0.035f, 0.098f, 1.15f, secondary},
        {debugRadiationText.data(), 0.035f, 0.132f, 1.15f, secondary},
        {debugGearText.data(), 0.035f, 0.166f, 1.15f, secondary},
        {validationText.data(), 0.035f, 0.200f, 1.15f, secondary}
    }};
    return {
        std::span<const RenderUiRect>(rectangles.data(), debugVisible ? rectangles.size() : 7),
        std::span<const RenderUiText>(text.data(), debugVisible ? text.size() : 5)
    };
}

RenderUi makeFrontendUi(GameScreen screen, int selected,
                        std::array<RenderUiRect, 4>& rectangles,
                        std::array<RenderUiText, 7>& text) {
    const std::array<float, 4> shade{0.005f, 0.012f, 0.022f, 0.78f};
    const std::array<float, 4> panel{0.008f, 0.026f, 0.039f, 0.96f};
    const std::array<float, 4> cyan{0.12f, 0.88f, 0.92f, 1.0f};
    const std::array<float, 4> red{0.95f, 0.22f, 0.24f, 1.0f};
    const std::array<float, 4> primary{0.9f, 0.96f, 0.96f, 1.0f};
    const std::array<float, 4> secondary{0.55f, 0.73f, 0.77f, 1.0f};
    const bool death = screen == GameScreen::DeathGrace || screen == GameScreen::DeathMenu;
    const bool interactive = screen == GameScreen::Title || screen == GameScreen::Pause ||
                             screen == GameScreen::DeathMenu;
    const auto& accent = death ? red : cyan;
    rectangles = {{
        {{{0.0f, 0.0f, 1.0f, 1.0f}}, shade},
        {{{0.08f, 0.12f, 0.48f, 0.74f}}, panel},
        {{{0.08f, 0.12f, 0.009f, 0.74f}}, accent},
        {{{0.12f, 0.405f + selected * 0.095f, 0.36f, 0.065f}},
         interactive ? accent : std::array<float, 4>{0.0f, 0.0f, 0.0f, 0.0f}}
    }};

    if (screen == GameScreen::Title) {
        text = {{
            {"TIL I DIE", 0.13f, 0.20f, 3.2f, primary},
            {"NORTHERN FRONTIER  SURVIVAL PROTOTYPE", 0.13f, 0.29f, 1.15f, accent},
            {"START", 0.15f, 0.41f, 2.0f, primary},
            {"SETTINGS", 0.15f, 0.505f, 2.0f, primary},
            {"QUIT", 0.15f, 0.60f, 2.0f, primary},
            {"UP DOWN MOVE  ENTER SELECT  F10 SETTINGS", 0.13f, 0.75f, 1.0f, secondary}
        }};
    } else if (screen == GameScreen::DeathGrace) {
        text = {{
            {"EXPOSURE CRITICAL", 0.13f, 0.39f, 2.2f, red},
            {"SIGNAL LOST", 0.13f, 0.47f, 1.5f, primary},
            {"", 0.0f, 0.0f, 1.0f, primary},
            {"", 0.0f, 0.0f, 1.0f, primary},
            {"", 0.0f, 0.0f, 1.0f, primary},
            {"", 0.0f, 0.0f, 1.0f, primary}
        }};
    } else if (screen == GameScreen::Pause) {
        text = {{
            {"PAUSED", 0.13f, 0.20f, 3.0f, primary},
            {"RUN PAUSED", 0.13f, 0.29f, 1.2f, accent},
            {"RESUME", 0.15f, 0.41f, 2.0f, primary},
            {"SETTINGS", 0.15f, 0.505f, 2.0f, primary},
            {"MAIN MENU", 0.15f, 0.60f, 2.0f, primary},
            {"QUIT", 0.15f, 0.695f, 2.0f, primary},
            {"UP DOWN MOVE  ENTER SELECT  ESC RESUME", 0.13f, 0.79f, 1.0f, secondary}
        }};
    } else {
        text = {{
            {"SIGNAL LOST", 0.13f, 0.20f, 2.8f, red},
            {"DOSE LIMIT REACHED", 0.13f, 0.29f, 1.2f, secondary},
            {"RETRY", 0.15f, 0.41f, 2.0f, primary},
            {"MAIN MENU", 0.15f, 0.505f, 2.0f, primary},
            {"QUIT", 0.15f, 0.60f, 2.0f, primary},
            {"UP DOWN MOVE  ENTER SELECT  ESC MAIN MENU", 0.13f, 0.75f, 1.0f, secondary}
        }};
    }

    return {
        rectangles,
        std::span<const RenderUiText>(
            text.data(), screen == GameScreen::DeathGrace ? 2 :
                         screen == GameScreen::Pause ? text.size() : text.size() - 1)
    };
}
}

int main(int, char**) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("%s", SDL_GetError());
        return 1;
    }

    GameSettings settings;
    const char* executablePath = SDL_GetBasePath();
    if (!executablePath) {
        SDL_Log("Could not locate game files: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    const std::string basePath(executablePath);
    const std::string settingsPath = basePath + "settings.json";
    const std::string mapPath = basePath + "assets/maps/starting_area.json";
    std::string settingsError;
    if (!loadSettings(settingsPath, settings, settingsError))
        SDL_Log("Using default settings: %s", settingsError.c_str());

    Resolution currentDisplay{1920, 1080};
    const SDL_DisplayMode* displayMode = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
    if (displayMode) {
        currentDisplay = {displayMode->w, displayMode->h};
    } else {
        SDL_Log("Could not query current display mode: %s", SDL_GetError());
    }
    const auto presets = resolutionPresets(currentDisplay);

    SDL_Window* window = SDL_CreateWindow("til I die!", settings.width, settings.height,
                                          SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);
    if (!window) {
        SDL_Log("%s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    if (settings.fullscreen && !applyFullscreen(window, settings, true, currentDisplay)) {
        SDL_SetWindowFullscreen(window, false);
        SDL_SetWindowSize(window, settings.width, settings.height);
        settings.fullscreen = false;
        SDL_Log("Starting windowed because fullscreen setup failed");
    }

    World world;
    std::ifstream mapFile(mapPath);
    std::string mapError;
    if (!mapFile.is_open() || !world.load(mapFile, mapError)) {
        SDL_Log("Could not load map '%s': %s", mapPath.c_str(),
                mapError.empty() ? "file could not be opened" : mapError.c_str());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    engine::assets::ModelData crateData;
    std::string assetError;
    if (!engine::assets::loadModel(basePath + "assets/models/crate.gltf", crateData, assetError)) {
        SDL_Log("Could not load crate model: %s", assetError.c_str());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    const std::array<float, 3> cratePosition{5.2f, 0.65f, 4.0f};
    const std::array<float, 3> crateSize{1.3f, 1.3f, 1.3f};
    if (!world.addObstacle(cratePosition[0], cratePosition[2], crateSize[0], crateSize[2])) {
        SDL_Log("Could not add crate collider");
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    const unsigned workerCount = std::max(2u, std::thread::hardware_concurrency()) - 1;
    JobSystem jobs(workerCount);
    jobs.submit([workerCount] {
        SDL_Log("Job system running with %u workers", workerCount);
    });
    jobs.wait();

    if (!SDL_SetWindowRelativeMouseMode(window, false))
        SDL_Log("Could not release relative mouse mode: %s", SDL_GetError());

    Renderer renderer;
    bool running = renderer.init(window);
    int exitCode = running ? 0 : 1;
    RenderModelId crateModel = 0;
    if (running && !renderer.createModel(crateData, crateModel)) {
        running = false;
        exitCode = 1;
    }
    const std::array<RenderModelInstance, 1> modelInstances{{
        {crateModel, cratePosition, crateSize, {1.0f, 1.0f, 1.0f, 1.0f}}
    }};
    Player player;
    RadiationDose radiationDose;
    TorchBattery torchBattery;
    ColdExposure coldExposure;
    player.x = world.spawnX();
    player.z = world.spawnZ();
    std::vector<RenderObject> objects;
    objects.reserve(256);
    auto previousTime = std::chrono::steady_clock::now();
    const auto gameStart = previousTime;
    float accumulator = 0.0f;
    GameScreen gameScreen = GameScreen::Title;
    auto deathGraceEnds = std::chrono::steady_clock::time_point{};
    int selectedFrontendItem = 0;
    bool menuOpen = false;
    int selectedMenuItem = 0;
    int selectedResolutionPreset = selectedResolution(settings, presets);
    if (selectedResolutionPreset < 0)
        selectedResolutionPreset = 0;
    float frameMs = 0.0f;
    float smoothedFrameMs = 0.0f;
    float previousDose = 0.0f;
    bool debugHudVisible = false;
    const auto beginRun = [&] {
        player = Player{};
        player.x = world.spawnX();
        player.z = world.spawnZ();
        radiationDose = RadiationDose{};
        torchBattery = TorchBattery{};
        coldExposure.reset();
        world.resetInteractables();
        gameScreen = GameScreen::Playing;
        accumulator = 0.0f;
        previousDose = 0.0f;
        previousTime = std::chrono::steady_clock::now();
        if (!SDL_SetWindowRelativeMouseMode(window, true))
            SDL_Log("Could not enable relative mouse mode: %s", SDL_GetError());
    };

    while (running) {
        const auto frameStart = std::chrono::steady_clock::now();
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
                continue;
            }
            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                event.button.button == SDL_BUTTON_LEFT && !menuOpen &&
                gameScreen == GameScreen::Playing) {
                const auto interaction = world.findInteraction(player.x, player.z, player.yaw);
                if (!interaction) {
                    SDL_Log("Nothing in reach");
                } else if (interaction->type == InteractableType::Battery) {
                    if (torchBattery.spareCount() >= TorchBattery::MAX_SPARES) {
                        SDL_Log("Torch battery reserve is full");
                    } else if (!world.consumeInteraction(interaction->id)) {
                        SDL_Log("Could not collect the battery pickup");
                        exitCode = 1;
                        running = false;
                    } else if (!torchBattery.addSpare()) {
                        SDL_Log("Battery pickup exceeded the reserve capacity");
                        exitCode = 1;
                        running = false;
                    } else {
                        SDL_Log("Collected a spare torch battery");
                    }
                } else if (interaction->type == InteractableType::FilterStation) {
                    if (radiationDose.refillFilter())
                        SDL_Log("Mask filter refilled");
                    else
                        SDL_Log("Mask filter is already full");
                } else if (interaction->type == InteractableType::Suit) {
                    if (!radiationDose.acquireSuit()) {
                        world.consumeInteraction(interaction->id);
                        SDL_Log("Protective suit already collected");
                    } else if (!world.consumeInteraction(interaction->id)) {
                        SDL_Log("Could not collect the suit pickup");
                        exitCode = 1;
                        running = false;
                    } else {
                        SDL_Log("Protective suit collected; X cycles owned gear");
                    }
                }
                continue;
            }
            if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat)
                continue;

            const SDL_Scancode key = event.key.scancode;
            if (key == SDL_SCANCODE_F10) {
                menuOpen = !menuOpen;
                if (!SDL_SetWindowRelativeMouseMode(
                        window, !menuOpen && gameScreen == GameScreen::Playing))
                    SDL_Log("Could not change mouse capture: %s", SDL_GetError());
                if (!menuOpen)
                    reportSettingsSave(settingsPath, settings);
            } else if (menuOpen) {
                if (key == SDL_SCANCODE_ESCAPE) {
                    menuOpen = false;
                    if (!SDL_SetWindowRelativeMouseMode(
                            window, gameScreen == GameScreen::Playing))
                        SDL_Log("Could not change mouse capture: %s", SDL_GetError());
                    reportSettingsSave(settingsPath, settings);
                } else if (key == SDL_SCANCODE_UP) {
                    selectedMenuItem = (selectedMenuItem + MENU_ITEM_COUNT - 1) % MENU_ITEM_COUNT;
                } else if (key == SDL_SCANCODE_DOWN) {
                    selectedMenuItem = (selectedMenuItem + 1) % MENU_ITEM_COUNT;
                } else if (key == SDL_SCANCODE_LEFT) {
                    changeMenuValue(selectedMenuItem, -1, settings, window, presets,
                                    selectedResolutionPreset);
                } else if (key == SDL_SCANCODE_RIGHT || key == SDL_SCANCODE_RETURN ||
                           key == SDL_SCANCODE_KP_ENTER) {
                    changeMenuValue(selectedMenuItem, 1, settings, window, presets,
                                    selectedResolutionPreset);
                }
            } else if (gameScreen == GameScreen::Title ||
                       gameScreen == GameScreen::Pause ||
                       gameScreen == GameScreen::DeathMenu) {
                const int frontendItemCount = gameScreen == GameScreen::Pause ? 4 : 3;
                if (key == SDL_SCANCODE_UP) {
                    selectedFrontendItem =
                        (selectedFrontendItem + frontendItemCount - 1) % frontendItemCount;
                } else if (key == SDL_SCANCODE_DOWN) {
                    selectedFrontendItem = (selectedFrontendItem + 1) % frontendItemCount;
                } else if (key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER) {
                    if (gameScreen == GameScreen::Title) {
                        if (selectedFrontendItem == 0) {
                            beginRun();
                        } else if (selectedFrontendItem == 1) {
                            menuOpen = true;
                            selectedMenuItem = 0;
                        } else {
                            running = false;
                        }
                    } else if (gameScreen == GameScreen::Pause && selectedFrontendItem == 0) {
                        gameScreen = GameScreen::Playing;
                        if (!SDL_SetWindowRelativeMouseMode(window, true))
                            SDL_Log("Could not enable relative mouse mode: %s", SDL_GetError());
                    } else if (gameScreen == GameScreen::Pause && selectedFrontendItem == 1) {
                        menuOpen = true;
                        selectedMenuItem = 0;
                    } else if (gameScreen == GameScreen::Pause && selectedFrontendItem == 2) {
                        gameScreen = GameScreen::Title;
                        selectedFrontendItem = 0;
                    } else if (gameScreen == GameScreen::Pause) {
                        running = false;
                    } else if (selectedFrontendItem == 0) {
                        beginRun();
                    } else if (selectedFrontendItem == 1) {
                        gameScreen = GameScreen::Title;
                        selectedFrontendItem = 0;
                    } else {
                        running = false;
                    }
                } else if (key == SDL_SCANCODE_ESCAPE) {
                    if (gameScreen == GameScreen::Pause) {
                        gameScreen = GameScreen::Playing;
                        if (!SDL_SetWindowRelativeMouseMode(window, true))
                            SDL_Log("Could not enable relative mouse mode: %s", SDL_GetError());
                    } else if (gameScreen == GameScreen::DeathMenu) {
                        gameScreen = GameScreen::Title;
                        selectedFrontendItem = 0;
                    } else {
                        running = false;
                    }
                }
            } else if (gameScreen == GameScreen::Playing && key == SDL_SCANCODE_F) {
                if (!player.torchOn && torchBattery.charge() <= 0.0f) {
                    SDL_Log("Torch battery is empty; press R to replace it");
                } else {
                    player.torchOn = !player.torchOn;
                    SDL_Log("Torch %s", player.torchOn ? "on" : "off");
                }
            } else if (gameScreen == GameScreen::Playing && key == SDL_SCANCODE_R) {
                if (!torchBattery.replace()) {
                    SDL_Log("Torch battery not replaced; the current battery is full or no spare remains");
                } else {
                    SDL_Log("Torch battery replaced; %u spare batteries remain",
                            torchBattery.spareCount());
                }
            } else if (gameScreen == GameScreen::Playing && key == SDL_SCANCODE_X) {
                radiationDose.cycleGear();
                const std::string_view gearName = radiationDose.gearName(radiationDose.gear());
                SDL_Log("Radiation gear: %.*s (mask filter %.0f)",
                        static_cast<int>(gearName.size()), gearName.data(),
                        radiationDose.filter());
            } else if (gameScreen == GameScreen::Playing && key == SDL_SCANCODE_F9) {
                debugHudVisible = !debugHudVisible;
            } else if (gameScreen == GameScreen::Playing && key == SDL_SCANCODE_ESCAPE) {
                gameScreen = GameScreen::Pause;
                selectedFrontendItem = 0;
                if (!SDL_SetWindowRelativeMouseMode(window, false))
                    SDL_Log("Could not release relative mouse mode: %s", SDL_GetError());
            }
        }
        if (!running)
            break;

        const auto now = std::chrono::steady_clock::now();
        if (gameScreen == GameScreen::DeathGrace && now >= deathGraceEnds) {
            gameScreen = GameScreen::DeathMenu;
            selectedFrontendItem = 0;
        }
        if (menuOpen || gameScreen != GameScreen::Playing) {
            accumulator = 0.0f;
            previousTime = now;
        } else {
            float mouseX = 0.0f;
            float mouseY = 0.0f;
            SDL_GetRelativeMouseState(&mouseX, &mouseY);
            player.look(mouseX, mouseY, settings.mouseSensitivity);

            const float elapsed = std::chrono::duration<float>(now - previousTime).count();
            previousTime = now;
            accumulator = std::min(accumulator + elapsed, 0.25f);
            const bool* keyboard = SDL_GetKeyboardState(nullptr);
            while (accumulator >= FIXED_STEP) {
                player.update(world, keyboard, FIXED_STEP, coldExposure.movementMultiplier());
                previousDose = radiationDose.dose();
                const float previousFilter = radiationDose.filter();
                if (!radiationDose.update(world.radiationAt(player.x, player.z), FIXED_STEP)) {
                    SDL_Log("Radiation dose update rejected invalid input");
                    exitCode = 1;
                    running = false;
                    break;
                }
                if (previousDose < 30.0f && radiationDose.dose() >= 30.0f)
                    SDL_Log("Radiation exposure is affecting you");
                if (previousDose < 70.0f && radiationDose.dose() >= 70.0f)
                    SDL_Log("Radiation exposure is critical");
                if (previousFilter > 0.0f && radiationDose.filter() == 0.0f)
                    SDL_Log("Mask filter depleted; radiation protection is lost");
                if (!coldExposure.update(world.isExteriorAt(player.x, player.z),
                                         world.nearFireplaceAt(player.x, player.z),
                                         FIXED_STEP)) {
                    SDL_Log("Cold exposure update rejected invalid delta time");
                    exitCode = 1;
                    running = false;
                    break;
                }
                const bool torchWasOn = player.torchOn;
                if (!torchBattery.update(player.torchOn, FIXED_STEP)) {
                    SDL_Log("Torch battery update rejected invalid delta time");
                    exitCode = 1;
                    running = false;
                    break;
                }
                if (torchWasOn && !player.torchOn)
                    SDL_Log("Torch battery depleted");
                if (previousDose < RadiationDose::MAX_DOSE && radiationDose.dead()) {
                    SDL_Log("Radiation dose reached 100");
                    gameScreen = GameScreen::DeathGrace;
                    deathGraceEnds = std::chrono::steady_clock::now() +
                                     std::chrono::milliseconds(1500);
                    if (!SDL_SetWindowRelativeMouseMode(window, false))
                        SDL_Log("Could not release relative mouse mode: %s", SDL_GetError());
                    break;
                }
                accumulator -= FIXED_STEP;
            }
        }
        if (!running)
            break;

        int width = 0;
        int height = 0;
        SDL_GetWindowSizeInPixels(window, &width, &height);
        const float aspect = width > 0 && height > 0
            ? static_cast<float>(width) / static_cast<float>(height)
            : 16.0f / 9.0f;
        const float roomRadiation = world.radiationAt(player.x, player.z);
        const float roomDarkness = std::clamp(roomRadiation * 0.75f, 0.0f, 1.0f);
        const float gameTime = std::chrono::duration<float>(frameStart - gameStart).count();
        const RenderCamera camera = player.camera(
            aspect, static_cast<float>(width), static_cast<float>(height),
            radiationDose.dose() / RadiationDose::MAX_DOSE, roomDarkness, gameTime,
            coldExposure.effect());
        objects.clear();
        world.appendRenderObjects(objects);
        objects.push_back(player.renderObject());

        std::array<RenderUiRect, 3> rectangles{};
        std::array<RenderUiText, 13> text{};
        std::array<char, 32> resolutionText{};
        std::array<char, 32> fpsText{};
        std::array<char, 32> sensitivityText{};
        std::array<char, 64> radiationText{};
        std::array<char, 64> frameText{};
        std::array<char, 48> validationText{};
        const RenderUi ui = makeMenuUi(settings, selectedMenuItem, frameMs,
                                       selectedResolutionPreset, renderer.validationErrorCount(),
                                       radiationDose, torchBattery, rectangles, text,
                                       resolutionText, fpsText,
                                       sensitivityText, radiationText, frameText, validationText);
        std::array<RenderUiRect, 8> hudRectangles{};
        std::array<RenderUiText, 11> hudText{};
        std::array<char, 32> hudDoseText{};
        std::array<char, 48> hudGearText{};
        std::array<char, 48> hudBatteryText{};
        std::array<char, 48> hudFpsText{};
        std::array<char, 48> hudPositionText{};
        std::array<char, 64> hudRadiationText{};
        std::array<char, 48> hudDebugGearText{};
        std::array<char, 32> hudValidationText{};
        const RenderUi hudUi = makeHudUi(
            player, roomRadiation, radiationDose, torchBattery, smoothedFrameMs,
            renderer.validationErrorCount(), player.torchOn, debugHudVisible,
            hudRectangles, hudText, hudDoseText, hudGearText, hudBatteryText, hudFpsText,
            hudPositionText, hudRadiationText,
            hudDebugGearText, hudValidationText);
        std::array<RenderUiRect, 4> frontendRectangles{};
        std::array<RenderUiText, 7> frontendText{};
        const RenderUi frontendUi = makeFrontendUi(
            gameScreen, selectedFrontendItem, frontendRectangles, frontendText);
        const RenderUi* activeUi = menuOpen ? &ui :
            (gameScreen == GameScreen::Playing ? &hudUi : &frontendUi);
        if (!renderer.draw(camera, objects, modelInstances, activeUi)) {
            exitCode = 1;
            running = false;
        }

        if (settings.fpsCap) {
            const std::chrono::duration<double> target(1.0 / *settings.fpsCap);
            const auto renderEnd = std::chrono::steady_clock::now();
            const std::chrono::duration<double> elapsed = renderEnd - frameStart;
            if (elapsed < target) {
                const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(target - elapsed);
                if (remaining.count() > 0)
                    SDL_Delay(static_cast<Uint32>(remaining.count()));
            }
        }
        frameMs = std::chrono::duration<float, std::milli>(
            std::chrono::steady_clock::now() - frameStart).count();
        smoothedFrameMs = smoothedFrameMs == 0.0f
            ? frameMs
            : smoothedFrameMs * 0.9f + frameMs * 0.1f;
    }

    reportSettingsSave(settingsPath, settings);
    renderer.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return exitCode;
}
