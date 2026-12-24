#version 450

layout(set = 0, binding = 0) uniform sampler2D fontAtlas;

layout(location = 0) in vec2 texcoord;
layout(location = 1) in vec4 color;
layout(location = 2) in float textured;
layout(location = 0) out vec4 outColor;

void main() {
    float glyph = texture(fontAtlas, texcoord).r;
    outColor = vec4(color.rgb, color.a * mix(1.0, glyph, textured));
}
