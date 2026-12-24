#include "engine/assets/model.h"

#include <iostream>
#include <string>

int main() {
    engine::assets::ModelData model;
    std::string error;
    if (!engine::assets::loadModel("assets/models/crate.gltf", model, error)) {
        std::cerr << "Could not load crate asset: " << error << '\n';
        return 1;
    }
    if (model.vertices.size() != 24 || model.indices.size() != 36 ||
        model.textureWidth != 16 || model.textureHeight != 16 ||
        model.textureRgba.size() != 16 * 16 * 4) {
        std::cerr << "Loaded crate asset has unexpected mesh or texture data\n";
        return 1;
    }

    const size_t vertexCount = model.vertices.size();
    const size_t indexCount = model.indices.size();
    const uint32_t textureWidth = model.textureWidth;
    if (engine::assets::loadModel("assets/models/missing.gltf", model, error) ||
        model.vertices.size() != vertexCount || model.indices.size() != indexCount ||
        model.textureWidth != textureWidth || error.empty()) {
        std::cerr << "Failed asset load modified the existing model or returned no error\n";
        return 1;
    }
    return 0;
}
