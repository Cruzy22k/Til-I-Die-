#version 450

layout(set = 1, binding = 0) uniform sampler2D baseColorTexture;
layout(set = 0, binding = 0) uniform CameraData {
    mat4 viewProjection;
    mat4 lightViewProjection;
    vec4 lightPosition;
    vec4 lightDirection;
    vec4 cameraPosition;
    vec4 screenEffects;
    vec4 viewport;
} camera;
layout(set = 2, binding = 0) uniform sampler2D shadowMap;

layout(location = 0) in vec2 texcoord;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec3 worldPosition;
layout(location = 3) in vec4 color;
layout(location = 0) out vec4 outColor;

float hash(vec2 value) {
    return fract(sin(dot(value, vec2(12.9898, 78.233))) * 43758.5453);
}

float shadowAmount(vec3 surfaceNormal, vec3 lightDirection) {
    vec4 lightClip = camera.lightViewProjection * vec4(worldPosition, 1.0);
    vec3 projected = lightClip.xyz / lightClip.w;
    vec2 uv = projected.xy * 0.5 + 0.5;
    if (projected.z < 0.0 || projected.z > 1.0 ||
        any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))))
        return 0.0;

    float bias = max(0.0008 * (1.0 - dot(surfaceNormal, lightDirection)), 0.0002);
    vec2 texel = 1.0 / vec2(textureSize(shadowMap, 0));
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y) {
            float closest = texture(shadowMap, uv + vec2(x, y) * texel).r;
            shadow += projected.z - bias > closest ? 1.0 : 0.0;
        }
    return shadow / 9.0;
}

void main() {
    vec3 surfaceNormal = normalize(normal);
    vec3 toLight = camera.lightPosition.xyz - worldPosition;
    float distanceToLight = length(toLight);
    vec3 lightDirection = normalize(toLight);
    float cone = dot(normalize(camera.lightDirection.xyz), -lightDirection);
    float spot = smoothstep(0.78, 0.90, cone);
    float attenuation = 1.0 / (1.0 + 0.07 * distanceToLight + 0.02 * distanceToLight * distanceToLight);
    float diffuse = max(dot(surfaceNormal, lightDirection), 0.0);
    float shadow = shadowAmount(surfaceNormal, lightDirection);
    float lighting = 0.20 + spot * attenuation * diffuse * (1.0 - shadow) *
                     camera.lightPosition.w * 2.2;
    vec3 shadedColor = texture(baseColorTexture, texcoord).rgb * color.rgb * lighting;
    float darkness = clamp(camera.screenEffects.y, 0.0, 1.0);
    shadedColor *= 1.0 - darkness * 0.22;

    float fog = smoothstep(7.0, 20.0, length(worldPosition - camera.cameraPosition.xyz));
    fog *= 0.18 + darkness * 0.82;
    vec3 fogColor = mix(vec3(0.12, 0.14, 0.15), vec3(0.045, 0.055, 0.065), darkness);
    shadedColor = mix(shadedColor, fogColor, fog);

    float exposure = clamp(camera.screenEffects.x, 0.0, 1.0);
    float onset = smoothstep(0.30, 0.70, exposure);
    float critical = smoothstep(0.70, 1.0, exposure);
    float luminance = dot(shadedColor, vec3(0.299, 0.587, 0.114));
    shadedColor = mix(shadedColor, vec3(luminance),
                      clamp(onset * 0.45 + critical * 0.35, 0.0, 0.8));

    float coldness = clamp(camera.screenEffects.w, 0.0, 1.0);
    vec3 coldGrade = shadedColor * vec3(0.82, 0.93, 1.10) +
                     vec3(0.008, 0.018, 0.03);
    shadedColor = mix(shadedColor, coldGrade, coldness * 0.42);
    vec2 uv = gl_FragCoord.xy * camera.viewport.zw;
    float aspect = camera.viewport.x * camera.viewport.w;
    float vignette = smoothstep(0.35, 0.76, length((uv - 0.5) * vec2(aspect, 1.0)));
    shadedColor *= 1.0 - vignette * (onset * 0.12 + critical * 0.28 + coldness * 0.06);
    float grain = hash(gl_FragCoord.xy + camera.screenEffects.z * 37.0) - 0.5;
    shadedColor += grain * (onset * 0.025 + critical * 0.075);
    outColor = vec4(shadedColor, color.a);
}
