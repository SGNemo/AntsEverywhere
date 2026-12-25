// Nachbildung der Teile von Unity.Mathematics, die die Simulation braucht – Bit für Bit gleich gerechnet.
// Quelle der Formeln: Unity.Mathematics (Rev f53664de), z. B. math.sin(float) = (float)System.Math.Sin(x)
// (also in double gerechnet), math.round = Banker's Rounding, Random = xorshift32, hash = csum(v * Primzahlen).
//
// Regeln (siehe SimCore/PORTING.md):
//  - Vektor-Vergleiche (==, !=, <, ...) liefern bool2/3/4 wie in C#; für if() math::any/all benutzen.
//  - Kein FMA, kein -ffast-math: sonst weichen die Ergebnisse vom C#-ColonyLab ab.
//  - Den Bezeichner PI nicht verwenden (Unreal definiert PI als Makro): math::PI_F.
#pragma once
#include <cstdint>
#include <cmath>
#include <cstring>

namespace AntSim
{
    typedef uint32_t uint;
    typedef unsigned char byte;
    typedef uint64_t ulong;
    typedef uint16_t ushort; // unter Linux bringt ihn schon die Systembibliothek mit, unter Windows nicht

    inline uint  f2u(float f) { uint u; std::memcpy(&u, &f, 4); return u; }
    inline float u2f(uint u) { float f; std::memcpy(&f, &u, 4); return f; }

    struct bool2 { bool x = false, y = false; bool2() = default; bool2(bool a, bool b) : x(a), y(b) {} explicit bool2(bool v) : x(v), y(v) {} };
    struct bool3 { bool x = false, y = false, z = false; bool3() = default; bool3(bool a, bool b, bool c) : x(a), y(b), z(c) {} explicit bool3(bool v) : x(v), y(v), z(v) {} };
    struct bool4 { bool x = false, y = false, z = false, w = false; bool4() = default; bool4(bool a, bool b, bool c, bool d) : x(a), y(b), z(c), w(d) {} explicit bool4(bool v) : x(v), y(v), z(v), w(v) {} };
    inline bool3 operator!(bool3 a) { return bool3(!a.x, !a.y, !a.z); }
    inline bool3 operator&(bool3 a, bool3 b) { return bool3(a.x & b.x, a.y & b.y, a.z & b.z); }
    inline bool3 operator|(bool3 a, bool3 b) { return bool3(a.x | b.x, a.y | b.y, a.z | b.z); }
    inline bool2 operator!(bool2 a) { return bool2(!a.x, !a.y); }
    inline bool2 operator&(bool2 a, bool2 b) { return bool2(a.x & b.x, a.y & b.y); }
    inline bool2 operator|(bool2 a, bool2 b) { return bool2(a.x | b.x, a.y | b.y); }

    struct int2; struct int3; struct int4; struct uint2; struct uint3; struct uint4; struct float2; struct float3; struct float4;

