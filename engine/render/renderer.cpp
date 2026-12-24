#include "engine/render/renderer.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <VkBootstrap.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

namespace {
constexpr uint32_t FRAMES = 2;
constexpr VkDeviceSize CAMERA_BUFFER_SIZE = sizeof(RenderCamera);
constexpr uint32_t SHADOW_MAP_SIZE = 2048;
constexpr uint32_t UI_VERTEX_CAPACITY = 16384;
constexpr uint32_t FONT_COLUMNS = 16;
constexpr uint32_t FONT_ROWS = 6;
constexpr uint32_t FONT_CELL_SIZE = 8;
constexpr uint32_t FONT_WIDTH = FONT_COLUMNS * FONT_CELL_SIZE;
constexpr uint32_t FONT_HEIGHT = FONT_ROWS * FONT_CELL_SIZE;

struct UiVertex {
    float position[2];
    float texcoord[2];
    float color[4];
    float textured;
};

constexpr VkDeviceSize UI_VERTEX_BUFFER_SIZE = sizeof(UiVertex) * UI_VERTEX_CAPACITY;

struct UiViewport {
    float width;
    float height;
};

struct Frame {
    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    VkSemaphore available = VK_NULL_HANDLE;
    VkBuffer cameraBuffer = VK_NULL_HANDLE;
    VkDeviceMemory cameraMemory = VK_NULL_HANDLE;
    void* cameraMapped = nullptr;
    VkDescriptorSet cameraSet = VK_NULL_HANDLE;
    VkBuffer uiVertexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory uiVertexMemory = VK_NULL_HANDLE;
    void* uiVertexMapped = nullptr;
};

struct GpuModel {
    VkBuffer vertexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory vertexMemory = VK_NULL_HANDLE;
    VkBuffer indexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory indexMemory = VK_NULL_HANDLE;
    VkImage textureImage = VK_NULL_HANDLE;
    VkDeviceMemory textureMemory = VK_NULL_HANDLE;
    VkImageView textureView = VK_NULL_HANDLE;
    VkSampler textureSampler = VK_NULL_HANDLE;
    VkDescriptorSet textureSet = VK_NULL_HANDLE;
    uint32_t indexCount = 0;
};

struct ShadowTarget {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkSampler sampler = VK_NULL_HANDLE;
    VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
};

struct DepthTarget {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
};

struct SwapchainImage {
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkSemaphore finished = VK_NULL_HANDLE;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    DepthTarget depth;
};

struct ObjectPushConstants {
    std::array<float, 16> model;
    std::array<float, 4> color;
};

std::array<uint8_t, 7> glyphRows(char character) {
    switch (character) {
    case 'A': return {14, 17, 17, 31, 17, 17, 17};
    case 'B': return {30, 17, 17, 30, 17, 17, 30};
    case 'C': return {14, 17, 16, 16, 16, 17, 14};
    case 'D': return {30, 17, 17, 17, 17, 17, 30};
    case 'E': return {31, 16, 16, 30, 16, 16, 31};
    case 'F': return {31, 16, 16, 30, 16, 16, 16};
    case 'G': return {14, 17, 16, 23, 17, 17, 15};
    case 'H': return {17, 17, 17, 31, 17, 17, 17};
    case 'I': return {14, 4, 4, 4, 4, 4, 14};
    case 'J': return {7, 2, 2, 2, 18, 18, 12};
    case 'K': return {17, 18, 20, 24, 20, 18, 17};
    case 'L': return {16, 16, 16, 16, 16, 16, 31};
    case 'M': return {17, 27, 21, 21, 17, 17, 17};
    case 'N': return {17, 25, 21, 19, 17, 17, 17};
    case 'O': return {14, 17, 17, 17, 17, 17, 14};
    case 'P': return {30, 17, 17, 30, 16, 16, 16};
    case 'Q': return {14, 17, 17, 17, 21, 18, 13};
    case 'R': return {30, 17, 17, 30, 20, 18, 17};
    case 'S': return {15, 16, 16, 14, 1, 1, 30};
    case 'T': return {31, 4, 4, 4, 4, 4, 4};
    case 'U': return {17, 17, 17, 17, 17, 17, 14};
    case 'V': return {17, 17, 17, 17, 17, 10, 4};
    case 'W': return {17, 17, 17, 21, 21, 21, 10};
    case 'X': return {17, 17, 10, 4, 10, 17, 17};
    case 'Y': return {17, 17, 10, 4, 4, 4, 4};
    case 'Z': return {31, 1, 2, 4, 8, 16, 31};
    case '0': return {14, 17, 19, 21, 25, 17, 14};
    case '1': return {4, 12, 4, 4, 4, 4, 14};
    case '2': return {14, 17, 1, 2, 4, 8, 31};
    case '3': return {30, 1, 1, 14, 1, 1, 30};
    case '4': return {2, 6, 10, 18, 31, 2, 2};
    case '5': return {31, 16, 16, 30, 1, 1, 30};
    case '6': return {14, 16, 16, 30, 17, 17, 14};
    case '7': return {31, 1, 2, 4, 8, 8, 8};
    case '8': return {14, 17, 17, 14, 17, 17, 14};
    case '9': return {14, 17, 17, 15, 1, 1, 14};
    case ':': return {0, 4, 4, 0, 4, 4, 0};
    case '.': return {0, 0, 0, 0, 0, 12, 12};
    case '-': return {0, 0, 0, 31, 0, 0, 0};
    case '>': return {16, 8, 4, 2, 4, 8, 16};
    default: return {};
    }
}

bool appendQuad(UiVertex* vertices, uint32_t& count, float left, float top,
                float right, float bottom, const std::array<float, 4>& color,
                float u0, float v0, float u1, float v1, float textured) {
    if (count > UI_VERTEX_CAPACITY - 6)
        return false;
    const UiVertex quad[] = {
        {{left, top}, {u0, v0}, {color[0], color[1], color[2], color[3]}, textured},
        {{right, top}, {u1, v0}, {color[0], color[1], color[2], color[3]}, textured},
        {{right, bottom}, {u1, v1}, {color[0], color[1], color[2], color[3]}, textured},
        {{left, top}, {u0, v0}, {color[0], color[1], color[2], color[3]}, textured},
        {{right, bottom}, {u1, v1}, {color[0], color[1], color[2], color[3]}, textured},
        {{left, bottom}, {u0, v1}, {color[0], color[1], color[2], color[3]}, textured}
    };
    std::copy(std::begin(quad), std::end(quad), vertices + count);
    count += 6;
    return true;
}

bool buildUiVertices(const RenderUi& ui, UiVertex* vertices, uint32_t& count,
                     uint32_t width, uint32_t height) {
    count = 0;
    for (const RenderUiRect& rect : ui.rectangles) {
        const float left = rect.bounds[0] * static_cast<float>(width);
        const float top = rect.bounds[1] * static_cast<float>(height);
        const float right = (rect.bounds[0] + rect.bounds[2]) * static_cast<float>(width);
        const float bottom = (rect.bounds[1] + rect.bounds[3]) * static_cast<float>(height);
        if (!appendQuad(vertices, count, left, top, right, bottom, rect.color,
                        0.0f, 0.0f, 0.0f, 0.0f, 0.0f))
            return false;
    }

    const float glyphSize = static_cast<float>(height) / 720.0f;
    for (const RenderUiText& text : ui.text) {
        float x = text.x * static_cast<float>(width);
        float y = text.y * static_cast<float>(height);
        const float size = FONT_CELL_SIZE * text.scale * glyphSize;
        for (char rawCharacter : text.text) {
            const char character = static_cast<char>(std::toupper(static_cast<unsigned char>(rawCharacter)));
            if (character == '\n') {
                y += size;
                x = text.x * static_cast<float>(width);
                continue;
            }
            if (character != ' ') {
                const uint32_t glyphIndex = static_cast<unsigned char>(character) - 32;
                const uint32_t column = glyphIndex % FONT_COLUMNS;
                const uint32_t row = glyphIndex / FONT_COLUMNS;
                const float u0 = static_cast<float>(column * FONT_CELL_SIZE) / FONT_WIDTH;
                const float v0 = static_cast<float>(row * FONT_CELL_SIZE) / FONT_HEIGHT;
                const float u1 = static_cast<float>((column + 1) * FONT_CELL_SIZE) / FONT_WIDTH;
                const float v1 = static_cast<float>((row + 1) * FONT_CELL_SIZE) / FONT_HEIGHT;
                if (!appendQuad(vertices, count, x, y, x + size, y + size, text.color,
                                u0, v0, u1, v1, 1.0f))
                    return false;
            }
            x += size;
        }
    }
    return true;
}

bool fail(const char* what) {
    std::printf("Renderer failed: %s\n", what);
    std::fflush(stdout);
    return false;
}

VKAPI_ATTR VkBool32 VKAPI_CALL validationErrorCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT,
    VkDebugUtilsMessageTypeFlagsEXT,
    const VkDebugUtilsMessengerCallbackDataEXT* callbackData,
    void* userData) {
    auto* count = static_cast<std::atomic<uint32_t>*>(userData);
    count->fetch_add(1, std::memory_order_relaxed);
    std::fprintf(stderr, "Vulkan validation error: %s\n",
                 callbackData && callbackData->pMessage ? callbackData->pMessage : "unknown error");
    return VK_FALSE;
}

bool readFile(const std::string& path, std::vector<char>& out) {
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file.is_open())
        return false;
    const std::streamsize size = file.tellg();
    if (size <= 0)
        return false;
    out.resize(static_cast<size_t>(size));
    file.seekg(0);
    if (!file.read(out.data(), size))
        return false;
    return true;
}

bool memoryType(VkPhysicalDevice physicalDevice, uint32_t typeBits,
                VkMemoryPropertyFlags required, uint32_t& index) {
    VkPhysicalDeviceMemoryProperties properties{};
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &properties);
    for (uint32_t i = 0; i < properties.memoryTypeCount; ++i) {
        if ((typeBits & (1u << i)) &&
            (properties.memoryTypes[i].propertyFlags & required) == required) {
            index = i;
            return true;
        }
    }
    return false;
}

bool createMappedBuffer(VkDevice device, VkPhysicalDevice physicalDevice, VkDeviceSize size,
                        VkBufferUsageFlags usage, VkBuffer& buffer,
                        VkDeviceMemory& memory, void*& mapped) {
    VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (vkCreateBuffer(device, &bufferInfo, nullptr, &buffer) != VK_SUCCESS)
        return false;

    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(device, buffer, &requirements);
    uint32_t memoryIndex = 0;
    if (!memoryType(physicalDevice, requirements.memoryTypeBits,
                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                    memoryIndex))
        return false;

    VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memoryIndex;
    if (vkAllocateMemory(device, &allocation, nullptr, &memory) != VK_SUCCESS)
        return false;
    if (vkBindBufferMemory(device, buffer, memory, 0) != VK_SUCCESS ||
        vkMapMemory(device, memory, 0, size, 0, &mapped) != VK_SUCCESS)
        return false;
    return true;
}

