#pragma once

#include "engine/assets/model.h"

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

struct SDL_Window;

struct RenderCamera {
    std::array<float, 16> viewProjection{};
    std::array<float, 16> lightViewProjection{};
    std::array<float, 4> lightPosition{};
    std::array<float, 4> lightDirection{};
    std::array<float, 4> cameraPosition{};
    std::array<float, 4> screenEffects{};
    std::array<float, 4> viewport{};
};

struct RenderObject {
    std::array<float, 3> position{};
    std::array<float, 3> size{};
    std::array<float, 4> color{};
};

using RenderModelId = uint32_t;

struct RenderModelInstance {
    RenderModelId model = 0;
    std::array<float, 3> position{};
    std::array<float, 3> size{};
    std::array<float, 4> color{1.0f, 1.0f, 1.0f, 1.0f};
};

struct RenderUiRect {
    std::array<float, 4> bounds{};
    std::array<float, 4> color{};
};

struct RenderUiText {
    std::string_view text;
    float x = 0.0f;
    float y = 0.0f;
    float scale = 1.0f;
    std::array<float, 4> color{};
};

struct RenderUi {
    std::span<const RenderUiRect> rectangles;
    std::span<const RenderUiText> text;
};

class Renderer {
public:
    Renderer();
    ~Renderer();
    bool init(SDL_Window* window);
    bool createModel(const engine::assets::ModelData& model, RenderModelId& id);
    bool draw(const RenderCamera& camera, std::span<const RenderObject> objects,
              std::span<const RenderModelInstance> models, const RenderUi* ui = nullptr);
    uint32_t validationErrorCount() const;
    void shutdown();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