    // ---------------------------------------------------------------- Vektoren
    // Makros erzeugen die komponentenweisen Operatoren (wie Unitys *.gen.cs).
#define AS_V2_OPS(T, S) \
    inline T operator+(T a, T b) { return T(a.x + b.x, a.y + b.y); } \
    inline T operator-(T a, T b) { return T(a.x - b.x, a.y - b.y); } \
    inline T operator*(T a, T b) { return T(a.x * b.x, a.y * b.y); } \
    inline T operator/(T a, T b) { return T(a.x / b.x, a.y / b.y); } \
    inline T operator+(T a, S b) { return T(a.x + b, a.y + b); } \
    inline T operator-(T a, S b) { return T(a.x - b, a.y - b); } \
    inline T operator*(T a, S b) { return T(a.x * b, a.y * b); } \
    inline T operator/(T a, S b) { return T(a.x / b, a.y / b); } \
    inline T operator+(S a, T b) { return T(a + b.x, a + b.y); } \
    inline T operator-(S a, T b) { return T(a - b.x, a - b.y); } \
    inline T operator*(S a, T b) { return T(a * b.x, a * b.y); } \
    inline T operator/(S a, T b) { return T(a / b.x, a / b.y); } \
    inline T& operator+=(T& a, T b) { a = a + b; return a; } \
    inline T& operator-=(T& a, T b) { a = a - b; return a; } \
    inline T& operator*=(T& a, T b) { a = a * b; return a; } \
    inline T& operator/=(T& a, T b) { a = a / b; return a; } \
    inline T& operator+=(T& a, S b) { a = a + b; return a; } \
    inline T& operator-=(T& a, S b) { a = a - b; return a; } \
    inline T& operator*=(T& a, S b) { a = a * b; return a; } \
    inline T& operator/=(T& a, S b) { a = a / b; return a; } \
    inline bool2 operator==(T a, T b) { return bool2(a.x == b.x, a.y == b.y); } \
    inline bool2 operator!=(T a, T b) { return bool2(a.x != b.x, a.y != b.y); } \
    inline bool2 operator<(T a, T b) { return bool2(a.x < b.x, a.y < b.y); } \
    inline bool2 operator>(T a, T b) { return bool2(a.x > b.x, a.y > b.y); } \
    inline bool2 operator<=(T a, T b) { return bool2(a.x <= b.x, a.y <= b.y); } \
    inline bool2 operator>=(T a, T b) { return bool2(a.x >= b.x, a.y >= b.y); } \
    inline bool2 operator<(T a, S b) { return bool2(a.x < b, a.y < b); } \
    inline bool2 operator>(T a, S b) { return bool2(a.x > b, a.y > b); } \
    inline bool2 operator<=(T a, S b) { return bool2(a.x <= b, a.y <= b); } \
    inline bool2 operator>=(T a, S b) { return bool2(a.x >= b, a.y >= b); } \
    inline bool2 operator==(T a, S b) { return bool2(a.x == b, a.y == b); } \
    inline bool2 operator!=(T a, S b) { return bool2(a.x != b, a.y != b); }

#define AS_V3_OPS(T, S) \
    inline T operator+(T a, T b) { return T(a.x + b.x, a.y + b.y, a.z + b.z); } \
    inline T operator-(T a, T b) { return T(a.x - b.x, a.y - b.y, a.z - b.z); } \
    inline T operator*(T a, T b) { return T(a.x * b.x, a.y * b.y, a.z * b.z); } \
    inline T operator/(T a, T b) { return T(a.x / b.x, a.y / b.y, a.z / b.z); } \
    inline T operator+(T a, S b) { return T(a.x + b, a.y + b, a.z + b); } \
    inline T operator-(T a, S b) { return T(a.x - b, a.y - b, a.z - b); } \
    inline T operator*(T a, S b) { return T(a.x * b, a.y * b, a.z * b); } \
    inline T operator/(T a, S b) { return T(a.x / b, a.y / b, a.z / b); } \
    inline T operator+(S a, T b) { return T(a + b.x, a + b.y, a + b.z); } \
    inline T operator-(S a, T b) { return T(a - b.x, a - b.y, a - b.z); } \
    inline T operator*(S a, T b) { return T(a * b.x, a * b.y, a * b.z); } \
    inline T operator/(S a, T b) { return T(a / b.x, a / b.y, a / b.z); } \
    inline T& operator+=(T& a, T b) { a = a + b; return a; } \
    inline T& operator-=(T& a, T b) { a = a - b; return a; } \
    inline T& operator*=(T& a, T b) { a = a * b; return a; } \
    inline T& operator/=(T& a, T b) { a = a / b; return a; } \
    inline T& operator+=(T& a, S b) { a = a + b; return a; } \
    inline T& operator-=(T& a, S b) { a = a - b; return a; } \
    inline T& operator*=(T& a, S b) { a = a * b; return a; } \
    inline T& operator/=(T& a, S b) { a = a / b; return a; } \
    inline bool3 operator==(T a, T b) { return bool3(a.x == b.x, a.y == b.y, a.z == b.z); } \
    inline bool3 operator!=(T a, T b) { return bool3(a.x != b.x, a.y != b.y, a.z != b.z); } \
    inline bool3 operator<(T a, T b) { return bool3(a.x < b.x, a.y < b.y, a.z < b.z); } \
    inline bool3 operator>(T a, T b) { return bool3(a.x > b.x, a.y > b.y, a.z > b.z); } \
    inline bool3 operator<=(T a, T b) { return bool3(a.x <= b.x, a.y <= b.y, a.z <= b.z); } \
    inline bool3 operator>=(T a, T b) { return bool3(a.x >= b.x, a.y >= b.y, a.z >= b.z); } \
    inline bool3 operator<(T a, S b) { return bool3(a.x < b, a.y < b, a.z < b); } \
    inline bool3 operator>(T a, S b) { return bool3(a.x > b, a.y > b, a.z > b); } \
    inline bool3 operator<=(T a, S b) { return bool3(a.x <= b, a.y <= b, a.z <= b); } \
    inline bool3 operator>=(T a, S b) { return bool3(a.x >= b, a.y >= b, a.z >= b); } \
    inline bool3 operator==(T a, S b) { return bool3(a.x == b, a.y == b, a.z == b); } \
    inline bool3 operator!=(T a, S b) { return bool3(a.x != b, a.y != b, a.z != b); }

#define AS_V4_OPS(T, S) \
    inline T operator+(T a, T b) { return T(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w); } \
    inline T operator-(T a, T b) { return T(a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w); } \
    inline T operator*(T a, T b) { return T(a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w); } \
    inline T operator/(T a, T b) { return T(a.x / b.x, a.y / b.y, a.z / b.z, a.w / b.w); } \
    inline T operator+(T a, S b) { return T(a.x + b, a.y + b, a.z + b, a.w + b); } \
    inline T operator-(T a, S b) { return T(a.x - b, a.y - b, a.z - b, a.w - b); } \
    inline T operator*(T a, S b) { return T(a.x * b, a.y * b, a.z * b, a.w * b); } \
    inline T operator/(T a, S b) { return T(a.x / b, a.y / b, a.z / b, a.w / b); } \
    inline T operator+(S a, T b) { return T(a + b.x, a + b.y, a + b.z, a + b.w); } \
    inline T operator-(S a, T b) { return T(a - b.x, a - b.y, a - b.z, a - b.w); } \
    inline T operator*(S a, T b) { return T(a * b.x, a * b.y, a * b.z, a * b.w); } \
    inline T operator/(S a, T b) { return T(a / b.x, a / b.y, a / b.z, a / b.w); } \
    inline T& operator+=(T& a, T b) { a = a + b; return a; } \
    inline T& operator-=(T& a, T b) { a = a - b; return a; } \
    inline T& operator*=(T& a, T b) { a = a * b; return a; } \
    inline T& operator/=(T& a, T b) { a = a / b; return a; } \
    inline T& operator+=(T& a, S b) { a = a + b; return a; } \
    inline T& operator-=(T& a, S b) { a = a - b; return a; } \
    inline T& operator*=(T& a, S b) { a = a * b; return a; } \
    inline T& operator/=(T& a, S b) { a = a / b; return a; } \
    inline bool4 operator==(T a, T b) { return bool4(a.x == b.x, a.y == b.y, a.z == b.z, a.w == b.w); } \
    inline bool4 operator!=(T a, T b) { return bool4(a.x != b.x, a.y != b.y, a.z != b.z, a.w != b.w); } \
    inline bool4 operator<(T a, T b) { return bool4(a.x < b.x, a.y < b.y, a.z < b.z, a.w < b.w); } \
    inline bool4 operator>(T a, T b) { return bool4(a.x > b.x, a.y > b.y, a.z > b.z, a.w > b.w); } \
    inline bool4 operator<(T a, S b) { return bool4(a.x < b, a.y < b, a.z < b, a.w < b); } \
    inline bool4 operator>(T a, S b) { return bool4(a.x > b, a.y > b, a.z > b, a.w > b); }

