#define CGLTF_IMPLEMENTATION
#include <cgltf.h>
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include "engine/assets/model.h"

#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <string_view>

namespace engine::assets {
namespace {

struct CgltfDeleter {
    void operator()(cgltf_data* data) const {
        cgltf_free(data);
    }
};

bool readPpmToken(std::istream& input, std::string& token) {
    for (;;) {
        input >> std::ws;
        if (input.peek() != '#')
            break;
        input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }
    return static_cast<bool>(input >> token);
}

bool parsePositiveInt(const std::string& token, int& value) {
    const auto result = std::from_chars(token.data(), token.data() + token.size(), value);
    return result.ec == std::errc{} && result.ptr == token.data() + token.size() && value > 0;
}

bool loadAsciiPpm(const std::string& path, ModelData& model, std::string& error) {
    std::ifstream input(path);
    std::string token;
    int width = 0;
    int height = 0;
    int maximum = 0;
    if (!readPpmToken(input, token) || token != "P3" ||
        !readPpmToken(input, token) || !parsePositiveInt(token, width) ||
        !readPpmToken(input, token) || !parsePositiveInt(token, height) ||
        !readPpmToken(input, token) || !parsePositiveInt(token, maximum) ||
        width > 8192 || height > 8192 || maximum > 65535 ||
        static_cast<uint64_t>(width) * static_cast<uint64_t>(height) > 16 * 1024 * 1024) {
        error = "image is neither a supported image nor a valid ASCII PPM";
        return false;
    }

    std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 4);
    for (size_t i = 0; i < pixels.size(); i += 4) {
        for (size_t channel = 0; channel < 3; ++channel) {
            if (!readPpmToken(input, token)) {
                error = "ASCII PPM pixel data is incomplete";
                return false;
            }
            int component = 0;
            if (!parsePositiveInt(token, component) || component > maximum) {
                if (token == "0")
                    component = 0;
                else {
                    error = "ASCII PPM contains an invalid color component";
                    return false;
                }
            }
            pixels[i + channel] = static_cast<uint8_t>(
                (static_cast<uint64_t>(component) * 255 + maximum / 2) / maximum);
        }
        pixels[i + 3] = 255;
    }

    model.textureWidth = static_cast<uint32_t>(width);
    model.textureHeight = static_cast<uint32_t>(height);
    model.textureRgba = std::move(pixels);
    return true;
}

bool loadImage(const cgltf_image& image, const std::filesystem::path& modelPath,
               ModelData& model, std::string& error) {
    int width = 0;
    int height = 0;
    int channels = 0;
    stbi_uc* decoded = nullptr;

    if (image.buffer_view && image.buffer_view->buffer &&
        image.buffer_view->buffer->data &&
        image.buffer_view->size <= static_cast<size_t>(std::numeric_limits<int>::max())) {
        const auto* bytes = static_cast<const stbi_uc*>(image.buffer_view->buffer->data) +
                            image.buffer_view->offset;
        decoded = stbi_load_from_memory(bytes, static_cast<int>(image.buffer_view->size),
                                        &width, &height, &channels, STBI_rgb_alpha);
    } else if (image.uri && image.uri[0] != '\0' &&
               std::string_view(image.uri).find("data:") != 0) {
        const std::filesystem::path imagePath = modelPath.parent_path() / image.uri;
        decoded = stbi_load(imagePath.string().c_str(), &width, &height, &channels, STBI_rgb_alpha);
        if (!decoded) {
            if (loadAsciiPpm(imagePath.string(), model, error))
                return true;
            return false;
        }
    } else {
        error = "model texture must be an external image or an embedded buffer image";
        return false;
    }

    if (!decoded) {
        error = "could not decode embedded model texture";
        return false;
    }
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192 ||
        static_cast<uint64_t>(width) * static_cast<uint64_t>(height) > 16 * 1024 * 1024) {
        stbi_image_free(decoded);
        error = "model texture dimensions are outside supported limits";
        return false;
    }

    const size_t byteCount = static_cast<size_t>(width) * height * 4;
    model.textureRgba.assign(decoded, decoded + byteCount);
    stbi_image_free(decoded);
    model.textureWidth = static_cast<uint32_t>(width);
    model.textureHeight = static_cast<uint32_t>(height);
    return true;
}

}

