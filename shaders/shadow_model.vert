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

void main() {
    gl_Position = camera.lightViewProjection * objectData.model * vec4(position, 1.0);
}
