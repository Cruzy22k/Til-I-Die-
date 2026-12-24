#version 450

layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texcoord;
layout(location = 2) in vec4 color;
layout(location = 3) in float textured;

layout(push_constant) uniform Viewport {
    vec2 size;
} viewport;

layout(location = 0) out vec2 outTexcoord;
layout(location = 1) out vec4 outColor;
layout(location = 2) out float outTextured;

void main() {
    vec2 ndc = (position / viewport.size) * 2.0 - 1.0;
    gl_Position = vec4(ndc, 0.0, 1.0);
    outTexcoord = texcoord;
    outColor = color;
    outTextured = textured;
}