    struct float2
    {
        float x = 0, y = 0;
        float2() = default;
        float2(float a, float b) : x(a), y(b) {}
        explicit float2(float v) : x(v), y(v) {}
        float& operator[](int i) { return (&x)[i]; }
        float operator[](int i) const { return (&x)[i]; }
        float2 yx() const { return float2(y, x); }
        static float2 zero() { return float2(); }
    };
    inline float2 operator-(float2 a) { return float2(-a.x, -a.y); }
    AS_V2_OPS(float2, float)

    struct int2
    {
        int x = 0, y = 0;
        int2() = default;
        int2(int a, int b) : x(a), y(b) {}
        explicit int2(int v) : x(v), y(v) {}
        explicit int2(float2 v) : x((int)v.x), y((int)v.y) {}
        int& operator[](int i) { return (&x)[i]; }
        int operator[](int i) const { return (&x)[i]; }
        operator float2() const { return float2((float)x, (float)y); }
    };
    inline int2 operator-(int2 a) { return int2(-a.x, -a.y); }
    AS_V2_OPS(int2, int)

    struct uint2
    {
        uint x = 0, y = 0;
        uint2() = default;
        uint2(uint a, uint b) : x(a), y(b) {}
        explicit uint2(uint v) : x(v), y(v) {}
        uint& operator[](int i) { return (&x)[i]; }
        uint operator[](int i) const { return (&x)[i]; }
    };
    AS_V2_OPS(uint2, uint)
    inline uint2 operator>>(uint2 a, int s) { return uint2(a.x >> (s & 31), a.y >> (s & 31)); }
    inline uint2 operator|(uint a, uint2 b) { return uint2(a | b.x, a | b.y); }

    struct float3
    {
        float x = 0, y = 0, z = 0;
        float3() = default;
        float3(float a, float b, float c) : x(a), y(b), z(c) {}
        explicit float3(float v) : x(v), y(v), z(v) {}
        float3(float2 xy, float c) : x(xy.x), y(xy.y), z(c) {}
        float3(float a, float2 yz) : x(a), y(yz.x), z(yz.y) {}
        float& operator[](int i) { return (&x)[i]; }
        float operator[](int i) const { return (&x)[i]; }
        float2 xy() const { return float2(x, y); }
        float2 xz() const { return float2(x, z); }
        float2 zx() const { return float2(z, x); }
        float2 zy() const { return float2(z, y); }
        float2 yz() const { return float2(y, z); }
        float3 yzx() const { return float3(y, z, x); }
        float3 zxy() const { return float3(z, x, y); }
        float3 xzy() const { return float3(x, z, y); }
        static float3 zero() { return float3(); }
    };
    inline float3 operator-(float3 a) { return float3(-a.x, -a.y, -a.z); }
    AS_V3_OPS(float3, float)

