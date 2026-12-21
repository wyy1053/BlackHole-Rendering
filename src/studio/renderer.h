#pragma once
#include "../schwarzschild.h"
#include "../pathtracer.h"
#include "../gpu.h"
#include "../png.h"
#include "settings.h"
#include "detail.h"
namespace studio {
struct Renderer {
    gpu::Context &gl;
    GLuint trace, post, taps, tile, shared[5]{};
    int w = 0, h = 0;
    struct Slot {
        GLuint raw = 0, tex = 0;
        int count = 0, spp = 0;
        Settings last;
        double ray = 0, optics = 0;
    } slots[2];
    Renderer(gpu::Context &g) : gl(g) {
        trace = g.program("build/studio/trace.comp");
        gl.sky(trace, "src/shaders", 42);
        gl.thermal(trace, disk::Parameters{});
        tile = detailTexture(gl);
        gl.integer(trace, "detailMap", 7);
        post = g.program("src/studio/optics.comp");
        auto p = pupil();
        taps = g.buffer(6, p.size() * 4, p.data());
        for (auto &s : slots)
            glGenTextures(1, &s.tex);
    }
    ~Renderer() {
        glDeleteTextures(1, &tile);
        for (auto &s : slots)
            glDeleteTextures(1, &s.tex);
    }
    void resize(int width, int height) {
        if (width == w && height == h)
            return;
        w = width;
        h = height;
        auto alloc = [&](GLuint &b, int idx) {
            if (!b)
                b = gl.buffer(idx, size_t(w) * h * 16);
            else {
                gl.glBindBuffer(GL_SHADER_STORAGE_BUFFER, b);
                gl.glBufferData(GL_SHADER_STORAGE_BUFFER, size_t(w) * h * 16, nullptr, GL_DYNAMIC_DRAW);
            }
        };
        for (int i = 0; i < 5; i++)
            alloc(shared[i], i + 1);
        for (auto &s : slots) {
            alloc(s.raw, 0);
            s.count = 0;
            glBindTexture(GL_TEXTURE_2D, s.tex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        }
        glBindTexture(GL_TEXTURE_2D, gl.skyTexture);
        if (glGetError())
            throw std::runtime_error("Studio buffer allocation failed");
    }
    int spp = 2;
    bool changed(const Settings &a, int side) const {
        auto &b = slots[side].last;
        return std::memcmp((const Scene *)&a, (const Scene *)&b, sizeof(Scene)) ||
               std::memcmp((const View *)&a, (const View *)&b, sizeof(View));
    }
    void draw(Settings a, int side, int target) {
        Slot &s = slots[side];
        s.spp = spp;
        if (changed(a, side))
            s.count = 0;
        if (s.count >= target && !std::memcmp((Lens *)&a, (Lens *)&s.last, sizeof(Lens)))
            return;
        gl.glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, s.raw);
        gl.glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, gl.skyTexture);
        s.ray = 0;
        if (s.count < target) {
            gl.glUseProgram(trace);
            auto I = [&](const char *n, int v) { gl.integer(trace, n, v); };
            auto F = [&](const char *n, float v) { gl.real(trace, n, v); };
#define SEND(n, v) F(#n, a.n);
            MATERIAL(SEND)
            F("beamStrength", a.beamStrength);
            F("beamTint", a.beamTint);
#undef SEND
            I("baseSpp", spp);
            I("iteration", s.count);
            I("seed", a.seed);
            I("background", a.sky);
            I("stars", a.stars);
            I("bundle", a.bundle);
            I("ewa", a.ewa);
            I("boost", a.boost);
            I("debugView", a.debug);
            I("spectral", a.spectral);
            I("gravity", a.gravity);
            I("doppler", a.doppler);
            I("original", a.original);
            int models[] = {9, 1, 3, 7, 5};
            I("diskTexture", models[int(a.model)]);
            I("animationEnabled", 1);
            F("observerDistance", a.distance);
            F("stepScale", 1.15);
            F("inclination", a.inclination * PI / 180);
            F("azimuth", a.azimuth * PI / 180);
            F("lookYaw", a.yaw * PI / 180);
            F("lookPitch", a.pitch * PI / 180);
            F("roll", a.roll * PI / 180);
            F("fov", a.fov * PI / 180);
            F("diskGain", a.gain);
            F("diskTime", a.time);
            F("diskTemperature", a.temp);
            F("diskTau", a.tau);
            F("diskInner", a.inner);
            F("diskOuter", a.outer);
            F("animationSpeed", a.speed);
            F("activity", 1);
            F("longitude", a.longitude);
            F("starPower", a.power);
            F("starGain", a.diffuse);
            F("diskShutter", a.shutter);
            for (int p = 0; p < 2; p++) {
                I("passIndex", p);
                gl.dispatch(trace, w, h, 1);
                s.ray += gl.gpu_seconds * 1000;
            }
            s.count++;
        }
        gl.glUseProgram(post);
#define UNIFORM(n, v) gl.real(post, #n, a.n);
        gl.integer(post, "tone", a.tone);
        UNIFORM(ev, 0)
        UNIFORM(scatter, 0) UNIFORM(bloom, 0) UNIFORM(diffraction, 0) UNIFORM(spread, 0)
            UNIFORM(saturation, 0) UNIFORM(warmth, 0) UNIFORM(vignette, 0)
#undef UNIFORM
                s.optics = 0;
        for (int i = a.bloom + a.scatter > 0 ? 0 : 2; i <= 2; i++) {
            gl.integer(post, "stage", i);
            gl.dispatch(post, w, h, 1);
            s.optics += gl.gpu_seconds * 1000;
        }
        gl.glMemoryBarrier(GL_PIXEL_BUFFER_BARRIER_BIT);
        gl.glBindBuffer(GL_PIXEL_UNPACK_BUFFER, shared[4]);
        glBindTexture(GL_TEXTURE_2D, s.tex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_FLOAT, nullptr);
        gl.glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, gl.skyTexture);
        s.last = a;
        if (auto error = glGetError())
            throw std::runtime_error("Studio GL error " + std::to_string(error));
    }
    void save(int side, std::string base, bool hdr = true) {
        auto &s = slots[side];
        glBindTexture(GL_TEXTURE_2D, s.tex);
        std::vector<unsigned char> rgb(w * h * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
        glBindTexture(GL_TEXTURE_2D, gl.skyTexture);
        viewer::png(base + ".png", w, h, rgb);
        if (hdr) {
            auto im = gl.read(s.raw, w, h);
            validate_image(im);
            im.pfm(base + ".pfm");
            s.last.save(base + ".json");
        }
    }
};
} // namespace studio
