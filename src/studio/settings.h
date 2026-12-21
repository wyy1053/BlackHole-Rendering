#pragma once
#include <complex>
#include <random>
namespace studio {
#define SCENE(X)                                                                                             \
    X(model, 0)                                                                                              \
    X(inner, 2.45) X(outer, 32) X(gain, 2.3) X(speed, 1.3) X(temp, 6500) X(tau, 3) X(doppler, 1)             \
        X(gravity, 1) X(spectral, 0) X(original, 0) X(sky, 0) X(stars, 1) X(power, 1) X(diffuse, .77)        \
            X(longitude, .21) X(bundle, 1) X(ewa, 1) X(boost, 5) X(debug, 0) X(shutter, .018) X(seed, 42)
#define LENS(X)                                                                                              \
    X(ev, 0)                                                                                                 \
    X(tone, 0) X(scatter, .1) X(diffraction, 0) X(spread, 2) X(bloom, 0) X(warmth, 0) X(saturation, 1)       \
        X(vignette, .2)
#define VIEW(X)                                                                                              \
    X(inclination, 6) X(distance, 32) X(fov, 24) X(yaw, 0) X(pitch, 0) X(roll, 0) X(azimuth, 0) X(time, 0)
#define MATERIAL(X)                                                                                          \
    X(hybrid, 0) X(flow, 0) X(waves, 0) X(heating, 0) X(cooling, .36) X(relief, 0) X(mist, 0) X(delay, 0)
#define DECL(n, v) float n = float(v);
struct Scene {
    SCENE(DECL) MATERIAL(DECL) float beamStrength = .42f, beamTint = .28f;
};
struct Lens {
    LENS(DECL)
};
struct View {
    VIEW(DECL)
};
#undef DECL
struct Settings : Scene, Lens, View {
    void camera(int i) {
        float t = time;
        const View views[] = {{},
                              {19, 19, 21, 2, -1, -9},
                              {2, 17, 14, -12, -1, -3},
                              {62, 20, 26, 0, 0, 18},
                              {4, 18, 10, -8, 0, 0}};
        static_cast<View &>(*this) = views[i];
        time = t;
    }
    void preset(int i) {
        *this = Settings{};
        if (i == 1 || i == 2)
            beamStrength = beamTint = 1;
        if (i == 1) {
            original = 1;
            gravity = 0;
            sky = 2;
            inclination = 5;
            distance = 34;
            fov = 21;
            roll = -18;
            yaw = -2;
            time = 15;
            scatter = .11;
        }
        if (i == 2) {
            model = 1;
            spectral = 1;
            inner = 3.03;
            outer = 16;
            speed = 12;
            gain = 1;
            sky = 1;
            ev = -1;
        }
        if (i == 3) {
            model = 2;
            inner = 3.03;
            outer = 18;
            gain = 1;
            speed = 12;
            ev = -.8;
            warmth = .25;
        }
        if (i == 4) {
            model = 3;
            inner = 1.62;
            outer = 14;
            gain = 1.6;
            speed = 24;
            ev = -1.9;
            scatter = .06;
        }
        if (i == 5) {
            model = 4;
            inner = 3.03;
            outer = 26;
            speed = 12;
            ev = -1.5;
        }
        if (i == 6) {
            flow = .92;
            waves = 1.2;
            heating = 1.25;
            hybrid = .9;
            relief = .024;
            mist = .045;
            delay = .06;
            inclination = 17;
            distance = 23;
            fov = 22;
        }
        if (i == 7) {
            sky = 2;
            inclination = 18.0999832f;
            distance = 34;
            fov = 21;
            roll = -18;
            yaw = -2;
            azimuth = 105.600494f;
            time = 32.5920944f;
            gravity = 0;
            tone = 3;
            scatter = 0;
            bundle = ewa = boost = shutter = 0;
            beamStrength = .42f;
            beamTint = .28f;
        }
    }
    void save(std::string path) const {
        std::ofstream o(path);
        o << std::setprecision(9) << "{\n";
#define WRITE(n, v) o << "  \"" #n "\": " << n << ",\n";
        SCENE(WRITE)
            MATERIAL(WRITE) LENS(WRITE) VIEW(WRITE)
#undef WRITE
                o
            << "  \"beamStrength\": " << beamStrength << ",\n  \"beamTint\": " << beamTint << ",\n";
        o << "  \"version\": 4\n}\n";
        if (!o)
            throw std::runtime_error("Cannot save " + path);
    }
    bool load(std::string path) {
        std::ifstream f(path);
        if (!f)
            return false;
        std::string s((std::istreambuf_iterator<char>(f)), {});
        Settings a;
        auto read = [&](std::string key) {
            auto i = s.find("\"" + key + "\"");
            if (i == s.npos)
                throw std::invalid_argument(key);
            float x = std::stof(s.substr(s.find(':', i) + 1));
            if (!std::isfinite(x) || std::abs(x) > 1e6)
                throw std::invalid_argument(key);
            return x;
        };
        try {
#define READ(n, v) a.n = read(#n);
            SCENE(READ) LENS(READ) VIEW(READ) if (read("version") >= 3) { MATERIAL(READ) }
            if (read("version") >= 4) {
                a.beamStrength = std::clamp(read("beamStrength"), 0.f, 1.f);
                a.beamTint = std::clamp(read("beamTint"), 0.f, 1.f);
            } else if (a.doppler || a.original)
                a.beamStrength = a.beamTint = 1;
            if (a.cooling <= 0 || a.hybrid < 0 || a.hybrid > 1)
                return false;
            if (a.model == 1 && read("version") == 1)
                a.spectral = 1;
#undef READ
        } catch (...) {
            return false;
        }
        if (a.model < 0 || a.model > 4 || a.inner < 1.55 || a.outer <= a.inner || a.distance < 5 ||
            a.fov < 2 || a.fov > 110 || a.boost < 0 || a.boost > 64 || a.gain < 0 || a.temp < 1 || a.tau < 0)
            return false;
        *this = a;
        return true;
    }
};
// Separable discrete Fourier transform of a hexagonal aperture.
// Stratified inverse-CDF quadrature samples the normalized intensity PSF.
inline std::vector<float> pupil() {
    using C = std::complex<double>;
    constexpr int N = 96;
    std::vector<C> kernel(N * N), a(N * N), b(N * N);
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            kernel[i * N + j] = std::polar(1., 2 * PI * (i - N / 2) * j / N);
            double x = std::abs(i - N / 2), y = std::abs(j - N / 2);
            a[i * N + j] = (x < 17 && .5 * x + .8660254 * y < 17) ? 1. : 0.;
        }
    for (int axis = 0; axis < 2; axis++) {
        for (int i = 0; i < N; i++)
            for (int j = 0; j < N; j++) {
                C sum{};
                for (int k = 0; k < N; k++)
                    sum += a[i * N + k] * kernel[j * N + k];
                b[j * N + i] = sum;
            }
        a.swap(b);
    }
    std::vector<double> cdf;
    double total = 0;
    for (C z : a)
        cdf.push_back(total += std::norm(z));
    std::vector<float> taps;
    for (int i = 0; i < 32; i++) {
        int j = int(std::lower_bound(cdf.begin(), cdf.end(), total * (i + .5) / 32) - cdf.begin());
        for (int sign : {-1, 1})
            taps.insert(taps.end(), {float(sign * (j % N - N / 2)), float(sign * (j / N - N / 2)), 0, 0});
    }
    return taps;
}
} // namespace studio