    struct int3
    {
        int x = 0, y = 0, z = 0;
        int3() = default;
        int3(int a, int b, int c) : x(a), y(b), z(c) {}
        explicit int3(int v) : x(v), y(v), z(v) {}
        explicit int3(float3 v) : x((int)v.x), y((int)v.y), z((int)v.z) {}
        int& operator[](int i) { return (&x)[i]; }
        int operator[](int i) const { return (&x)[i]; }
        operator float3() const { return float3((float)x, (float)y, (float)z); } // C#: implizit int3 -> float3
        int2 xz() const { return int2(x, z); }
        int2 xy() const { return int2(x, y); }
        int2 zy() const { return int2(z, y); }
        static int3 zero() { return int3(); }
    };
    inline int3 operator-(int3 a) { return int3(-a.x, -a.y, -a.z); }
    AS_V3_OPS(int3, int)
    inline int3 operator%(int3 a, int3 b) { return int3(a.x % b.x, a.y % b.y, a.z % b.z); }
    inline int3 operator%(int3 a, int b) { return int3(a.x % b, a.y % b, a.z % b); }
    // gemischt int3 (+) float: in C# wird int3 implizit zu float3
    inline float3 operator+(int3 a, float b) { return float3(a) + b; }
    inline float3 operator-(int3 a, float b) { return float3(a) - b; }
    inline float3 operator*(int3 a, float b) { return float3(a) * b; }
    inline float3 operator/(int3 a, float b) { return float3(a) / b; }
    inline float3 operator+(float a, int3 b) { return a + float3(b); }
    inline float3 operator-(float a, int3 b) { return a - float3(b); }
    inline float3 operator*(float a, int3 b) { return a * float3(b); }
    inline float3 operator+(int3 a, float3 b) { return float3(a) + b; }
    inline float3 operator-(int3 a, float3 b) { return float3(a) - b; }
    inline float3 operator*(int3 a, float3 b) { return float3(a) * b; }
    inline float3 operator+(float3 a, int3 b) { return a + float3(b); }
    inline float3 operator-(float3 a, int3 b) { return a - float3(b); }
    inline float3 operator*(float3 a, int3 b) { return a * float3(b); }

    struct uint3
    {
        uint x = 0, y = 0, z = 0;
        uint3() = default;
        uint3(uint a, uint b, uint c) : x(a), y(b), z(c) {}
        explicit uint3(uint v) : x(v), y(v), z(v) {}
        uint& operator[](int i) { return (&x)[i]; }
        uint operator[](int i) const { return (&x)[i]; }
    };
    AS_V3_OPS(uint3, uint)

    struct float4
    {
        float x = 0, y = 0, z = 0, w = 0;
        float4() = default;
        float4(float a, float b, float c, float d) : x(a), y(b), z(c), w(d) {}
        explicit float4(float v) : x(v), y(v), z(v), w(v) {}
        float4(float3 xyz, float d) : x(xyz.x), y(xyz.y), z(xyz.z), w(d) {}
        float4(float2 xy, float2 zw) : x(xy.x), y(xy.y), z(zw.x), w(zw.y) {}
        float& operator[](int i) { return (&x)[i]; }
        float operator[](int i) const { return (&x)[i]; }
        float3 xyz() const { return float3(x, y, z); }
        void set_xyz(float3 v) { x = v.x; y = v.y; z = v.z; } // C#: v.xyz = ...
        float2 xy() const { return float2(x, y); }
        float2 xz() const { return float2(x, z); }
        float2 zw() const { return float2(z, w); }
        float4 xyxy() const { return float4(x, y, x, y); }
        float4 xzxz() const { return float4(x, z, x, z); }
        float4 yyww() const { return float4(y, y, w, w); }
        static float4 zero() { return float4(); }
    };
    inline float4 operator-(float4 a) { return float4(-a.x, -a.y, -a.z, -a.w); }
    AS_V4_OPS(float4, float)

    struct int4
    {
        int x = 0, y = 0, z = 0, w = 0;
        int4() = default;
        int4(int a, int b, int c, int d) : x(a), y(b), z(c), w(d) {}
        explicit int4(int v) : x(v), y(v), z(v), w(v) {}
        int4(int3 xyz, int d) : x(xyz.x), y(xyz.y), z(xyz.z), w(d) {}
        int& operator[](int i) { return (&x)[i]; }
        int operator[](int i) const { return (&x)[i]; }
        int3 xyz() const { return int3(x, y, z); }
    };
    AS_V4_OPS(int4, int)

    struct uint4
    {
        uint x = 0, y = 0, z = 0, w = 0;
        uint4() = default;
        uint4(uint a, uint b, uint c, uint d) : x(a), y(b), z(c), w(d) {}
        uint& operator[](int i) { return (&x)[i]; }
        uint operator[](int i) const { return (&x)[i]; }
    };
    AS_V4_OPS(uint4, uint)