std::array<float, 16> modelMatrix(const RenderObject& object) {
    return {
        object.size[0], 0.0f, 0.0f, 0.0f,
        0.0f, object.size[1], 0.0f, 0.0f,
        0.0f, 0.0f, object.size[2], 0.0f,
        object.position[0], object.position[1], object.position[2], 1.0f
    };
}
}

struct Renderer::Impl {
    SDL_Window* window = nullptr;
    vkb::Instance instance;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    vkb::PhysicalDevice physicalDevice;
    vkb::Device device;
    VkQueue queue = VK_NULL_HANDLE;
    uint32_t family = 0;
    vkb::Swapchain swapchain;
    VkFormat depthFormat = VK_FORMAT_UNDEFINED;
    VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkPipelineLayout shadowPipelineLayout = VK_NULL_HANDLE;
    VkPipeline shadowCubePipeline = VK_NULL_HANDLE;
    VkPipeline shadowModelPipeline = VK_NULL_HANDLE;
    ShadowTarget shadow;
    VkDescriptorSetLayout uiDescriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool uiDescriptorPool = VK_NULL_HANDLE;
    VkDescriptorSet uiDescriptorSet = VK_NULL_HANDLE;
    VkPipelineLayout uiPipelineLayout = VK_NULL_HANDLE;
    VkPipeline uiPipeline = VK_NULL_HANDLE;
    VkDescriptorSetLayout modelTextureDescriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool modelTextureDescriptorPool = VK_NULL_HANDLE;
    VkPipelineLayout modelPipelineLayout = VK_NULL_HANDLE;
    VkPipeline modelPipeline = VK_NULL_HANDLE;
    std::vector<GpuModel> models;
    VkImage fontImage = VK_NULL_HANDLE;
    VkDeviceMemory fontMemory = VK_NULL_HANDLE;
    VkImageView fontView = VK_NULL_HANDLE;
    VkSampler fontSampler = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
    PFN_vkDestroyDebugUtilsMessengerEXT destroyDebugMessenger = nullptr;
    std::atomic<uint32_t> validationErrors = 0;
    std::array<Frame, FRAMES> frames;
    std::vector<SwapchainImage> swapchainImages;
    uint32_t currentFrame = 0;

    bool createSwapchain();
    bool recreateSwapchain();
    bool createFrameData();
    bool createFontAtlas();
    bool createSwapchainImageData();
    bool createDepthTarget(DepthTarget& target, VkExtent2D extent);
    bool createShadowTarget();
    bool createPipeline();
    bool createUiPipeline();
    bool createModelPipeline();
    bool createShadowPipelines();
    bool createModelResources(const engine::assets::ModelData& source, GpuModel& model);
    bool createModelTexture(const engine::assets::ModelData& source, GpuModel& model);
    void destroyPipeline();
    void destroyModelResources();
    void destroyModelResource(GpuModel& model);
    void destroyShadowTarget();
    void destroyFontAtlas();
    void destroySwapchainObjects();
    void destroyFrameData();
};

bool Renderer::Impl::createSwapchain() {
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(window, &width, &height);
    if (width <= 0 || height <= 0)
        return false;

    auto result = vkb::SwapchainBuilder(device)
        .set_desired_extent(static_cast<uint32_t>(width), static_cast<uint32_t>(height))
        .set_desired_present_mode(VK_PRESENT_MODE_FIFO_KHR)
        .build();
    if (!result)
        return fail("swapchain");
    swapchain = result.value();
    return true;
}

