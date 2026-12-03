// 3D 벡터. 좌표계: x/y = 수평, z = 위쪽 (Source 엔진 계열과 같은 방식)
#pragma once

#include <cmath>

namespace movephys {

struct Vec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    constexpr Vec3() = default;
    constexpr Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}

    // 축 번호(0=x, 1=y, 2=z)로 접근: 충돌 처리에서 축을 순회할 때 사용
    double& operator[](int axis) { return axis == 0 ? x : (axis == 1 ? y : z); }
    double operator[](int axis) const { return axis == 0 ? x : (axis == 1 ? y : z); }

    constexpr Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }

    constexpr double dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    constexpr Vec3 cross(const Vec3& o) const {
        return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x};
    }
    double length() const { return std::sqrt(dot(*this)); }
    /// 수평 속도 (속도 표시와 마찰 계산에 사용)
    double length2D() const { return std::hypot(x, y); }

    Vec3 normalized() const {
        const double len = length();
        return len > 1e-9 ? *this * (1.0 / len) : Vec3{};
    }
};

inline Vec3 lerp(const Vec3& a, const Vec3& b, double t) { return a + (b - a) * t; }

/// 시선 방향(yaw, 라디안)의 수평 기준 벡터. yaw=0 이면 +x 를 본다.
struct YawBasis {
    Vec3 forward;
    Vec3 right;
};

inline YawBasis yawBasis(double yaw) {
    const double c = std::cos(yaw);
    const double s = std::sin(yaw);
    return {{c, s, 0.0}, {s, -c, 0.0}};
}

}  // namespace movephys