    struct float4x2 { float4 c0, c1; };
    struct int4x2 { int4 c0, c1; };

#undef AS_V2_OPS
#undef AS_V3_OPS
#undef AS_V4_OPS

    // ---------------------------------------------------------------- math (wie Unity.Mathematics.math)
    namespace math
    {
        constexpr double PI_DBL = 3.14159265358979323846;
        constexpr float PI_F = (float)PI_DBL;          // C#: math.PI
        constexpr float FLT_MIN_NORMAL = 1.175494351e-38F;
        constexpr float FLOAT_MAX = 3.40282347e+38F;    // C#: float.MaxValue
        constexpr int INT_MAX_ = 2147483647;            // C#: int.MaxValue
        constexpr int INT_MIN_ = (-2147483647 - 1);     // C#: int.MinValue

        inline uint asuint(float x) { return f2u(x); }
        inline uint asuint(int x) { return (uint)x; }
        inline float asfloat(uint x) { return u2f(x); }
        inline uint2 asuint(int2 v) { return uint2((uint)v.x, (uint)v.y); }
        inline uint3 asuint(int3 v) { return uint3((uint)v.x, (uint)v.y, (uint)v.z); }
        inline uint4 asuint(int4 v) { return uint4((uint)v.x, (uint)v.y, (uint)v.z, (uint)v.w); }
        inline uint2 asuint(float2 v) { return uint2(f2u(v.x), f2u(v.y)); }
        inline uint3 asuint(float3 v) { return uint3(f2u(v.x), f2u(v.y), f2u(v.z)); }
        inline uint4 asuint(float4 v) { return uint4(f2u(v.x), f2u(v.y), f2u(v.z), f2u(v.w)); }
        inline float2 asfloat(uint2 v) { return float2(u2f(v.x), u2f(v.y)); }

        inline bool isnan(float x) { return (f2u(x) & 0x7FFFFFFFu) > 0x7F800000u; }

        inline int min(int x, int y) { return x < y ? x : y; }
        inline int max(int x, int y) { return x > y ? x : y; }
        inline uint min(uint x, uint y) { return x < y ? x : y; }
        inline uint max(uint x, uint y) { return x > y ? x : y; }
        inline int64_t min(int64_t x, int64_t y) { return x < y ? x : y; }   // math.min(long, long)
        inline int64_t max(int64_t x, int64_t y) { return x > y ? x : y; }
        inline float min(float x, float y) { return isnan(y) || x < y ? x : y; }
        inline float max(float x, float y) { return isnan(y) || x > y ? x : y; }
        inline double min(double x, double y) { return std::isnan(y) || x < y ? x : y; }
        inline double max(double x, double y) { return std::isnan(y) || x > y ? x : y; }
        inline float2 min(float2 a, float2 b) { return float2(min(a.x, b.x), min(a.y, b.y)); }
        inline float2 max(float2 a, float2 b) { return float2(max(a.x, b.x), max(a.y, b.y)); }
        inline float3 min(float3 a, float3 b) { return float3(min(a.x, b.x), min(a.y, b.y), min(a.z, b.z)); }
        inline float3 max(float3 a, float3 b) { return float3(max(a.x, b.x), max(a.y, b.y), max(a.z, b.z)); }
        inline float4 min(float4 a, float4 b) { return float4(min(a.x, b.x), min(a.y, b.y), min(a.z, b.z), min(a.w, b.w)); }
        inline float4 max(float4 a, float4 b) { return float4(max(a.x, b.x), max(a.y, b.y), max(a.z, b.z), max(a.w, b.w)); }
        inline int2 min(int2 a, int2 b) { return int2(min(a.x, b.x), min(a.y, b.y)); }
        inline int2 max(int2 a, int2 b) { return int2(max(a.x, b.x), max(a.y, b.y)); }
        inline int3 min(int3 a, int3 b) { return int3(min(a.x, b.x), min(a.y, b.y), min(a.z, b.z)); }
        inline int3 max(int3 a, int3 b) { return int3(max(a.x, b.x), max(a.y, b.y), max(a.z, b.z)); }

        inline float clamp(float v, float lo, float hi) { return max(lo, min(hi, v)); }
        inline int clamp(int v, int lo, int hi) { return max(lo, min(hi, v)); }
        inline float2 clamp(float2 v, float2 lo, float2 hi) { return max(lo, min(hi, v)); }
        inline float3 clamp(float3 v, float3 lo, float3 hi) { return max(lo, min(hi, v)); }
        inline int3 clamp(int3 v, int3 lo, int3 hi) { return max(lo, min(hi, v)); }
        inline float saturate(float x) { return clamp(x, 0.0f, 1.0f); }
        inline float2 saturate(float2 x) { return clamp(x, float2(0.0f), float2(1.0f)); }
        inline float3 saturate(float3 x) { return clamp(x, float3(0.0f), float3(1.0f)); }

