#pragma once

#include <array>
#include <cmath>

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float scale) { return {a.x * scale, a.y * scale, a.z * scale}; }

inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline Vec3 normalize(Vec3 value) {
    const float length = std::sqrt(dot(value, value));
    return length > 0.0f ? value * (1.0f / length) : Vec3{};
}

using Mat4 = std::array<float, 16>;

inline Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 result{};
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            for (int i = 0; i < 4; ++i)
                result[column * 4 + row] += a[i * 4 + row] * b[column * 4 + i];
    return result;
}

inline Mat4 perspective(float verticalFov, float aspect, float nearPlane, float farPlane) {
    const float f = 1.0f / std::tan(verticalFov * 0.5f);
    Mat4 result{};
    result[0] = f / aspect;
    result[5] = -f;
    result[10] = farPlane / (nearPlane - farPlane);
    result[11] = -1.0f;
    result[14] = (farPlane * nearPlane) / (nearPlane - farPlane);
    return result;
}

inline Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up) {
    const Vec3 forward = normalize(target - eye);
    const Vec3 right = normalize(cross(forward, up));
    const Vec3 correctedUp = cross(right, forward);
    Mat4 result{};
    result[0] = right.x;
    result[1] = correctedUp.x;
    result[2] = -forward.x;
    result[4] = right.y;
    result[5] = correctedUp.y;
    result[6] = -forward.y;
    result[8] = right.z;
    result[9] = correctedUp.z;
    result[10] = -forward.z;
    result[12] = -dot(right, eye);
    result[13] = -dot(correctedUp, eye);
    result[14] = dot(forward, eye);
    result[15] = 1.0f;
    return result;
}