bool loadModel(const std::string& path, ModelData& model, std::string& error) {
    cgltf_options options{};
    cgltf_data* parsed = nullptr;
    if (cgltf_parse_file(&options, path.c_str(), &parsed) != cgltf_result_success) {
        error = "could not parse glTF model";
        return false;
    }
    std::unique_ptr<cgltf_data, CgltfDeleter> data(parsed);
    if (cgltf_load_buffers(&options, data.get(), path.c_str()) != cgltf_result_success ||
        cgltf_validate(data.get()) != cgltf_result_success) {
        error = "could not load or validate glTF buffers";
        return false;
    }
    if (data->meshes_count == 0 || data->meshes[0].primitives_count == 0) {
        error = "glTF model has no mesh primitive";
        return false;
    }

    const cgltf_primitive& primitive = data->meshes[0].primitives[0];
    if (primitive.type != cgltf_primitive_type_triangles) {
        error = "only triangle glTF primitives are supported";
        return false;
    }

    const cgltf_accessor* positions = nullptr;
    const cgltf_accessor* normals = nullptr;
    const cgltf_accessor* texcoords = nullptr;
    for (cgltf_size i = 0; i < primitive.attributes_count; ++i) {
        const cgltf_attribute& attribute = primitive.attributes[i];
        if (attribute.index != 0)
            continue;
        if (attribute.type == cgltf_attribute_type_position)
            positions = attribute.data;
        else if (attribute.type == cgltf_attribute_type_normal)
            normals = attribute.data;
        else if (attribute.type == cgltf_attribute_type_texcoord)
            texcoords = attribute.data;
    }
    if (!positions || !normals || !texcoords ||
        positions->count == 0 || positions->count != normals->count ||
        positions->count != texcoords->count ||
        positions->count > std::numeric_limits<uint32_t>::max()) {
        error = "glTF primitive must have matching position, normal, and UV attributes";
        return false;
    }

    ModelData loaded;
    loaded.vertices.resize(positions->count);
    for (cgltf_size i = 0; i < positions->count; ++i) {
        ModelVertex& vertex = loaded.vertices[i];
        if (!cgltf_accessor_read_float(positions, i, vertex.position.data(), 3) ||
            !cgltf_accessor_read_float(normals, i, vertex.normal.data(), 3) ||
            !cgltf_accessor_read_float(texcoords, i, vertex.texcoord.data(), 2)) {
            error = "could not read glTF vertex attributes";
            return false;
        }
        for (float value : vertex.position)
            if (!std::isfinite(value)) {
                error = "glTF position contains a non-finite value";
                return false;
            }
        for (float value : vertex.normal)
            if (!std::isfinite(value)) {
                error = "glTF normal contains a non-finite value";
                return false;
            }
        for (float value : vertex.texcoord)
            if (!std::isfinite(value)) {
                error = "glTF UV contains a non-finite value";
                return false;
            }
    }

    if (primitive.indices) {
        loaded.indices.reserve(primitive.indices->count);
        for (cgltf_size i = 0; i < primitive.indices->count; ++i) {
            const cgltf_size index = cgltf_accessor_read_index(primitive.indices, i);
            if (index >= loaded.vertices.size()) {
                error = "glTF index references a missing vertex";
                return false;
            }
            loaded.indices.push_back(static_cast<uint32_t>(index));
        }
    } else {
        loaded.indices.resize(loaded.vertices.size());
        for (size_t i = 0; i < loaded.indices.size(); ++i)
            loaded.indices[i] = static_cast<uint32_t>(i);
    }
    if (loaded.indices.empty() || loaded.indices.size() % 3 != 0) {
        error = "glTF triangle index count must be a non-empty multiple of three";
        return false;
    }

    if (!primitive.material ||
        !primitive.material->has_pbr_metallic_roughness ||
        !primitive.material->pbr_metallic_roughness.base_color_texture.texture ||
        !primitive.material->pbr_metallic_roughness.base_color_texture.texture->image) {
        error = "glTF primitive must reference a base-color texture";
        return false;
    }
    const cgltf_image* image =
        primitive.material->pbr_metallic_roughness.base_color_texture.texture->image;
    if (!loadImage(*image, std::filesystem::path(path), loaded, error))
        return false;

    model = std::move(loaded);
    error.clear();
    return true;
}

}
