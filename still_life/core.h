#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

constexpr double PI = 3.14159265358979323846;
struct V {
    double x = 0, y = 0, z = 0;
    V() = default;
    explicit V(double a) : x(a), y(a), z(a) {}
    V(double a, double b, double c) : x(a), y(b), z(c) {}
    double operator[](int i) const { return i == 0 ? x : (i == 1 ? y : z); }
    double &operator[](int i) { return i == 0 ? x : (i == 1 ? y : z); }
    V operator-() const { return {-x, -y, -z}; }
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
    V operator*(double s) const { return {x * s, y * s, z * s}; }
    V operator/(double s) const { return *this * (1 / s); }
    V operator*(V b) const { return {x * b.x, y * b.y, z * b.z}; }
    V &operator+=(V b) { return *this = *this + b; }
    V &operator*=(V b) { return *this = *this * b; }
    V &operator*=(double s) { return *this = *this * s; }
};
inline V operator*(double s, V v) { return v * s; }
inline double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double length(V a) { return std::sqrt(dot(a, a)); }
inline V norm(V a) { return a / std::max(length(a), 1e-30); }
inline V minv(V a, V b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
inline V maxv(V a, V b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }
inline double maxc(V a) { return std::max({a.x, a.y, a.z}); }
inline double lum(V a) { return dot(a, V(.2126, .7152, .0722)); }
inline double clamp(double x, double a = 0, double b = 1) { return std::clamp(x, a, b); }
inline bool finite(V a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }
inline V mix(V a, V b, double t) { return a * (1 - t) + b * t; }
inline V reflect(V d, V n) { return d - n * (2 * dot(d, n)); }
struct RNG {
    uint64_t state;
    explicit RNG(uint64_t seed) : state(seed + 0x9e3779b97f4a7c15ULL) {}
    uint64_t next() {
        uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }
    double get() { return (next() >> 11) * 0x1.0p-53; }
};
inline V local(V n, V p) {
    V t = norm(cross(std::abs(n.y) < .99 ? V(0, 1, 0) : V(1, 0, 0), n));
    return t * p.x + cross(n, t) * p.y + n * p.z;
}
inline V cosine(V n, RNG &rng) {
    double r = std::sqrt(rng.get()), p = 2 * PI * rng.get();
    return local(n, {r * std::cos(p), r * std::sin(p), std::sqrt(std::max(0., 1 - r * r))});
}

struct Image {
    int w = 0, h = 0;
    std::vector<V> p;
    Image() = default;
    Image(int W, int H) : w(W), h(H), p(size_t(W) * H) {}
    V &at(int x, int y) { return p[size_t(y) * w + x]; }
    V at(int x, int y) const { return p[size_t(y) * w + x]; }
    V bilinear(double u, double v) const {
        u -= std::floor(u);
        v = clamp(v);
        double x = u * w - .5, y = v * h - .5;
        int x0 = int(std::floor(x)), y0 = int(std::floor(y));
        double tx = x - x0, ty = y - y0;
        auto fetch = [&](int X, int Y) { return at((X % w + w) % w, std::clamp(Y, 0, h - 1)); };
        return mix(mix(fetch(x0, y0), fetch(x0 + 1, y0), tx),
                   mix(fetch(x0, y0 + 1), fetch(x0 + 1, y0 + 1), tx), ty);
    }
    V direction(V d) const {
        d = norm(d);
        return bilinear(std::atan2(d.z, d.x) / (2 * PI) + .5, std::acos(clamp(d.y, -1, 1)) / PI);
    }
    void pfm(const std::string &path) const {
        std::ofstream f(path, std::ios::binary);
        if (!f)
            throw std::runtime_error("Cannot write " + path);
        f << "PF\n" << w << " " << h << "\n-1.0\n";
        for (int y = h - 1; y >= 0; --y)
            for (int x = 0; x < w; ++x) {
                V c = at(x, y);
                float a[3] = {float(c.x), float(c.y), float(c.z)};
                f.write(reinterpret_cast<char *>(a), 12);
            }
        if (!f)
            throw std::runtime_error("PFM write failed");
    }
    static Image read(const std::string &path) {
        std::ifstream f(path, std::ios::binary);
        std::string magic;
        int w = 0, h = 0;
        double scale = 0;
        f >> magic >> w >> h >> scale;
        f.get();
        if (!f || magic != "PF" || w < 1 || h < 1 || scale != -1.)
            throw std::runtime_error("Expected little-endian RGB PFM: " + path);
        Image im(w, h);
        for (int y = h - 1; y >= 0; --y)
            for (int x = 0; x < w; ++x) {
                float a[3];
                f.read(reinterpret_cast<char *>(a), 12);
                im.at(x, y) = {a[0], a[1], a[2]};
            }
        if (!f)
            throw std::runtime_error("Truncated PFM");
        return im;
    }
    void hdr(const std::string &path) const {
        std::ofstream f(path, std::ios::binary);
        if (!f)
            throw std::runtime_error("Cannot write HDR");
        f << "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y " << h << " +X " << w << "\n";
        // New-style scanline RLE, using literal packets, supported by standard HDR readers.
        for (int y = 0; y < h; ++y) {
            unsigned char head[4] = {2, 2, static_cast<unsigned char>(w >> 8),
                                     static_cast<unsigned char>(w & 255)};
            f.write(reinterpret_cast<char *>(head), 4);
            std::vector<std::array<unsigned char, 4>> row(w);
            for (int x = 0; x < w; ++x) {
                V c = maxv(at(x, y), V(0));
                double m = maxc(c);
                int e = 0;
                double s = m > 1e-32 ? std::frexp(m, &e) * 256 / m : 0;
                row[x] = {static_cast<unsigned char>(clamp(c.x * s, 0, 255)),
                          static_cast<unsigned char>(clamp(c.y * s, 0, 255)),
                          static_cast<unsigned char>(clamp(c.z * s, 0, 255)),
                          static_cast<unsigned char>(m > 1e-32 ? e + 128 : 0)};
            }
            for (int k = 0; k < 4; ++k)
                for (int x = 0; x < w;) {
                    int n = std::min(128, w - x);
                    f.put(char(n));
                    for (int i = 0; i < n; ++i)
                        f.put(char(row[x + i][k]));
                    x += n;
                }
        }
        if (!f)
            throw std::runtime_error("HDR write failed");
    }
    void ppm(const std::string &path) const {
        std::ofstream f(path, std::ios::binary);
        if (!f)
            throw std::runtime_error("Cannot write PPM");
        f << "P6\n" << w << " " << h << "\n255\n";
        for (V c : p)
            for (int k = 0; k < 3; ++k) {
                double v = clamp(c[k]);
                double s = v <= .0031308 ? 12.92 * v : 1.055 * std::pow(v, 1 / 2.4) - .055;
                f.put(char(int(clamp(s) * 255 + .5)));
            }
    }
};
inline V sphere_direction(double u, double v) {
    double t = PI * v, p = 2 * PI * (u - .5);
    return {std::sin(t) * std::cos(p), std::cos(t), std::sin(t) * std::sin(p)};
}
inline Image blur(const Image &src, int radius, double sigma) {
    Image tmp(src.w, src.h), dst(src.w, src.h);
    std::vector<double> k(2 * radius + 1);
    double sum = 0;
    for (int i = -radius; i <= radius; ++i) {
        k[i + radius] = std::exp(-i * i / (2 * sigma * sigma));
        sum += k[i + radius];
    }
    for (double &a : k)
        a /= sum;
#pragma omp parallel for
    for (int y = 0; y < src.h; ++y)
        for (int x = 0; x < src.w; ++x) {
            V c;
            for (int i = -radius; i <= radius; ++i)
                c += src.at(std::clamp(x + i, 0, src.w - 1), y) * k[i + radius];
            tmp.at(x, y) = c;
        }
#pragma omp parallel for
    for (int y = 0; y < src.h; ++y)
        for (int x = 0; x < src.w; ++x) {
            V c;
            for (int i = -radius; i <= radius; ++i)
                c += tmp.at(x, std::clamp(y + i, 0, src.h - 1)) * k[i + radius];
            dst.at(x, y) = c;
        }
    return dst;
}
inline Image postprocess(const Image &raw, double exposure, double strength) {
    Image bright(raw.w, raw.h), out(raw.w, raw.h);
    double gain = std::exp2(exposure);
    for (size_t i = 0; i < raw.p.size(); ++i) {
        V c = raw.p[i] * gain;
        double l = lum(c);
        bright.p[i] = c * (std::max(0., l - 1) / std::max(l, 1e-12));
    }
    Image a = blur(bright, 7, 3), b = blur(bright, 24, 10);
    for (size_t i = 0; i < raw.p.size(); ++i) {
        V c = raw.p[i] * gain + (a.p[i] * .65 + b.p[i] * .35) * strength;
        // Narkowicz ACES-filmic fit; a display approximation, not the full ACES pipeline.
        for (int k = 0; k < 3; ++k) {
            double v = std::max(0., c[k]);
            c[k] = clamp(v * (2.51 * v + .03) / (v * (2.43 * v + .59) + .14));
        }
        out.p[i] = c;
    }
    return out;
}
inline void validate_image(const Image &im) {
    for (V c : im.p)
        if (!finite(c) || std::min({c.x, c.y, c.z}) < 0)
            throw std::runtime_error("Non-finite or negative radiance");
}