        inline float abs(float x) { return u2f(f2u(x) & 0x7FFFFFFFu); }
        inline int abs(int x) { return x < 0 ? -x : x; } // Unity: max(-x, x); gleich bis auf int.MinValue
        inline float2 abs(float2 v) { return float2(abs(v.x), abs(v.y)); }
        inline float3 abs(float3 v) { return float3(abs(v.x), abs(v.y), abs(v.z)); }
        inline float4 abs(float4 v) { return float4(abs(v.x), abs(v.y), abs(v.z), abs(v.w)); }
        inline int3 abs(int3 v) { return int3(abs(v.x), abs(v.y), abs(v.z)); }

        // Transzendente Funktionen: Unity rechnet über System.Math in double und rundet auf float.
        inline float sin(float x) { return (float)std::sin((double)x); }
        inline float cos(float x) { return (float)std::cos((double)x); }
        inline float tan(float x) { return (float)std::tan((double)x); }
        inline float asin(float x) { return (float)std::asin((double)x); }
        inline float acos(float x) { return (float)std::acos((double)x); }
        inline float atan(float x) { return (float)std::atan((double)x); }
        inline float atan2(float y, float x) { return (float)std::atan2((double)y, (double)x); }
        inline float exp(float x) { return (float)std::exp((double)x); }
        inline float log(float x) { return (float)std::log((double)x); }
        inline float pow(float x, float y) { return (float)std::pow((double)x, (double)y); }
        inline float sqrt(float x) { return (float)std::sqrt((double)x); }
        inline float rsqrt(float x) { return 1.0f / sqrt(x); }
        inline float floor(float x) { return (float)std::floor((double)x); }
        inline float ceil(float x) { return (float)std::ceil((double)x); }
        inline float round(float x) { return (float)std::nearbyint((double)x); } // Banker's Rounding wie System.Math.Round
        inline float frac(float x) { return x - floor(x); }
        inline void sincos(float x, float& s, float& c) { s = sin(x); c = cos(x); }
        inline float2 sin(float2 v) { return float2(sin(v.x), sin(v.y)); }
        inline float2 cos(float2 v) { return float2(cos(v.x), cos(v.y)); }
        inline float3 sin(float3 v) { return float3(sin(v.x), sin(v.y), sin(v.z)); }
        inline float3 cos(float3 v) { return float3(cos(v.x), cos(v.y), cos(v.z)); }
        inline float2 floor(float2 v) { return float2(floor(v.x), floor(v.y)); }
        inline float3 floor(float3 v) { return float3(floor(v.x), floor(v.y), floor(v.z)); }
        inline float4 floor(float4 v) { return float4(floor(v.x), floor(v.y), floor(v.z), floor(v.w)); }
        inline float3 ceil(float3 v) { return float3(ceil(v.x), ceil(v.y), ceil(v.z)); }
        inline float2 round(float2 v) { return float2(round(v.x), round(v.y)); }
        inline float3 round(float3 v) { return float3(round(v.x), round(v.y), round(v.z)); }
        inline float2 frac(float2 v) { return v - floor(v); }
        inline float3 frac(float3 v) { return v - floor(v); }
        inline float4 frac(float4 v) { return v - floor(v); }
        inline float3 sqrt(float3 v) { return float3(sqrt(v.x), sqrt(v.y), sqrt(v.z)); }
        inline float3 exp(float3 v) { return float3(exp(v.x), exp(v.y), exp(v.z)); }
        inline float3 pow(float3 a, float3 b) { return float3(pow(a.x, b.x), pow(a.y, b.y), pow(a.z, b.z)); }

        inline float sign(float x) { return (x > 0.0f ? 1.0f : 0.0f) - (x < 0.0f ? 1.0f : 0.0f); }
        inline float step(float y, float x) { return x >= y ? 1.0f : 0.0f; }
        inline float lerp(float a, float b, float t) { return a + t * (b - a); }
        inline float2 lerp(float2 a, float2 b, float t) { return a + t * (b - a); }
        inline float3 lerp(float3 a, float3 b, float t) { return a + t * (b - a); }
        inline float4 lerp(float4 a, float4 b, float t) { return a + t * (b - a); }
        inline float3 lerp(float3 a, float3 b, float3 t) { return a + t * (b - a); }
        inline float unlerp(float a, float b, float x) { return (x - a) / (b - a); }
        inline float remap(float a, float b, float c, float d, float x) { return lerp(c, d, unlerp(a, b, x)); }
        inline float smoothstep(float a, float b, float x)
        {
            float t = saturate((x - a) / (b - a));
            return t * t * (3.0f - (2.0f * t));
        }
        inline float select(float a, float b, bool c) { return c ? b : a; }
        inline int select(int a, int b, bool c) { return c ? b : a; }
        inline float3 select(float3 a, float3 b, bool c) { return c ? b : a; }
        inline float2 select(float2 a, float2 b, bool c) { return c ? b : a; }

