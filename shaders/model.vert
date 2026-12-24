#version 450

layout(set = 0, binding = 0) uniform CameraData {
    mat4 viewProjection;
    mat4 lightViewProjection;
    vec4 lightPosition;
    vec4 lightDirection;
    vec4 cameraPosition;
    vec4 screenEffects;
    vec4 viewport;
} camera;

layout(push_constant) uniform ObjectData {
    mat4 model;
    vec4 color;
} objectData;

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 texcoord;

layout(location = 0) out vec2 outTexcoord;
layout(location = 1) out vec3 outNormal;
layout(location = 2) out vec3 outWorldPosition;
layout(location = 3) out vec4 outColor;

void main() {
    vec4 world = objectData.model * vec4(position, 1.0);
    gl_Position = camera.viewProjection * world;
    outTexcoord = texcoord;
    outNormal = normalize(transpose(inverse(mat3(objectData.model))) * normal);
    outWorldPosition = world.xyz;
    outColor = objectData.color;
}