bool Renderer::Impl::createDepthTarget(DepthTarget& target, VkExtent2D extent) {
    VkImageCreateInfo imageInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = depthFormat;
    imageInfo.extent = {extent.width, extent.height, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (vkCreateImage(device.device, &imageInfo, nullptr, &target.image) != VK_SUCCESS)
        return fail("depth image");

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(device.device, target.image, &requirements);
    uint32_t memoryIndex = 0;
    if (!memoryType(physicalDevice.physical_device, requirements.memoryTypeBits,
                    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, memoryIndex))
        return fail("depth image memory type");

    VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memoryIndex;
    if (vkAllocateMemory(device.device, &allocation, nullptr, &target.memory) != VK_SUCCESS)
        return fail("depth image memory");
    if (vkBindImageMemory(device.device, target.image, target.memory, 0) != VK_SUCCESS)
        return fail("depth image binding");

    VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    viewInfo.image = target.image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = depthFormat;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.layerCount = 1;
    if (vkCreateImageView(device.device, &viewInfo, nullptr, &target.view) != VK_SUCCESS)
        return fail("depth image view");
    return true;
}

bool Renderer::Impl::createShadowTarget() {
    VkImageCreateInfo imageInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = depthFormat;
    imageInfo.extent = {SHADOW_MAP_SIZE, SHADOW_MAP_SIZE, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (vkCreateImage(device.device, &imageInfo, nullptr, &shadow.image) != VK_SUCCESS)
        return fail("shadow image");

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(device.device, shadow.image, &requirements);
    uint32_t memoryIndex = 0;
    if (!memoryType(physicalDevice.physical_device, requirements.memoryTypeBits,
                    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, memoryIndex))
        return fail("shadow image memory type");
    VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memoryIndex;
    if (vkAllocateMemory(device.device, &allocation, nullptr, &shadow.memory) != VK_SUCCESS ||
        vkBindImageMemory(device.device, shadow.image, shadow.memory, 0) != VK_SUCCESS)
        return fail("shadow image memory");

    VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    viewInfo.image = shadow.image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = depthFormat;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.layerCount = 1;
    if (vkCreateImageView(device.device, &viewInfo, nullptr, &shadow.view) != VK_SUCCESS)
        return fail("shadow image view");

    VkSamplerCreateInfo samplerInfo{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    samplerInfo.magFilter = VK_FILTER_NEAREST;
    samplerInfo.minFilter = VK_FILTER_NEAREST;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    samplerInfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    samplerInfo.maxLod = 0.0f;
    if (vkCreateSampler(device.device, &samplerInfo, nullptr, &shadow.sampler) != VK_SUCCESS)
        return fail("shadow sampler");

    VkDescriptorSetLayoutBinding shadowBinding{};
    shadowBinding.binding = 0;
    shadowBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    shadowBinding.descriptorCount = 1;
    shadowBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutCreateInfo layoutInfo{
        VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO
    };
    layoutInfo.bindingCount = 1;
    layoutInfo.pBindings = &shadowBinding;
    if (vkCreateDescriptorSetLayout(device.device, &layoutInfo, nullptr,
                                    &shadow.descriptorSetLayout) != VK_SUCCESS)
        return fail("shadow descriptor layout");

    VkDescriptorPoolSize poolSize{};
    poolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSize.descriptorCount = 1;
    VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    poolInfo.maxSets = 1;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &poolSize;
    if (vkCreateDescriptorPool(device.device, &poolInfo, nullptr,
                               &shadow.descriptorPool) != VK_SUCCESS)
        return fail("shadow descriptor pool");

    VkDescriptorSetAllocateInfo setInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    setInfo.descriptorPool = shadow.descriptorPool;
    setInfo.descriptorSetCount = 1;
    setInfo.pSetLayouts = &shadow.descriptorSetLayout;
    if (vkAllocateDescriptorSets(device.device, &setInfo, &shadow.descriptorSet) != VK_SUCCESS)
        return fail("shadow descriptor set");

    VkDescriptorImageInfo imageDescriptor{};
    imageDescriptor.sampler = shadow.sampler;
    imageDescriptor.imageView = shadow.view;
    imageDescriptor.imageLayout = VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = shadow.descriptorSet;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &imageDescriptor;
    vkUpdateDescriptorSets(device.device, 1, &write, 0, nullptr);
    return true;
}

bool Renderer::Impl::createSwapchainImageData() {
    auto imageAndViews = swapchain.get_images_and_image_views();
    if (!imageAndViews)
        return fail("swapchain images");

    const auto& images = imageAndViews.value().first;
    const auto& views = imageAndViews.value().second;
    if (images.size() != views.size())
        return fail("swapchain image mismatch");

    swapchainImages.resize(images.size());
    VkSemaphoreCreateInfo semaphoreInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (size_t i = 0; i < images.size(); ++i) {
        SwapchainImage& entry = swapchainImages[i];
        entry.image = images[i];
        entry.view = views[i];
        if (vkCreateSemaphore(device.device, &semaphoreInfo, nullptr, &entry.finished) != VK_SUCCESS)
            return fail("present semaphore");
        if (!createDepthTarget(entry.depth, swapchain.extent))
            return false;
    }
    return true;
}

bool Renderer::Impl::createFrameData() {
    VkDescriptorSetLayoutBinding cameraBinding{};
    cameraBinding.binding = 0;
    cameraBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    cameraBinding.descriptorCount = 1;
    cameraBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    layoutInfo.bindingCount = 1;
    layoutInfo.pBindings = &cameraBinding;
    if (vkCreateDescriptorSetLayout(device.device, &layoutInfo, nullptr, &descriptorSetLayout) != VK_SUCCESS)
        return fail("camera descriptor layout");

    VkDescriptorPoolSize poolSize{};
    poolSize.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSize.descriptorCount = FRAMES;
    VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    poolInfo.maxSets = FRAMES;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &poolSize;
    if (vkCreateDescriptorPool(device.device, &poolInfo, nullptr, &descriptorPool) != VK_SUCCESS)
        return fail("camera descriptor pool");

    std::array<VkDescriptorSetLayout, FRAMES> layouts{};
    layouts.fill(descriptorSetLayout);
    std::array<VkDescriptorSet, FRAMES> descriptorSets{};
    VkDescriptorSetAllocateInfo setInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    setInfo.descriptorPool = descriptorPool;
    setInfo.descriptorSetCount = FRAMES;
    setInfo.pSetLayouts = layouts.data();
    if (vkAllocateDescriptorSets(device.device, &setInfo, descriptorSets.data()) != VK_SUCCESS)
        return fail("camera descriptor sets");

    for (uint32_t i = 0; i < FRAMES; ++i) {
        Frame& frame = frames[i];
        frame.cameraSet = descriptorSets[i];

        VkCommandPoolCreateInfo commandPoolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        commandPoolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        commandPoolInfo.queueFamilyIndex = family;
        if (vkCreateCommandPool(device.device, &commandPoolInfo, nullptr, &frame.commandPool) != VK_SUCCESS)
            return fail("command pool");

        VkCommandBufferAllocateInfo commandInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        commandInfo.commandPool = frame.commandPool;
        commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        commandInfo.commandBufferCount = 1;
        if (vkAllocateCommandBuffers(device.device, &commandInfo, &frame.commandBuffer) != VK_SUCCESS)
            return fail("command buffer");

        VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        VkSemaphoreCreateInfo semaphoreInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        if (vkCreateFence(device.device, &fenceInfo, nullptr, &frame.fence) != VK_SUCCESS ||
            vkCreateSemaphore(device.device, &semaphoreInfo, nullptr, &frame.available) != VK_SUCCESS)
            return fail("frame synchronization");

        if (!createMappedBuffer(device.device, physicalDevice.physical_device, CAMERA_BUFFER_SIZE,
                                VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, frame.cameraBuffer,
                                frame.cameraMemory, frame.cameraMapped))
            return fail("camera buffer");
        if (!createMappedBuffer(device.device, physicalDevice.physical_device, UI_VERTEX_BUFFER_SIZE,
                                VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, frame.uiVertexBuffer,
                                frame.uiVertexMemory, frame.uiVertexMapped))
            return fail("UI vertex buffer");

        VkDescriptorBufferInfo descriptorBuffer{};
        descriptorBuffer.buffer = frame.cameraBuffer;
        descriptorBuffer.range = CAMERA_BUFFER_SIZE;
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet = frame.cameraSet;
        write.dstBinding = 0;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        write.pBufferInfo = &descriptorBuffer;
        vkUpdateDescriptorSets(device.device, 1, &write, 0, nullptr);
    }
    return true;
}

bool Renderer::Impl::createModelTexture(const engine::assets::ModelData& source,
                                        GpuModel& model) {
    const VkDeviceSize imageBytes = source.textureRgba.size();
    VkBuffer stagingBuffer = VK_NULL_HANDLE;
    VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
    void* stagingMapped = nullptr;
    const auto releaseStaging = [&] {
        if (stagingMapped)
            vkUnmapMemory(device.device, stagingMemory);
        if (stagingBuffer)
            vkDestroyBuffer(device.device, stagingBuffer, nullptr);
        if (stagingMemory)
            vkFreeMemory(device.device, stagingMemory, nullptr);
    };
    if (!createMappedBuffer(device.device, physicalDevice.physical_device, imageBytes,
                            VK_BUFFER_USAGE_TRANSFER_SRC_BIT, stagingBuffer,
                            stagingMemory, stagingMapped)) {
        releaseStaging();
        return fail("model texture staging buffer");
    }
    std::memcpy(stagingMapped, source.textureRgba.data(), source.textureRgba.size());

    VkImageCreateInfo imageInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = VK_FORMAT_R8G8B8A8_SRGB;
    imageInfo.extent = {source.textureWidth, source.textureHeight, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (vkCreateImage(device.device, &imageInfo, nullptr, &model.textureImage) != VK_SUCCESS) {
        releaseStaging();
        return fail("model texture image");
    }

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(device.device, model.textureImage, &requirements);
    uint32_t memoryIndex = 0;
    if (!memoryType(physicalDevice.physical_device, requirements.memoryTypeBits,
                    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, memoryIndex)) {
        releaseStaging();
        return fail("model texture memory type");
    }
    VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memoryIndex;
    if (vkAllocateMemory(device.device, &allocation, nullptr, &model.textureMemory) != VK_SUCCESS ||
        vkBindImageMemory(device.device, model.textureImage, model.textureMemory, 0) != VK_SUCCESS) {
        releaseStaging();
        return fail("model texture memory");
    }

    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    poolInfo.queueFamilyIndex = family;
    if (vkCreateCommandPool(device.device, &poolInfo, nullptr, &commandPool) != VK_SUCCESS) {
        releaseStaging();
        return fail("model texture upload command pool");
    }
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    VkCommandBufferAllocateInfo commandInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    commandInfo.commandPool = commandPool;
    commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commandInfo.commandBufferCount = 1;
    if (vkAllocateCommandBuffers(device.device, &commandInfo, &commandBuffer) != VK_SUCCESS) {
        vkDestroyCommandPool(device.device, commandPool, nullptr);
        releaseStaging();
        return fail("model texture upload command buffer");
    }
    VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        vkDestroyCommandPool(device.device, commandPool, nullptr);
        releaseStaging();
        return fail("begin model texture upload");
    }

    VkImageMemoryBarrier2 toTransfer{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    toTransfer.srcStageMask = VK_PIPELINE_STAGE_2_NONE;
    toTransfer.srcAccessMask = VK_ACCESS_2_NONE;
    toTransfer.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    toTransfer.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    toTransfer.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toTransfer.image = model.textureImage;
    toTransfer.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    toTransfer.subresourceRange.levelCount = 1;
    toTransfer.subresourceRange.layerCount = 1;
    VkDependencyInfo transferDependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    transferDependency.imageMemoryBarrierCount = 1;
    transferDependency.pImageMemoryBarriers = &toTransfer;
    vkCmdPipelineBarrier2(commandBuffer, &transferDependency);

    VkBufferImageCopy copy{};
    copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    copy.imageSubresource.layerCount = 1;
    copy.imageExtent = {source.textureWidth, source.textureHeight, 1};
    vkCmdCopyBufferToImage(commandBuffer, stagingBuffer, model.textureImage,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);

    VkImageMemoryBarrier2 toSample{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    toSample.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    toSample.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    toSample.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    toSample.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    toSample.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    toSample.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    toSample.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toSample.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toSample.image = model.textureImage;
    toSample.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    toSample.subresourceRange.levelCount = 1;
    toSample.subresourceRange.layerCount = 1;
    VkDependencyInfo sampleDependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    sampleDependency.imageMemoryBarrierCount = 1;
    sampleDependency.pImageMemoryBarriers = &toSample;
    vkCmdPipelineBarrier2(commandBuffer, &sampleDependency);
    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        vkDestroyCommandPool(device.device, commandPool, nullptr);
        releaseStaging();
        return fail("end model texture upload");
    }

    VkCommandBufferSubmitInfo commandSubmit{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
    commandSubmit.commandBuffer = commandBuffer;
    VkSubmitInfo2 submit{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
    submit.commandBufferInfoCount = 1;
    submit.pCommandBufferInfos = &commandSubmit;
    const VkResult submitResult = vkQueueSubmit2(queue, 1, &submit, VK_NULL_HANDLE);
    const VkResult idleResult = submitResult == VK_SUCCESS ? vkQueueWaitIdle(queue) : submitResult;
    vkDestroyCommandPool(device.device, commandPool, nullptr);
    releaseStaging();
    if (idleResult != VK_SUCCESS)
        return fail("model texture upload submission");

    VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    viewInfo.image = model.textureImage;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = VK_FORMAT_R8G8B8A8_SRGB;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.layerCount = 1;
    if (vkCreateImageView(device.device, &viewInfo, nullptr, &model.textureView) != VK_SUCCESS)
        return fail("model texture image view");

    VkSamplerCreateInfo samplerInfo{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.maxLod = 0.0f;
    if (vkCreateSampler(device.device, &samplerInfo, nullptr, &model.textureSampler) != VK_SUCCESS)
        return fail("model texture sampler");

    VkDescriptorSetAllocateInfo setInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    setInfo.descriptorPool = modelTextureDescriptorPool;
    setInfo.descriptorSetCount = 1;
    setInfo.pSetLayouts = &modelTextureDescriptorSetLayout;
    if (vkAllocateDescriptorSets(device.device, &setInfo, &model.textureSet) != VK_SUCCESS)
        return fail("model texture descriptor set");

    VkDescriptorImageInfo imageDescriptor{};
    imageDescriptor.sampler = model.textureSampler;
    imageDescriptor.imageView = model.textureView;
    imageDescriptor.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = model.textureSet;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &imageDescriptor;
    vkUpdateDescriptorSets(device.device, 1, &write, 0, nullptr);
    return true;
}

bool Renderer::Impl::createModelResources(const engine::assets::ModelData& source,
                                         GpuModel& model) {
    if (source.vertices.empty() || source.indices.empty() ||
        source.indices.size() > std::numeric_limits<uint32_t>::max() ||
        source.textureWidth == 0 || source.textureHeight == 0 ||
        source.textureRgba.size() != static_cast<size_t>(source.textureWidth) *
                                         source.textureHeight * 4) {
        return fail("invalid model data");
    }

    void* vertexMapped = nullptr;
    const VkDeviceSize vertexBytes = source.vertices.size() * sizeof(source.vertices[0]);
    if (!createMappedBuffer(device.device, physicalDevice.physical_device, vertexBytes,
                            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, model.vertexBuffer,
                            model.vertexMemory, vertexMapped))
        return fail("model vertex buffer");
    std::memcpy(vertexMapped, source.vertices.data(), static_cast<size_t>(vertexBytes));
    vkUnmapMemory(device.device, model.vertexMemory);

    void* indexMapped = nullptr;
    const VkDeviceSize indexBytes = source.indices.size() * sizeof(source.indices[0]);
    if (!createMappedBuffer(device.device, physicalDevice.physical_device, indexBytes,
                            VK_BUFFER_USAGE_INDEX_BUFFER_BIT, model.indexBuffer,
                            model.indexMemory, indexMapped))
        return fail("model index buffer");
    std::memcpy(indexMapped, source.indices.data(), static_cast<size_t>(indexBytes));
    vkUnmapMemory(device.device, model.indexMemory);

    model.indexCount = static_cast<uint32_t>(source.indices.size());
    return createModelTexture(source, model);
}

bool Renderer::Impl::createFontAtlas() {
    std::array<uint8_t, FONT_WIDTH * FONT_HEIGHT> pixels{};
    for (uint32_t character = 32; character < 128; ++character) {
        const auto rows = glyphRows(static_cast<char>(character));
        const uint32_t glyph = character - 32;
        const uint32_t originX = (glyph % FONT_COLUMNS) * FONT_CELL_SIZE;
        const uint32_t originY = (glyph / FONT_COLUMNS) * FONT_CELL_SIZE;
        for (uint32_t y = 0; y < rows.size(); ++y) {
            for (uint32_t x = 0; x < 5; ++x) {
                if (rows[y] & (1u << (4 - x)))
                    pixels[(originY + y) * FONT_WIDTH + originX + x + 1] = 255;
            }
        }
    }

    VkBuffer stagingBuffer = VK_NULL_HANDLE;
    VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
    void* stagingMapped = nullptr;
    if (!createMappedBuffer(device.device, physicalDevice.physical_device, pixels.size(),
                            VK_BUFFER_USAGE_TRANSFER_SRC_BIT, stagingBuffer,
                            stagingMemory, stagingMapped))
        return fail("font staging buffer");
    std::memcpy(stagingMapped, pixels.data(), pixels.size());

    VkImageCreateInfo imageInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.format = VK_FORMAT_R8_UNORM;
    imageInfo.extent = {FONT_WIDTH, FONT_HEIGHT, 1};
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (vkCreateImage(device.device, &imageInfo, nullptr, &fontImage) != VK_SUCCESS) {
        vkUnmapMemory(device.device, stagingMemory);
        vkDestroyBuffer(device.device, stagingBuffer, nullptr);
        vkFreeMemory(device.device, stagingMemory, nullptr);
        return fail("font image");
    }

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(device.device, fontImage, &requirements);
    uint32_t memoryIndex = 0;
    if (!memoryType(physicalDevice.physical_device, requirements.memoryTypeBits,
                    VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, memoryIndex)) {
        vkUnmapMemory(device.device, stagingMemory);
        vkDestroyBuffer(device.device, stagingBuffer, nullptr);
        vkFreeMemory(device.device, stagingMemory, nullptr);
        return fail("font image memory type");
    }
    VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocation.allocationSize = requirements.size;
    allocation.memoryTypeIndex = memoryIndex;
    if (vkAllocateMemory(device.device, &allocation, nullptr, &fontMemory) != VK_SUCCESS ||
        vkBindImageMemory(device.device, fontImage, fontMemory, 0) != VK_SUCCESS) {
        vkUnmapMemory(device.device, stagingMemory);
        vkDestroyBuffer(device.device, stagingBuffer, nullptr);
        vkFreeMemory(device.device, stagingMemory, nullptr);
        return fail("font image allocation");
    }

    VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    viewInfo.image = fontImage;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = VK_FORMAT_R8_UNORM;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.layerCount = 1;
    if (vkCreateImageView(device.device, &viewInfo, nullptr, &fontView) != VK_SUCCESS) {
        vkUnmapMemory(device.device, stagingMemory);
        vkDestroyBuffer(device.device, stagingBuffer, nullptr);
        vkFreeMemory(device.device, stagingMemory, nullptr);
        return fail("font image view");
    }

    VkSamplerCreateInfo samplerInfo{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    samplerInfo.magFilter = VK_FILTER_NEAREST;
    samplerInfo.minFilter = VK_FILTER_NEAREST;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.maxLod = 0.0f;
    if (vkCreateSampler(device.device, &samplerInfo, nullptr, &fontSampler) != VK_SUCCESS) {
        vkUnmapMemory(device.device, stagingMemory);
        vkDestroyBuffer(device.device, stagingBuffer, nullptr);
        vkFreeMemory(device.device, stagingMemory, nullptr);
        return fail("font sampler");
    }

    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    poolInfo.queueFamilyIndex = family;
    if (vkCreateCommandPool(device.device, &poolInfo, nullptr, &commandPool) != VK_SUCCESS) {
        vkUnmapMemory(device.device, stagingMemory);
        vkDestroyBuffer(device.device, stagingBuffer, nullptr);
        vkFreeMemory(device.device, stagingMemory, nullptr);
        return fail("font upload command pool");
    }
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    VkCommandBufferAllocateInfo commandInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    commandInfo.commandPool = commandPool;
    commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    commandInfo.commandBufferCount = 1;
    if (vkAllocateCommandBuffers(device.device, &commandInfo, &commandBuffer) != VK_SUCCESS) {
        vkDestroyCommandPool(device.device, commandPool, nullptr);
        vkUnmapMemory(device.device, stagingMemory);
        vkDestroyBuffer(device.device, stagingBuffer, nullptr);
        vkFreeMemory(device.device, stagingMemory, nullptr);
        return fail("font upload command buffer");
    }

    VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        vkDestroyCommandPool(device.device, commandPool, nullptr);
        vkUnmapMemory(device.device, stagingMemory);
        vkDestroyBuffer(device.device, stagingBuffer, nullptr);
        vkFreeMemory(device.device, stagingMemory, nullptr);
        return fail("begin font upload");
    }
    VkImageMemoryBarrier2 toTransfer{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    toTransfer.srcStageMask = VK_PIPELINE_STAGE_2_NONE;
    toTransfer.srcAccessMask = VK_ACCESS_2_NONE;
    toTransfer.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    toTransfer.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    toTransfer.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toTransfer.image = fontImage;
    toTransfer.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    toTransfer.subresourceRange.levelCount = 1;
    toTransfer.subresourceRange.layerCount = 1;
    VkDependencyInfo transferDependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    transferDependency.imageMemoryBarrierCount = 1;
    transferDependency.pImageMemoryBarriers = &toTransfer;
    vkCmdPipelineBarrier2(commandBuffer, &transferDependency);

    VkBufferImageCopy copy{};
    copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    copy.imageSubresource.layerCount = 1;
    copy.imageExtent = {FONT_WIDTH, FONT_HEIGHT, 1};
    vkCmdCopyBufferToImage(commandBuffer, stagingBuffer, fontImage,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);

    VkImageMemoryBarrier2 toSample{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    toSample.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    toSample.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    toSample.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    toSample.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    toSample.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    toSample.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    toSample.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toSample.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    toSample.image = fontImage;
    toSample.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    toSample.subresourceRange.levelCount = 1;
    toSample.subresourceRange.layerCount = 1;
    VkDependencyInfo sampleDependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    sampleDependency.imageMemoryBarrierCount = 1;
    sampleDependency.pImageMemoryBarriers = &toSample;
    vkCmdPipelineBarrier2(commandBuffer, &sampleDependency);
    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        vkDestroyCommandPool(device.device, commandPool, nullptr);
        vkUnmapMemory(device.device, stagingMemory);
        vkDestroyBuffer(device.device, stagingBuffer, nullptr);
        vkFreeMemory(device.device, stagingMemory, nullptr);
        return fail("end font upload");
    }

    VkCommandBufferSubmitInfo commandSubmit{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
    commandSubmit.commandBuffer = commandBuffer;
    VkSubmitInfo2 submit{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
    submit.commandBufferInfoCount = 1;
    submit.pCommandBufferInfos = &commandSubmit;
    const VkResult submitResult = vkQueueSubmit2(queue, 1, &submit, VK_NULL_HANDLE);
    const VkResult idleResult = submitResult == VK_SUCCESS ? vkQueueWaitIdle(queue) : submitResult;
    vkDestroyCommandPool(device.device, commandPool, nullptr);
    vkUnmapMemory(device.device, stagingMemory);
    vkDestroyBuffer(device.device, stagingBuffer, nullptr);
    vkFreeMemory(device.device, stagingMemory, nullptr);
    if (idleResult != VK_SUCCESS)
        return fail("font upload submission");

    VkDescriptorSetLayoutBinding fontBinding{};
    fontBinding.binding = 0;
    fontBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    fontBinding.descriptorCount = 1;
    fontBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    VkDescriptorSetLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    layoutInfo.bindingCount = 1;
    layoutInfo.pBindings = &fontBinding;
    if (vkCreateDescriptorSetLayout(device.device, &layoutInfo, nullptr,
                                    &uiDescriptorSetLayout) != VK_SUCCESS)
        return fail("font descriptor layout");

    VkDescriptorPoolSize poolSize{};
    poolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSize.descriptorCount = 1;
    VkDescriptorPoolCreateInfo descriptorPoolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    descriptorPoolInfo.maxSets = 1;
    descriptorPoolInfo.poolSizeCount = 1;
    descriptorPoolInfo.pPoolSizes = &poolSize;
    if (vkCreateDescriptorPool(device.device, &descriptorPoolInfo, nullptr, &uiDescriptorPool) != VK_SUCCESS)
        return fail("font descriptor pool");

    VkDescriptorSetAllocateInfo setInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    setInfo.descriptorPool = uiDescriptorPool;
    setInfo.descriptorSetCount = 1;
    setInfo.pSetLayouts = &uiDescriptorSetLayout;
    if (vkAllocateDescriptorSets(device.device, &setInfo, &uiDescriptorSet) != VK_SUCCESS)
        return fail("font descriptor set");

    VkDescriptorImageInfo imageDescriptor{};
    imageDescriptor.sampler = fontSampler;
    imageDescriptor.imageView = fontView;
    imageDescriptor.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = uiDescriptorSet;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &imageDescriptor;
    vkUpdateDescriptorSets(device.device, 1, &write, 0, nullptr);
    return true;
}

bool Renderer::Impl::createPipeline() {
    const char* executablePath = SDL_GetBasePath();
    if (!executablePath)
        return fail(SDL_GetError());
    const std::string basePath(executablePath);
    std::vector<char> vertCode;
    std::vector<char> fragCode;
    if (!readFile(basePath + "cube.vert.spv", vertCode) ||
        !readFile(basePath + "cube.frag.spv", fragCode))
        return fail("shader files");

    VkShaderModuleCreateInfo shaderInfo{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    shaderInfo.codeSize = vertCode.size();
    shaderInfo.pCode = reinterpret_cast<const uint32_t*>(vertCode.data());
    VkShaderModule vertex = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device.device, &shaderInfo, nullptr, &vertex) != VK_SUCCESS)
        return fail("vertex shader");
    shaderInfo.codeSize = fragCode.size();
    shaderInfo.pCode = reinterpret_cast<const uint32_t*>(fragCode.data());
    VkShaderModule fragment = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device.device, &shaderInfo, nullptr, &fragment) != VK_SUCCESS) {
        vkDestroyShaderModule(device.device, vertex, nullptr);
        return fail("fragment shader");
    }

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vertex;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fragment;
    stages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vertexInput{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo inputAssembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo viewportState{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rasterizer{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo depthState{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depthState.depthTestEnable = VK_TRUE;
    depthState.depthWriteEnable = VK_TRUE;
    depthState.depthCompareOp = VK_COMPARE_OP_LESS;
    depthState.minDepthBounds = 0.0f;
    depthState.maxDepthBounds = 1.0f;

    VkPipelineColorBlendAttachmentState colorAttachment{};
    colorAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                     VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo colorBlend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    colorBlend.attachmentCount = 1;
    colorBlend.pAttachments = &colorAttachment;

    VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamicInfo{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamicInfo.dynamicStateCount = 2;
    dynamicInfo.pDynamicStates = dynamicStates;

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    pushRange.size = sizeof(ObjectPushConstants);
    const std::array<VkDescriptorSetLayout, 2> layouts{
        descriptorSetLayout, shadow.descriptorSetLayout
    };
    VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layoutInfo.setLayoutCount = static_cast<uint32_t>(layouts.size());
    layoutInfo.pSetLayouts = layouts.data();
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &pushRange;
    if (vkCreatePipelineLayout(device.device, &layoutInfo, nullptr, &pipelineLayout) != VK_SUCCESS) {
        vkDestroyShaderModule(device.device, fragment, nullptr);
        vkDestroyShaderModule(device.device, vertex, nullptr);
        return fail("pipeline layout");
    }

    const VkFormat colorFormat = swapchain.image_format;
    VkPipelineRenderingCreateInfo renderingInfo{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    renderingInfo.colorAttachmentCount = 1;
    renderingInfo.pColorAttachmentFormats = &colorFormat;
    renderingInfo.depthAttachmentFormat = depthFormat;

    VkGraphicsPipelineCreateInfo pipelineInfo{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pipelineInfo.pNext = &renderingInfo;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = stages;
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisample;
    pipelineInfo.pDepthStencilState = &depthState;
    pipelineInfo.pColorBlendState = &colorBlend;
    pipelineInfo.pDynamicState = &dynamicInfo;
    pipelineInfo.layout = pipelineLayout;
    pipelineInfo.renderPass = VK_NULL_HANDLE;

    const VkResult result = vkCreateGraphicsPipelines(device.device, VK_NULL_HANDLE, 1,
                                                       &pipelineInfo, nullptr, &pipeline);
    vkDestroyShaderModule(device.device, fragment, nullptr);
    vkDestroyShaderModule(device.device, vertex, nullptr);
    if (result != VK_SUCCESS)
        return fail("graphics pipeline");
    return createUiPipeline() && createModelPipeline() && createShadowPipelines();
}

bool Renderer::Impl::createShadowPipelines() {
    const char* executablePath = SDL_GetBasePath();
    if (!executablePath)
        return fail(SDL_GetError());
    const std::string basePath(executablePath);
    std::vector<char> cubeCode;
    std::vector<char> modelCode;
    if (!readFile(basePath + "shadow_cube.vert.spv", cubeCode) ||
        !readFile(basePath + "shadow_model.vert.spv", modelCode))
        return fail("shadow shader files");

    VkShaderModuleCreateInfo shaderInfo{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    shaderInfo.codeSize = cubeCode.size();
    shaderInfo.pCode = reinterpret_cast<const uint32_t*>(cubeCode.data());
    VkShaderModule cubeVertex = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device.device, &shaderInfo, nullptr, &cubeVertex) != VK_SUCCESS)
        return fail("shadow cube vertex shader");
    shaderInfo.codeSize = modelCode.size();
    shaderInfo.pCode = reinterpret_cast<const uint32_t*>(modelCode.data());
    VkShaderModule modelVertex = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device.device, &shaderInfo, nullptr, &modelVertex) != VK_SUCCESS) {
        vkDestroyShaderModule(device.device, cubeVertex, nullptr);
        return fail("shadow model vertex shader");
    }

    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    pushRange.size = sizeof(ObjectPushConstants);
    VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layoutInfo.setLayoutCount = 1;
    layoutInfo.pSetLayouts = &descriptorSetLayout;
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &pushRange;
    if (vkCreatePipelineLayout(device.device, &layoutInfo, nullptr,
                               &shadowPipelineLayout) != VK_SUCCESS) {
        vkDestroyShaderModule(device.device, modelVertex, nullptr);
        vkDestroyShaderModule(device.device, cubeVertex, nullptr);
        return fail("shadow pipeline layout");
    }

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO
    };
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewportState{
        VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO
    };
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rasterizer{
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO
    };
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.depthBiasEnable = VK_TRUE;
    rasterizer.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo multisample{
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO
    };
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depthState{
        VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO
    };
    depthState.depthTestEnable = VK_TRUE;
    depthState.depthWriteEnable = VK_TRUE;
    depthState.depthCompareOp = VK_COMPARE_OP_LESS;
    VkDynamicState dynamicStates[] = {
        VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_BIAS
    };
    VkPipelineDynamicStateCreateInfo dynamicInfo{
        VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO
    };
    dynamicInfo.dynamicStateCount = static_cast<uint32_t>(std::size(dynamicStates));
    dynamicInfo.pDynamicStates = dynamicStates;
    VkPipelineColorBlendStateCreateInfo colorBlend{
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO
    };
    VkPipelineRenderingCreateInfo renderingInfo{
        VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO
    };
    renderingInfo.depthAttachmentFormat = depthFormat;

    const auto createPipelineFor = [&](VkShaderModule vertex,
                                       VkPipelineVertexInputStateCreateInfo& vertexInput,
                                       VkPipeline& target) {
        VkPipelineShaderStageCreateInfo stage{
            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO
        };
        stage.stage = VK_SHADER_STAGE_VERTEX_BIT;
        stage.module = vertex;
        stage.pName = "main";
        VkGraphicsPipelineCreateInfo pipelineInfo{
            VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO
        };
        pipelineInfo.pNext = &renderingInfo;
        pipelineInfo.stageCount = 1;
        pipelineInfo.pStages = &stage;
        pipelineInfo.pVertexInputState = &vertexInput;
        pipelineInfo.pInputAssemblyState = &inputAssembly;
        pipelineInfo.pViewportState = &viewportState;
        pipelineInfo.pRasterizationState = &rasterizer;
        pipelineInfo.pMultisampleState = &multisample;
        pipelineInfo.pDepthStencilState = &depthState;
        pipelineInfo.pColorBlendState = &colorBlend;
        pipelineInfo.pDynamicState = &dynamicInfo;
        pipelineInfo.layout = shadowPipelineLayout;
        pipelineInfo.renderPass = VK_NULL_HANDLE;
        return vkCreateGraphicsPipelines(device.device, VK_NULL_HANDLE, 1,
                                         &pipelineInfo, nullptr, &target) == VK_SUCCESS;
    };

    VkPipelineVertexInputStateCreateInfo cubeInput{
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO
    };
    VkVertexInputBindingDescription binding{};
    binding.binding = 0;
    binding.stride = sizeof(engine::assets::ModelVertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    VkVertexInputAttributeDescription positionAttribute{
        0, 0, VK_FORMAT_R32G32B32_SFLOAT,
        static_cast<uint32_t>(offsetof(engine::assets::ModelVertex, position))
    };
    VkPipelineVertexInputStateCreateInfo modelInput{
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO
    };
    modelInput.vertexBindingDescriptionCount = 1;
    modelInput.pVertexBindingDescriptions = &binding;
    modelInput.vertexAttributeDescriptionCount = 1;
    modelInput.pVertexAttributeDescriptions = &positionAttribute;
    const bool created = createPipelineFor(cubeVertex, cubeInput, shadowCubePipeline) &&
                         createPipelineFor(modelVertex, modelInput, shadowModelPipeline);
    vkDestroyShaderModule(device.device, modelVertex, nullptr);
    vkDestroyShaderModule(device.device, cubeVertex, nullptr);
    if (!created)
        return fail("shadow graphics pipeline");
    return true;
}

bool Renderer::Impl::createModelPipeline() {
    if (!modelTextureDescriptorSetLayout) {
        VkDescriptorSetLayoutBinding textureBinding{};
        textureBinding.binding = 0;
        textureBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        textureBinding.descriptorCount = 1;
        textureBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        VkDescriptorSetLayoutCreateInfo descriptorLayout{
            VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO
        };
        descriptorLayout.bindingCount = 1;
        descriptorLayout.pBindings = &textureBinding;
        if (vkCreateDescriptorSetLayout(device.device, &descriptorLayout, nullptr,
                                        &modelTextureDescriptorSetLayout) != VK_SUCCESS)
            return fail("model texture descriptor layout");

        VkDescriptorPoolSize poolSize{};
        poolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        poolSize.descriptorCount = 64;
        VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
        poolInfo.maxSets = 64;
        poolInfo.poolSizeCount = 1;
        poolInfo.pPoolSizes = &poolSize;
        if (vkCreateDescriptorPool(device.device, &poolInfo, nullptr,
                                   &modelTextureDescriptorPool) != VK_SUCCESS)
            return fail("model texture descriptor pool");
    }

    const char* executablePath = SDL_GetBasePath();
    if (!executablePath)
        return fail(SDL_GetError());
    const std::string basePath(executablePath);
    std::vector<char> vertCode;
    std::vector<char> fragCode;
    if (!readFile(basePath + "model.vert.spv", vertCode) ||
        !readFile(basePath + "model.frag.spv", fragCode))
        return fail("model shader files");

    VkShaderModuleCreateInfo shaderInfo{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    shaderInfo.codeSize = vertCode.size();
    shaderInfo.pCode = reinterpret_cast<const uint32_t*>(vertCode.data());
    VkShaderModule vertex = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device.device, &shaderInfo, nullptr, &vertex) != VK_SUCCESS)
        return fail("model vertex shader");
    shaderInfo.codeSize = fragCode.size();
    shaderInfo.pCode = reinterpret_cast<const uint32_t*>(fragCode.data());
    VkShaderModule fragment = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device.device, &shaderInfo, nullptr, &fragment) != VK_SUCCESS) {
        vkDestroyShaderModule(device.device, vertex, nullptr);
        return fail("model fragment shader");
    }

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vertex;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fragment;
    stages[1].pName = "main";

    VkVertexInputBindingDescription binding{};
    binding.binding = 0;
    binding.stride = sizeof(engine::assets::ModelVertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(engine::assets::ModelVertex, position)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(engine::assets::ModelVertex, normal)},
        {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(engine::assets::ModelVertex, texcoord)}
    };
    VkPipelineVertexInputStateCreateInfo vertexInput{
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO
    };
    vertexInput.vertexBindingDescriptionCount = 1;
    vertexInput.pVertexBindingDescriptions = &binding;
    vertexInput.vertexAttributeDescriptionCount = static_cast<uint32_t>(std::size(attributes));
    vertexInput.pVertexAttributeDescriptions = attributes;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO
    };
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewportState{
        VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO
    };
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rasterizer{
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO
    };
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo multisample{
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO
    };
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depthState{
        VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO
    };
    depthState.depthTestEnable = VK_TRUE;
    depthState.depthWriteEnable = VK_TRUE;
    depthState.depthCompareOp = VK_COMPARE_OP_LESS;

    VkPipelineColorBlendAttachmentState colorAttachment{};
    colorAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                     VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo colorBlend{
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO
    };
    colorBlend.attachmentCount = 1;
    colorBlend.pAttachments = &colorAttachment;

    VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamicInfo{
        VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO
    };
    dynamicInfo.dynamicStateCount = 2;
    dynamicInfo.pDynamicStates = dynamicStates;

    const std::array<VkDescriptorSetLayout, 3> layouts{
        descriptorSetLayout, modelTextureDescriptorSetLayout, shadow.descriptorSetLayout
    };
    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    pushRange.size = sizeof(ObjectPushConstants);
    VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layoutInfo.setLayoutCount = static_cast<uint32_t>(layouts.size());
    layoutInfo.pSetLayouts = layouts.data();
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &pushRange;
    if (vkCreatePipelineLayout(device.device, &layoutInfo, nullptr, &modelPipelineLayout) != VK_SUCCESS) {
        vkDestroyShaderModule(device.device, fragment, nullptr);
        vkDestroyShaderModule(device.device, vertex, nullptr);
        return fail("model pipeline layout");
    }

    const VkFormat colorFormat = swapchain.image_format;
    VkPipelineRenderingCreateInfo renderingInfo{
        VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO
    };
    renderingInfo.colorAttachmentCount = 1;
    renderingInfo.pColorAttachmentFormats = &colorFormat;
    renderingInfo.depthAttachmentFormat = depthFormat;
    VkGraphicsPipelineCreateInfo pipelineInfo{
        VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO
    };
    pipelineInfo.pNext = &renderingInfo;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = stages;
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisample;
    pipelineInfo.pDepthStencilState = &depthState;
    pipelineInfo.pColorBlendState = &colorBlend;
    pipelineInfo.pDynamicState = &dynamicInfo;
    pipelineInfo.layout = modelPipelineLayout;
    pipelineInfo.renderPass = VK_NULL_HANDLE;

    const VkResult result = vkCreateGraphicsPipelines(device.device, VK_NULL_HANDLE, 1,
                                                       &pipelineInfo, nullptr, &modelPipeline);
    vkDestroyShaderModule(device.device, fragment, nullptr);
    vkDestroyShaderModule(device.device, vertex, nullptr);
    if (result != VK_SUCCESS)
        return fail("model graphics pipeline");
    return true;
}

bool Renderer::Impl::createUiPipeline() {
    const char* executablePath = SDL_GetBasePath();
    if (!executablePath)
        return fail(SDL_GetError());
    const std::string basePath(executablePath);
    std::vector<char> vertCode;
    std::vector<char> fragCode;
    if (!readFile(basePath + "ui.vert.spv", vertCode) ||
        !readFile(basePath + "ui.frag.spv", fragCode))
        return fail("UI shader files");

    VkShaderModuleCreateInfo shaderInfo{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    shaderInfo.codeSize = vertCode.size();
    shaderInfo.pCode = reinterpret_cast<const uint32_t*>(vertCode.data());
    VkShaderModule vertex = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device.device, &shaderInfo, nullptr, &vertex) != VK_SUCCESS)
        return fail("UI vertex shader");
    shaderInfo.codeSize = fragCode.size();
    shaderInfo.pCode = reinterpret_cast<const uint32_t*>(fragCode.data());
    VkShaderModule fragment = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device.device, &shaderInfo, nullptr, &fragment) != VK_SUCCESS) {
        vkDestroyShaderModule(device.device, vertex, nullptr);
        return fail("UI fragment shader");
    }

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vertex;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fragment;
    stages[1].pName = "main";

    VkVertexInputBindingDescription binding{};
    binding.binding = 0;
    binding.stride = sizeof(UiVertex);
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(UiVertex, position)},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(UiVertex, texcoord)},
        {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(UiVertex, color)},
        {3, 0, VK_FORMAT_R32_SFLOAT, offsetof(UiVertex, textured)}
    };
    VkPipelineVertexInputStateCreateInfo vertexInput{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vertexInput.vertexBindingDescriptionCount = 1;
    vertexInput.pVertexBindingDescriptions = &binding;
    vertexInput.vertexAttributeDescriptionCount = static_cast<uint32_t>(std::size(attributes));
    vertexInput.pVertexAttributeDescriptions = attributes;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewportState{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rasterizer{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depthState{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depthState.depthTestEnable = VK_FALSE;
    depthState.depthWriteEnable = VK_FALSE;

    VkPipelineColorBlendAttachmentState blendAttachment{};
    blendAttachment.blendEnable = VK_TRUE;
    blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    blendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
    blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    blendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
    blendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                     VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo colorBlend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    colorBlend.attachmentCount = 1;
    colorBlend.pAttachments = &blendAttachment;

    VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamicInfo{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamicInfo.dynamicStateCount = 2;
    dynamicInfo.pDynamicStates = dynamicStates;
    VkPushConstantRange viewportRange{};
    viewportRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    viewportRange.size = sizeof(UiViewport);
    VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layoutInfo.setLayoutCount = 1;
    layoutInfo.pSetLayouts = &uiDescriptorSetLayout;
    layoutInfo.pushConstantRangeCount = 1;
    layoutInfo.pPushConstantRanges = &viewportRange;
    if (vkCreatePipelineLayout(device.device, &layoutInfo, nullptr, &uiPipelineLayout) != VK_SUCCESS) {
        vkDestroyShaderModule(device.device, fragment, nullptr);
        vkDestroyShaderModule(device.device, vertex, nullptr);
        return fail("UI pipeline layout");
    }

    const VkFormat colorFormat = swapchain.image_format;
    VkPipelineRenderingCreateInfo renderingInfo{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    renderingInfo.colorAttachmentCount = 1;
    renderingInfo.pColorAttachmentFormats = &colorFormat;
    renderingInfo.depthAttachmentFormat = depthFormat;
    VkGraphicsPipelineCreateInfo pipelineInfo{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pipelineInfo.pNext = &renderingInfo;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = stages;
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisample;
    pipelineInfo.pDepthStencilState = &depthState;
    pipelineInfo.pColorBlendState = &colorBlend;
    pipelineInfo.pDynamicState = &dynamicInfo;
    pipelineInfo.layout = uiPipelineLayout;
    pipelineInfo.renderPass = VK_NULL_HANDLE;

    const VkResult result = vkCreateGraphicsPipelines(device.device, VK_NULL_HANDLE, 1,
                                                       &pipelineInfo, nullptr, &uiPipeline);
    vkDestroyShaderModule(device.device, fragment, nullptr);
    vkDestroyShaderModule(device.device, vertex, nullptr);
    if (result != VK_SUCCESS)
        return fail("UI graphics pipeline");
    return true;
}

void Renderer::Impl::destroyPipeline() {
    if (pipeline)
        vkDestroyPipeline(device.device, pipeline, nullptr);
    pipeline = VK_NULL_HANDLE;
    if (pipelineLayout)
        vkDestroyPipelineLayout(device.device, pipelineLayout, nullptr);
    pipelineLayout = VK_NULL_HANDLE;
    if (uiPipeline)
        vkDestroyPipeline(device.device, uiPipeline, nullptr);
    uiPipeline = VK_NULL_HANDLE;
    if (uiPipelineLayout)
        vkDestroyPipelineLayout(device.device, uiPipelineLayout, nullptr);
    uiPipelineLayout = VK_NULL_HANDLE;
    if (modelPipeline)
        vkDestroyPipeline(device.device, modelPipeline, nullptr);
    modelPipeline = VK_NULL_HANDLE;
    if (modelPipelineLayout)
        vkDestroyPipelineLayout(device.device, modelPipelineLayout, nullptr);
    modelPipelineLayout = VK_NULL_HANDLE;
    if (shadowCubePipeline)
        vkDestroyPipeline(device.device, shadowCubePipeline, nullptr);
    shadowCubePipeline = VK_NULL_HANDLE;
    if (shadowModelPipeline)
        vkDestroyPipeline(device.device, shadowModelPipeline, nullptr);
    shadowModelPipeline = VK_NULL_HANDLE;
    if (shadowPipelineLayout)
        vkDestroyPipelineLayout(device.device, shadowPipelineLayout, nullptr);
    shadowPipelineLayout = VK_NULL_HANDLE;
}

void Renderer::Impl::destroyModelResource(GpuModel& model) {
    if (model.textureSet && modelTextureDescriptorPool)
        vkFreeDescriptorSets(device.device, modelTextureDescriptorPool, 1, &model.textureSet);
    if (model.textureSampler)
        vkDestroySampler(device.device, model.textureSampler, nullptr);
    if (model.textureView)
        vkDestroyImageView(device.device, model.textureView, nullptr);
    if (model.textureImage)
        vkDestroyImage(device.device, model.textureImage, nullptr);
    if (model.textureMemory)
        vkFreeMemory(device.device, model.textureMemory, nullptr);
    if (model.vertexBuffer)
        vkDestroyBuffer(device.device, model.vertexBuffer, nullptr);
    if (model.vertexMemory)
        vkFreeMemory(device.device, model.vertexMemory, nullptr);
    if (model.indexBuffer)
        vkDestroyBuffer(device.device, model.indexBuffer, nullptr);
    if (model.indexMemory)
        vkFreeMemory(device.device, model.indexMemory, nullptr);
    model = {};
}

void Renderer::Impl::destroyModelResources() {
    for (GpuModel& model : models)
        destroyModelResource(model);
    models.clear();
    if (modelTextureDescriptorPool)
        vkDestroyDescriptorPool(device.device, modelTextureDescriptorPool, nullptr);
    modelTextureDescriptorPool = VK_NULL_HANDLE;
    if (modelTextureDescriptorSetLayout)
        vkDestroyDescriptorSetLayout(device.device, modelTextureDescriptorSetLayout, nullptr);
    modelTextureDescriptorSetLayout = VK_NULL_HANDLE;
}

void Renderer::Impl::destroyShadowTarget() {
    if (shadow.descriptorPool)
        vkDestroyDescriptorPool(device.device, shadow.descriptorPool, nullptr);
    if (shadow.descriptorSetLayout)
        vkDestroyDescriptorSetLayout(device.device, shadow.descriptorSetLayout, nullptr);
    if (shadow.sampler)
        vkDestroySampler(device.device, shadow.sampler, nullptr);
    if (shadow.view)
        vkDestroyImageView(device.device, shadow.view, nullptr);
    if (shadow.image)
        vkDestroyImage(device.device, shadow.image, nullptr);
    if (shadow.memory)
        vkFreeMemory(device.device, shadow.memory, nullptr);
    shadow = {};
}

void Renderer::Impl::destroySwapchainObjects() {
    for (SwapchainImage& entry : swapchainImages) {
        if (entry.depth.view)
            vkDestroyImageView(device.device, entry.depth.view, nullptr);
        if (entry.depth.image)
            vkDestroyImage(device.device, entry.depth.image, nullptr);
        if (entry.depth.memory)
            vkFreeMemory(device.device, entry.depth.memory, nullptr);
        if (entry.finished)
            vkDestroySemaphore(device.device, entry.finished, nullptr);
        if (entry.view)
            vkDestroyImageView(device.device, entry.view, nullptr);
    }
    swapchainImages.clear();
}

void Renderer::Impl::destroyFrameData() {
    for (Frame& frame : frames) {
        if (frame.cameraMapped)
            vkUnmapMemory(device.device, frame.cameraMemory);
        if (frame.uiVertexMapped)
            vkUnmapMemory(device.device, frame.uiVertexMemory);
        if (frame.cameraBuffer)
            vkDestroyBuffer(device.device, frame.cameraBuffer, nullptr);
        if (frame.uiVertexBuffer)
            vkDestroyBuffer(device.device, frame.uiVertexBuffer, nullptr);
        if (frame.cameraMemory)
            vkFreeMemory(device.device, frame.cameraMemory, nullptr);
        if (frame.uiVertexMemory)
            vkFreeMemory(device.device, frame.uiVertexMemory, nullptr);
        if (frame.fence)
            vkDestroyFence(device.device, frame.fence, nullptr);
        if (frame.available)
            vkDestroySemaphore(device.device, frame.available, nullptr);
        if (frame.commandPool)
            vkDestroyCommandPool(device.device, frame.commandPool, nullptr);
        frame = {};
    }
    if (descriptorPool)
        vkDestroyDescriptorPool(device.device, descriptorPool, nullptr);
    descriptorPool = VK_NULL_HANDLE;
    if (descriptorSetLayout)
        vkDestroyDescriptorSetLayout(device.device, descriptorSetLayout, nullptr);
    descriptorSetLayout = VK_NULL_HANDLE;
}

void Renderer::Impl::destroyFontAtlas() {
    if (uiDescriptorPool)
        vkDestroyDescriptorPool(device.device, uiDescriptorPool, nullptr);
    uiDescriptorPool = VK_NULL_HANDLE;
    uiDescriptorSet = VK_NULL_HANDLE;
    if (uiDescriptorSetLayout)
        vkDestroyDescriptorSetLayout(device.device, uiDescriptorSetLayout, nullptr);
    uiDescriptorSetLayout = VK_NULL_HANDLE;
    if (fontSampler)
        vkDestroySampler(device.device, fontSampler, nullptr);
    if (fontView)
        vkDestroyImageView(device.device, fontView, nullptr);
    if (fontImage)
        vkDestroyImage(device.device, fontImage, nullptr);
    if (fontMemory)
        vkFreeMemory(device.device, fontMemory, nullptr);
    fontSampler = VK_NULL_HANDLE;
    fontView = VK_NULL_HANDLE;
    fontImage = VK_NULL_HANDLE;
    fontMemory = VK_NULL_HANDLE;
}

bool Renderer::Impl::recreateSwapchain() {
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(window, &width, &height);
    if (width <= 0 || height <= 0)
        return true;
    if (vkDeviceWaitIdle(device.device) != VK_SUCCESS)
        return fail("wait before swapchain recreation");

    auto result = vkb::SwapchainBuilder(device)
        .set_old_swapchain(swapchain)
        .set_desired_extent(static_cast<uint32_t>(width), static_cast<uint32_t>(height))
        .set_desired_present_mode(VK_PRESENT_MODE_FIFO_KHR)
        .build();
    if (!result)
        return fail("swapchain recreation");

    const VkFormat oldFormat = swapchain.image_format;
    destroySwapchainObjects();
    vkb::destroy_swapchain(swapchain);
    swapchain = result.value();
    if (!createSwapchainImageData())
        return false;
    if (oldFormat != swapchain.image_format) {
        destroyPipeline();
        if (!createPipeline())
            return false;
    }
    return true;
}

Renderer::Renderer() : impl(std::make_unique<Impl>()) {}

Renderer::~Renderer() {
    shutdown();
}

bool Renderer::init(SDL_Window* window) {
    Impl& r = *impl;
    r.window = window;

    auto system = vkb::SystemInfo::get_system_info();
    const bool validation = system && system->validation_layers_available;
    auto instance = vkb::InstanceBuilder()
        .set_app_name("til I die")
        .require_api_version(1, 3, 0)
        .request_validation_layers()
        .use_default_debug_messenger()
        .build();
    if (!instance)
        return fail("instance");
    r.instance = instance.value();

    VkDebugUtilsMessengerCreateInfoEXT debugInfo{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
    debugInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    debugInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                            VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                            VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    debugInfo.pfnUserCallback = validationErrorCallback;
    debugInfo.pUserData = &r.validationErrors;
    const auto createDebugMessenger = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
        vkGetInstanceProcAddr(r.instance.instance, "vkCreateDebugUtilsMessengerEXT"));
    r.destroyDebugMessenger = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
        vkGetInstanceProcAddr(r.instance.instance, "vkDestroyDebugUtilsMessengerEXT"));
    if (!createDebugMessenger || !r.destroyDebugMessenger ||
        createDebugMessenger(r.instance.instance, &debugInfo, nullptr, &r.debugMessenger) != VK_SUCCESS)
        return fail("validation error counter");

    if (!SDL_Vulkan_CreateSurface(window, r.instance.instance, nullptr, &r.surface))
        return fail(SDL_GetError());

    VkPhysicalDeviceVulkan13Features features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    features.dynamicRendering = VK_TRUE;
    features.synchronization2 = VK_TRUE;
    auto physical = vkb::PhysicalDeviceSelector(r.instance)
        .set_surface(r.surface)
        .set_minimum_version(1, 3)
        .set_required_features_13(features)
        .select();
    if (!physical)
        return fail("no suitable GPU");
    r.physicalDevice = physical.value();

    auto device = vkb::DeviceBuilder(r.physicalDevice).build();
    if (!device)
        return fail("device");
    r.device = device.value();

    auto queue = r.device.get_queue(vkb::QueueType::graphics);
    auto family = r.device.get_queue_index(vkb::QueueType::graphics);
    if (!queue || !family)
        return fail("graphics queue");
    r.queue = queue.value();
    r.family = family.value();

    const std::array<VkFormat, 3> depthFormats{
        VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT
    };
    for (VkFormat format : depthFormats) {
        VkFormatProperties properties{};
        vkGetPhysicalDeviceFormatProperties(r.physicalDevice.physical_device, format, &properties);
        const VkFormatFeatureFlags requiredFeatures =
            VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
        if ((properties.optimalTilingFeatures & requiredFeatures) == requiredFeatures) {
            r.depthFormat = format;
            break;
        }
    }
    if (r.depthFormat == VK_FORMAT_UNDEFINED)
        return fail("no supported depth format");

    if (!r.createSwapchain() ||
        !r.createFrameData() ||
        !r.createSwapchainImageData() ||
        !r.createShadowTarget() ||
        !r.createFontAtlas() ||
        !r.createPipeline())
        return false;

    std::printf("Renderer ready on %s, validation %s\n",
                r.physicalDevice.name.c_str(), validation ? "on" : "OFF");
    std::fflush(stdout);
    return true;
}

bool Renderer::createModel(const engine::assets::ModelData& source, RenderModelId& id) {
    Impl& r = *impl;
    id = 0;
    if (!r.device.device || !r.modelTextureDescriptorPool)
        return fail("renderer is not ready for model upload");
    if (r.models.size() >= 64)
        return fail("model descriptor capacity reached");

    GpuModel model;
    if (!r.createModelResources(source, model)) {
        r.destroyModelResource(model);
        return false;
    }
    r.models.push_back(model);
    id = static_cast<RenderModelId>(r.models.size());
    return true;
}

uint32_t Renderer::validationErrorCount() const {
    return impl->validationErrors.load(std::memory_order_relaxed);
}

bool Renderer::draw(const RenderCamera& camera, std::span<const RenderObject> objects,
                    std::span<const RenderModelInstance> models, const RenderUi* ui) {
    Impl& r = *impl;
    if (SDL_GetWindowFlags(r.window) & SDL_WINDOW_MINIMIZED) {
        SDL_Delay(10);
        return true;
    }
    for (const RenderModelInstance& instance : models)
        if (instance.model == 0 || instance.model > r.models.size())
            return fail("invalid model instance");

    Frame& frame = r.frames[r.currentFrame];
    if (vkWaitForFences(r.device.device, 1, &frame.fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS)
        return fail("wait for frame fence");

    uint32_t uiVertexCount = 0;
    if (ui && !buildUiVertices(*ui, static_cast<UiVertex*>(frame.uiVertexMapped), uiVertexCount,
                               r.swapchain.extent.width, r.swapchain.extent.height))
        return fail("UI draw data exceeds its vertex buffer");

    uint32_t imageIndex = 0;
    VkResult result = vkAcquireNextImageKHR(r.device.device, r.swapchain.swapchain, UINT64_MAX,
                                            frame.available, VK_NULL_HANDLE, &imageIndex);
    if (result == VK_ERROR_OUT_OF_DATE_KHR)
        return r.recreateSwapchain();
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
        return fail("acquire swapchain image");
    const bool suboptimalAcquire = result == VK_SUBOPTIMAL_KHR;

    SwapchainImage& image = r.swapchainImages[imageIndex];
    std::memcpy(frame.cameraMapped, &camera, sizeof(camera));
    if (vkResetCommandPool(r.device.device, frame.commandPool, 0) != VK_SUCCESS)
        return fail("reset command pool");

    VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    if (vkBeginCommandBuffer(frame.commandBuffer, &beginInfo) != VK_SUCCESS)
        return fail("begin command buffer");

    VkImageMemoryBarrier2 shadowToDepth{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    shadowToDepth.srcStageMask = r.shadow.layout == VK_IMAGE_LAYOUT_UNDEFINED
        ? VK_PIPELINE_STAGE_2_NONE : VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    shadowToDepth.srcAccessMask = r.shadow.layout == VK_IMAGE_LAYOUT_UNDEFINED
        ? VK_ACCESS_2_NONE : VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    shadowToDepth.dstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                                VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    shadowToDepth.dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    shadowToDepth.oldLayout = r.shadow.layout;
    shadowToDepth.newLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    shadowToDepth.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    shadowToDepth.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    shadowToDepth.image = r.shadow.image;
    shadowToDepth.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    shadowToDepth.subresourceRange.levelCount = 1;
    shadowToDepth.subresourceRange.layerCount = 1;
    VkDependencyInfo shadowToDepthDependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    shadowToDepthDependency.imageMemoryBarrierCount = 1;
    shadowToDepthDependency.pImageMemoryBarriers = &shadowToDepth;
    vkCmdPipelineBarrier2(frame.commandBuffer, &shadowToDepthDependency);

    VkRenderingAttachmentInfo shadowDepthAttachment{
        VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO
    };
    shadowDepthAttachment.imageView = r.shadow.view;
    shadowDepthAttachment.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    shadowDepthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    shadowDepthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    shadowDepthAttachment.clearValue.depthStencil = {1.0f, 0};
    VkRenderingInfo shadowRendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
    shadowRendering.renderArea.extent = {SHADOW_MAP_SIZE, SHADOW_MAP_SIZE};
    shadowRendering.layerCount = 1;
    shadowRendering.pDepthAttachment = &shadowDepthAttachment;
    vkCmdBeginRendering(frame.commandBuffer, &shadowRendering);
    VkViewport shadowViewport{};
    shadowViewport.width = static_cast<float>(SHADOW_MAP_SIZE);
    shadowViewport.height = static_cast<float>(SHADOW_MAP_SIZE);
    shadowViewport.minDepth = 0.0f;
    shadowViewport.maxDepth = 1.0f;
    VkRect2D shadowScissor{};
    shadowScissor.extent = {SHADOW_MAP_SIZE, SHADOW_MAP_SIZE};
    vkCmdSetViewport(frame.commandBuffer, 0, 1, &shadowViewport);
    vkCmdSetScissor(frame.commandBuffer, 0, 1, &shadowScissor);
    vkCmdSetDepthBias(frame.commandBuffer, 1.25f, 0.0f, 1.75f);
    vkCmdBindPipeline(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                      r.shadowCubePipeline);
    vkCmdBindDescriptorSets(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            r.shadowPipelineLayout, 0, 1, &frame.cameraSet, 0, nullptr);
    for (const RenderObject& object : objects) {
        const ObjectPushConstants push{modelMatrix(object), object.color};
        vkCmdPushConstants(frame.commandBuffer, r.shadowPipelineLayout,
                           VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(push), &push);
        vkCmdDraw(frame.commandBuffer, 36, 1, 0, 0);
    }
    if (!models.empty()) {
        vkCmdBindPipeline(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                          r.shadowModelPipeline);
        for (const RenderModelInstance& instance : models) {
            const GpuModel& model = r.models[instance.model - 1];
            const RenderObject transform{instance.position, instance.size, instance.color};
            const ObjectPushConstants push{modelMatrix(transform), instance.color};
            vkCmdPushConstants(frame.commandBuffer, r.shadowPipelineLayout,
                               VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(push), &push);
            const VkDeviceSize offset = 0;
            vkCmdBindVertexBuffers(frame.commandBuffer, 0, 1, &model.vertexBuffer, &offset);
            vkCmdBindIndexBuffer(frame.commandBuffer, model.indexBuffer, 0, VK_INDEX_TYPE_UINT32);
            vkCmdDrawIndexed(frame.commandBuffer, model.indexCount, 1, 0, 0, 0);
        }
    }
    vkCmdEndRendering(frame.commandBuffer);

    VkImageMemoryBarrier2 shadowToSample{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    shadowToSample.srcStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
                                 VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    shadowToSample.srcAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    shadowToSample.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    shadowToSample.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    shadowToSample.oldLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    shadowToSample.newLayout = VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL;
    shadowToSample.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    shadowToSample.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    shadowToSample.image = r.shadow.image;
    shadowToSample.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    shadowToSample.subresourceRange.levelCount = 1;
    shadowToSample.subresourceRange.layerCount = 1;
    VkDependencyInfo shadowToSampleDependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    shadowToSampleDependency.imageMemoryBarrierCount = 1;
    shadowToSampleDependency.pImageMemoryBarriers = &shadowToSample;
    vkCmdPipelineBarrier2(frame.commandBuffer, &shadowToSampleDependency);
    r.shadow.layout = VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL;

    std::array<VkImageMemoryBarrier2, 2> barriers{};
    barriers[0].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    barriers[0].srcStageMask = VK_PIPELINE_STAGE_2_NONE;
    barriers[0].srcAccessMask = VK_ACCESS_2_NONE;
    barriers[0].dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    barriers[0].dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    barriers[0].oldLayout = image.layout;
    barriers[0].newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barriers[0].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barriers[0].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barriers[0].image = image.image;
    barriers[0].subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barriers[0].subresourceRange.levelCount = 1;
    barriers[0].subresourceRange.layerCount = 1;

    barriers[1].sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    barriers[1].srcStageMask = image.depth.layout == VK_IMAGE_LAYOUT_UNDEFINED
        ? VK_PIPELINE_STAGE_2_NONE
        : VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT |
          VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
    barriers[1].srcAccessMask = image.depth.layout == VK_IMAGE_LAYOUT_UNDEFINED
        ? VK_ACCESS_2_NONE
        : VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    barriers[1].dstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT;
    barriers[1].dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                                VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    barriers[1].oldLayout = image.depth.layout;
    barriers[1].newLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    barriers[1].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barriers[1].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barriers[1].image = image.depth.image;
    barriers[1].subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    barriers[1].subresourceRange.levelCount = 1;
    barriers[1].subresourceRange.layerCount = 1;
    VkDependencyInfo dependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    dependency.imageMemoryBarrierCount = static_cast<uint32_t>(barriers.size());
    dependency.pImageMemoryBarriers = barriers.data();
    vkCmdPipelineBarrier2(frame.commandBuffer, &dependency);
    image.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    image.depth.layout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;

    VkRenderingAttachmentInfo colorAttachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    colorAttachment.imageView = image.view;
    colorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.clearValue.color = {{0.035f, 0.045f, 0.055f, 1.0f}};

    VkRenderingAttachmentInfo depthAttachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    depthAttachment.imageView = image.depth.view;
    depthAttachment.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.clearValue.depthStencil = {1.0f, 0};

    VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
    rendering.renderArea.extent = r.swapchain.extent;
    rendering.layerCount = 1;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachments = &colorAttachment;
    rendering.pDepthAttachment = &depthAttachment;
    vkCmdBeginRendering(frame.commandBuffer, &rendering);

    VkViewport viewport{};
    viewport.width = static_cast<float>(r.swapchain.extent.width);
    viewport.height = static_cast<float>(r.swapchain.extent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    VkRect2D scissor{};
    scissor.extent = r.swapchain.extent;
    vkCmdSetViewport(frame.commandBuffer, 0, 1, &viewport);
    vkCmdSetScissor(frame.commandBuffer, 0, 1, &scissor);
    vkCmdBindPipeline(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, r.pipeline);
    vkCmdBindDescriptorSets(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, r.pipelineLayout,
                            0, 1, &frame.cameraSet, 0, nullptr);
    vkCmdBindDescriptorSets(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            r.pipelineLayout, 1, 1, &r.shadow.descriptorSet, 0, nullptr);
    for (const RenderObject& object : objects) {
        const ObjectPushConstants push{modelMatrix(object), object.color};
        vkCmdPushConstants(frame.commandBuffer, r.pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT,
                           0, sizeof(push), &push);
        vkCmdDraw(frame.commandBuffer, 36, 1, 0, 0);
    }
    if (!models.empty()) {
        vkCmdBindPipeline(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, r.modelPipeline);
        vkCmdBindDescriptorSets(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                r.modelPipelineLayout, 0, 1, &frame.cameraSet, 0, nullptr);
        vkCmdBindDescriptorSets(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                r.modelPipelineLayout, 2, 1, &r.shadow.descriptorSet, 0, nullptr);
        for (const RenderModelInstance& instance : models) {
            const GpuModel& model = r.models[instance.model - 1];
            const RenderObject transform{instance.position, instance.size, instance.color};
            const ObjectPushConstants push{modelMatrix(transform), instance.color};
            vkCmdPushConstants(frame.commandBuffer, r.modelPipelineLayout,
                               VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(push), &push);
            vkCmdBindDescriptorSets(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    r.modelPipelineLayout, 1, 1, &model.textureSet, 0, nullptr);
            const VkDeviceSize offset = 0;
            vkCmdBindVertexBuffers(frame.commandBuffer, 0, 1, &model.vertexBuffer, &offset);
            vkCmdBindIndexBuffer(frame.commandBuffer, model.indexBuffer, 0, VK_INDEX_TYPE_UINT32);
            vkCmdDrawIndexed(frame.commandBuffer, model.indexCount, 1, 0, 0, 0);
        }
    }
    if (ui && uiVertexCount > 0) {
        const VkDeviceSize offset = 0;
        const UiViewport viewportSize{
            static_cast<float>(r.swapchain.extent.width),
            static_cast<float>(r.swapchain.extent.height)
        };
        vkCmdBindPipeline(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, r.uiPipeline);
        vkCmdBindDescriptorSets(frame.commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                r.uiPipelineLayout, 0, 1, &r.uiDescriptorSet, 0, nullptr);
        vkCmdBindVertexBuffers(frame.commandBuffer, 0, 1, &frame.uiVertexBuffer, &offset);
        vkCmdPushConstants(frame.commandBuffer, r.uiPipelineLayout, VK_SHADER_STAGE_VERTEX_BIT,
                           0, sizeof(viewportSize), &viewportSize);
        vkCmdDraw(frame.commandBuffer, uiVertexCount, 1, 0, 0);
    }
    vkCmdEndRendering(frame.commandBuffer);

    VkImageMemoryBarrier2 presentBarrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    presentBarrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    presentBarrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    presentBarrier.dstStageMask = VK_PIPELINE_STAGE_2_NONE;
    presentBarrier.dstAccessMask = VK_ACCESS_2_NONE;
    presentBarrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    presentBarrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    presentBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    presentBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    presentBarrier.image = image.image;
    presentBarrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    presentBarrier.subresourceRange.levelCount = 1;
    presentBarrier.subresourceRange.layerCount = 1;
    VkDependencyInfo presentDependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    presentDependency.imageMemoryBarrierCount = 1;
    presentDependency.pImageMemoryBarriers = &presentBarrier;
    vkCmdPipelineBarrier2(frame.commandBuffer, &presentDependency);
    image.layout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    if (vkEndCommandBuffer(frame.commandBuffer) != VK_SUCCESS)
        return fail("end command buffer");

    VkSemaphoreSubmitInfo waitInfo{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
    waitInfo.semaphore = frame.available;
    waitInfo.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkCommandBufferSubmitInfo commandInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
    commandInfo.commandBuffer = frame.commandBuffer;
    VkSemaphoreSubmitInfo signalInfo{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO};
    signalInfo.semaphore = image.finished;
    signalInfo.stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    VkSubmitInfo2 submit{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
    submit.waitSemaphoreInfoCount = 1;
    submit.pWaitSemaphoreInfos = &waitInfo;
    submit.commandBufferInfoCount = 1;
    submit.pCommandBufferInfos = &commandInfo;
    submit.signalSemaphoreInfoCount = 1;
    submit.pSignalSemaphoreInfos = &signalInfo;
    if (vkResetFences(r.device.device, 1, &frame.fence) != VK_SUCCESS ||
        vkQueueSubmit2(r.queue, 1, &submit, frame.fence) != VK_SUCCESS)
        return fail("submit frame");

    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = 1;
    present.pWaitSemaphores = &image.finished;
    present.swapchainCount = 1;
    present.pSwapchains = &r.swapchain.swapchain;
    present.pImageIndices = &imageIndex;
    result = vkQueuePresentKHR(r.queue, &present);
    r.currentFrame = (r.currentFrame + 1) % FRAMES;
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || suboptimalAcquire)
        return r.recreateSwapchain();
    if (result != VK_SUCCESS)
        return fail("present");
    return true;
}

void Renderer::shutdown() {
    Impl& r = *impl;
    if (r.device.device) {
        vkDeviceWaitIdle(r.device.device);
        r.destroySwapchainObjects();
        if (r.swapchain.swapchain)
            vkb::destroy_swapchain(r.swapchain);
        r.destroyPipeline();
        r.destroyModelResources();
        r.destroyShadowTarget();
        r.destroyFrameData();
        r.destroyFontAtlas();
        vkb::destroy_device(r.device);
        r.swapchain = {};
        r.device = {};
    }
    if (r.instance.instance) {
        if (r.surface)
            vkb::destroy_surface(r.instance, r.surface);
        if (r.debugMessenger && r.destroyDebugMessenger)
            r.destroyDebugMessenger(r.instance.instance, r.debugMessenger, nullptr);
        r.debugMessenger = VK_NULL_HANDLE;
        r.destroyDebugMessenger = nullptr;
        vkb::destroy_instance(r.instance);
        r.surface = VK_NULL_HANDLE;
        r.instance = {};
    }
}
