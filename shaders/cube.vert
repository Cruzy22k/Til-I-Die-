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

layout(location = 0) out vec3 worldPosition;
layout(location = 1) out vec3 worldNormal;
layout(location = 2) out vec4 color;

const vec3 vertices[36] = vec3[](
    vec3(-0.5, -0.5,  0.5), vec3( 0.5, -0.5,  0.5), vec3( 0.5,  0.5,  0.5),
    vec3(-0.5, -0.5,  0.5), vec3( 0.5,  0.5,  0.5), vec3(-0.5,  0.5,  0.5),
    vec3( 0.5, -0.5, -0.5), vec3(-0.5, -0.5, -0.5), vec3(-0.5,  0.5, -0.5),
    vec3( 0.5, -0.5, -0.5), vec3(-0.5,  0.5, -0.5), vec3( 0.5,  0.5, -0.5),
    vec3(-0.5, -0.5, -0.5), vec3(-0.5, -0.5,  0.5), vec3(-0.5,  0.5,  0.5),
    vec3(-0.5, -0.5, -0.5), vec3(-0.5,  0.5,  0.5), vec3(-0.5,  0.5, -0.5),
    vec3( 0.5, -0.5,  0.5), vec3( 0.5, -0.5, -0.5), vec3( 0.5,  0.5, -0.5),
    vec3( 0.5, -0.5,  0.5), vec3( 0.5,  0.5, -0.5), vec3( 0.5,  0.5,  0.5),
    vec3(-0.5,  0.5,  0.5), vec3( 0.5,  0.5,  0.5), vec3( 0.5,  0.5, -0.5),
    vec3(-0.5,  0.5,  0.5), vec3( 0.5,  0.5, -0.5), vec3(-0.5,  0.5, -0.5),
    vec3(-0.5, -0.5, -0.5), vec3( 0.5, -0.5, -0.5), vec3( 0.5, -0.5,  0.5),
    vec3(-0.5, -0.5, -0.5), vec3( 0.5, -0.5,  0.5), vec3(-0.5, -0.5,  0.5)
);

void main() {
    vec3 localPosition = vertices[gl_VertexIndex];
    vec3 localNormal = gl_VertexIndex < 6 ? vec3(0, 0, 1) :
                       gl_VertexIndex < 12 ? vec3(0, 0, -1) :
                       gl_VertexIndex < 18 ? vec3(-1, 0, 0) :
                       gl_VertexIndex < 24 ? vec3(1, 0, 0) :
                       gl_VertexIndex < 30 ? vec3(0, 1, 0) : vec3(0, -1, 0);
    vec4 world = objectData.model * vec4(localPosition, 1.0);
    gl_Position = camera.viewProjection * world;
    worldPosition = world.xyz;
    worldNormal = normalize(transpose(inverse(mat3(objectData.model))) * localNormal);
    color = objectData.color;
}