        inline float dot(float2 a, float2 b) { return a.x * b.x + a.y * b.y; }
        inline float dot(float3 a, float3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
        inline float dot(float4 a, float4 b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
        inline int dot(int3 a, int3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
        inline float3 cross(float3 x, float3 y) { return (x * y.yzx() - x.yzx() * y).yzx(); }
        inline float lengthsq(float2 v) { return dot(v, v); }
        inline float lengthsq(float3 v) { return dot(v, v); }
        inline float length(float2 v) { return sqrt(dot(v, v)); }
        inline float length(float3 v) { return sqrt(dot(v, v)); }
        inline float length(float x) { return abs(x); }
        inline float distance(float2 a, float2 b) { return length(b - a); }
        inline float distance(float3 a, float3 b) { return length(b - a); }
        inline float distancesq(float2 a, float2 b) { return lengthsq(b - a); }
        inline float distancesq(float3 a, float3 b) { return lengthsq(b - a); }
        inline float2 normalize(float2 v) { return rsqrt(dot(v, v)) * v; }
        inline float3 normalize(float3 v) { return rsqrt(dot(v, v)) * v; }
        inline float2 normalizesafe(float2 x, float2 def = float2())
        {
            float len = dot(x, x);
            return select(def, x * rsqrt(len), len > FLT_MIN_NORMAL);
        }
        inline float3 normalizesafe(float3 x, float3 def = float3())
        {
            float len = dot(x, x);
            return select(def, x * rsqrt(len), len > FLT_MIN_NORMAL);
        }

        inline float cmax(float3 v) { return max(max(v.x, v.y), v.z); }
        inline float cmin(float3 v) { return min(min(v.x, v.y), v.z); }
        inline int cmax(int3 v) { return max(max(v.x, v.y), v.z); }
        inline int cmin(int3 v) { return min(min(v.x, v.y), v.z); }
        inline float cmax(float2 v) { return max(v.x, v.y); }
        inline float cmin(float2 v) { return min(v.x, v.y); }
        inline float csum(float3 v) { return v.x + v.y + v.z; }
        inline int csum(int3 v) { return v.x + v.y + v.z; }
        inline uint csum(uint2 v) { return v.x + v.y; }
        inline uint csum(uint3 v) { return v.x + v.y + v.z; }
        inline uint csum(uint4 v) { return v.x + v.y + v.z + v.w; }

        inline bool any(bool2 v) { return v.x || v.y; }
        inline bool any(bool3 v) { return v.x || v.y || v.z; }
        inline bool any(bool4 v) { return v.x || v.y || v.z || v.w; }
        inline bool all(bool2 v) { return v.x && v.y; }
        inline bool all(bool3 v) { return v.x && v.y && v.z; }
        inline bool all(bool4 v) { return v.x && v.y && v.z && v.w; }

        // hash wie Unity.Mathematics (csum(asuint(v) * Primzahlen) + Konstante)
        inline uint hash(uint2 v) { return csum(v * uint2(0x4473BBB1u, 0xCBA11D5Fu)) + 0x685835CFu; }
        inline uint hash(uint3 v) { return csum(v * uint3(0xCD266C89u, 0xF1852A33u, 0x77E35E77u)) + 0x863E3729u; }
        inline uint hash(uint4 v) { return csum(v * uint4(0xB492BF15u, 0xD37220E3u, 0x7AA2C2BDu, 0xE16BC89Du)) + 0x7AA07CD3u; }
        inline uint hash(int2 v) { return csum(asuint(v) * uint2(0x83B58237u, 0x833E3E29u)) + 0xA9D919BFu; }
        inline uint hash(int3 v) { return csum(asuint(v) * uint3(0x4C7F6DD1u, 0x4822A3E9u, 0xAAC3C25Du)) + 0xD21D0945u; }
        inline uint hash(int4 v) { return csum(asuint(v) * uint4(0x6E050B01u, 0x750FDBF5u, 0x7F3DD499u, 0x52EAAEBBu)) + 0x4599C793u; }
        inline uint hash(float2 v) { return csum(asuint(v) * uint2(0xFA3A3285u, 0xAD55999Du)) + 0xDCDD5341u; }
        inline uint hash(float3 v) { return csum(asuint(v) * uint3(0x9B13B92Du, 0x4ABF0813u, 0x86068063u)) + 0xD75513F9u; }
        inline uint hash(float4 v) { return csum(asuint(v) * uint4(0xE69626FFu, 0xBD010EEBu, 0x9CEDE1D1u, 0x43BE0B51u)) + 0xAF836EE1u; }
    }

    // ---------------------------------------------------------------- Random (xorshift32 wie Unity.Mathematics.Random)
    struct Random
    {
        uint state = 0;
        Random() = default;
        explicit Random(uint seed) { state = seed; NextState(); }
        void InitState(uint seed = 0x6E624EB7u) { state = seed; NextState(); }

        uint NextState()
        {
            uint t = state;
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            return t;
        }
        bool NextBool() { return (NextState() & 1u) == 1u; }
        int NextInt() { return (int)NextState() ^ math::INT_MIN_; }
        int NextInt(int max) { return (int)((NextState() * (ulong)max) >> 32); }
        int NextInt(int min, int max)
        {
            uint range = (uint)(max - min);
            return (int)((NextState() * (ulong)range) >> 32) + min;
        }
        uint NextUInt() { return NextState() - 1u; }
        uint NextUInt(uint max) { return (uint)((NextState() * (ulong)max) >> 32); }
        uint NextUInt(uint min, uint max)
        {
            uint range = max - min;
            return (uint)((NextState() * (ulong)range) >> 32) + min;
        }
        float NextFloat() { return u2f(0x3f800000u | (NextState() >> 9)) - 1.0f; }
        float NextFloat(float max) { return NextFloat() * max; }
        float NextFloat(float min, float max) { return NextFloat() * (max - min) + min; }
        float2 NextFloat2()
        {
            uint a = NextState(); uint b = NextState(); // Reihenfolge wie in C# (x zuerst)
            return float2(u2f(0x3f800000u | (a >> 9)) - 1.0f, u2f(0x3f800000u | (b >> 9)) - 1.0f);
        }
        float3 NextFloat3()
        {
            uint a = NextState(); uint b = NextState(); uint c = NextState();
            return float3(u2f(0x3f800000u | (a >> 9)) - 1.0f, u2f(0x3f800000u | (b >> 9)) - 1.0f, u2f(0x3f800000u | (c >> 9)) - 1.0f);
        }
        float2 NextFloat2(float2 max) { return NextFloat2() * max; }
        float2 NextFloat2(float2 min, float2 max) { return NextFloat2() * (max - min) + min; }
        float3 NextFloat3(float3 max) { return NextFloat3() * max; }
        float3 NextFloat3(float3 min, float3 max) { return NextFloat3() * (max - min) + min; }
        float2 NextFloat2Direction()
        {
            float angle = NextFloat() * math::PI_F * 2.0f;
            float s, c; math::sincos(angle, s, c);
            return float2(c, s);
        }
        float3 NextFloat3Direction()
        {
            float2 rnd = NextFloat2();
            float z = rnd.x * 2.0f - 1.0f;
            float r = math::sqrt(math::max(1.0f - z * z, 0.0f));
            float angle = rnd.y * math::PI_F * 2.0f;
            float s, c; math::sincos(angle, s, c);
            return float3(c * r, s * r, z);
        }
    };

    // ---------------------------------------------------------------- noise.cnoise (klassisches Perlin-Rauschen 2D)
    namespace noise
    {
        inline float4 mod289(float4 x) { return x - math::floor(x * (1.0f / 289.0f)) * 289.0f; }
        inline float4 permute(float4 x) { return mod289((34.0f * x + 1.0f) * x); }
        inline float4 taylorInvSqrt(float4 r) { return 1.79284291400159f - 0.85373472095314f * r; }
        inline float2 fade(float2 t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }

        inline float cnoise(float2 P)
        {
            float4 Pp = float4(P.x, P.y, P.x, P.y);
            float4 Pi = math::floor(Pp) + float4(0.0f, 0.0f, 1.0f, 1.0f);
            float4 Pf = math::frac(Pp) - float4(0.0f, 0.0f, 1.0f, 1.0f);
            Pi = mod289(Pi);
            float4 ix = Pi.xzxz();
            float4 iy = Pi.yyww();
            float4 fx = Pf.xzxz();
            float4 fy = Pf.yyww();

            float4 i = permute(permute(ix) + iy);

            float4 gx = math::frac(i * (1.0f / 41.0f)) * 2.0f - 1.0f;
            float4 gy = math::abs(gx) - 0.5f;
            float4 tx = math::floor(gx + 0.5f);
            gx = gx - tx;

            float2 g00 = float2(gx.x, gy.x);
            float2 g10 = float2(gx.y, gy.y);
            float2 g01 = float2(gx.z, gy.z);
            float2 g11 = float2(gx.w, gy.w);

            float4 norm = taylorInvSqrt(float4(math::dot(g00, g00), math::dot(g01, g01), math::dot(g10, g10), math::dot(g11, g11)));
            g00 *= norm.x;
            g01 *= norm.y;
            g10 *= norm.z;
            g11 *= norm.w;

            float n00 = math::dot(g00, float2(fx.x, fy.x));
            float n10 = math::dot(g10, float2(fx.y, fy.y));
            float n01 = math::dot(g01, float2(fx.z, fy.z));
            float n11 = math::dot(g11, float2(fx.w, fy.w));

            float2 fade_xy = fade(Pf.xy());
            float2 n_x = math::lerp(float2(n00, n01), float2(n10, n11), fade_xy.x);
            float n_xy = math::lerp(n_x.x, n_x.y, fade_xy.y);
            return 2.3f * n_xy;
        }
    }
}
