#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::assets {

struct ModelVertex {
    std::array<float, 3> position{};
    std::array<float, 3> normal{};
    std::array<float, 2> texcoord{};
};

struct ModelData {
    std::vector<ModelVertex> vertices;
    std::vector<uint32_t> indices;
    uint32_t textureWidth = 0;
    uint32_t textureHeight = 0;
    std::vector<uint8_t> textureRgba;
};

bool loadModel(const std::string& path, ModelData& model, std::string& error);

}
