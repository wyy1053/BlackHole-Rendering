#pragma once
#include "renderer.h"
#include "techniques.h"
namespace studio {
inline void tests(Renderer &r, const std::string &root) {
    r.resize(960, 540);
    Settings probe;
    probe.preset(7);
    probe.model = 0;
    probe.original = probe.spectral = probe.hybrid = 0;
    probe.doppler = 1;
    const auto originalTone = probe.tone;
    for (int k = 0; k < 3; k++) {
        probe.beamStrength = k == 0 ? 1.f : .42f;
        probe.beamTint = k == 0 ? 1.f : .28f;
        if (k == 2)
            probe.tone = 1;
        for (int j = 0; j < 6; j++)
            r.draw(probe, 0, 6);
        r.save(0, root + "beam" + std::to_string(k), false);
    }
    // Match beam1 at presentation resolution, with extra sampling near the ring.
    probe.tone = originalTone;
    probe.bundle = probe.ewa = 1;
    probe.boost = 12;
    r.resize(3840, 2160);
    for (int i = 0; i < 16; ++i)
        r.draw(probe, 0, 16);
    r.save(0, root + "hero");
    r.resize(480, 270);
    Lab suite;
    Settings base, left, right;
    for (int i = 0; i < Total; i++) {
        suite.active = i;
        suite.pair(base, left, right);
        if (Lab::enabled(left, i) || !Lab::enabled(right, i))
            throw std::runtime_error("Comparison polarity");
        r.slots[0].count = r.slots[1].count = 0;
        for (int k = 0; k < 3; k++) {
            r.draw(left, 1, 3);
            r.draw(right, 0, 3);
        }
        auto read = [&](int side) {
            std::vector<unsigned char> pixels(480 * 270 * 4);
            glBindTexture(GL_TEXTURE_2D, r.slots[side].tex);
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            return pixels;
        };
        if (read(0) == read(1))
            throw std::runtime_error("Identical technique " + std::to_string(i));
    }
    for (int m = 0; m < 2; m++) {
        suite.bulk(base, m);
        for (int i = 0; i < Doppler; i++)
            if (Lab::enabled(base, i) != bool(m))
                throw std::runtime_error("Bulk switches");
        if (!base.bundle || !base.ewa || !base.boost)
            throw std::runtime_error("lost quality");
    }
    std::cout << "PASS 18 comparison pairs and bulk controls\n";
    // Isolate pixel sampling error from the sky reconstruction and optical response.
    r.resize(640, 360);
    Settings control;
    control.sky = 3;
    control.shutter = 0;
    control.boost = 0;
    auto render = [&](int count) {
        r.slots[0].count = 0;
        for (int i = 0; i < count; i++)
            r.draw(control, 0, count);
        return r.gl.read(r.slots[0].raw, r.w, r.h);
    };
    auto ref = render(32), low = render(1);
    control.boost = 12;
    auto high = render(1);
    double before = 0, after = 0;
    double angle = std::asin(1.5 * std::sqrt(3.) * std::sqrt(1. - 1. / control.distance) / control.distance);
    double radius = .5 * r.h * std::tan(angle) / std::tan(control.fov * PI / 360);
    for (int y = 0; y < r.h; y++)
        for (int x = 0; x < r.w; x++) {
            if (std::abs(std::hypot(x + .5 - r.w * .5, y + .5 - r.h * .5) - radius) > 2)
                continue;
            double l = lum(ref.at(x, y));
            before += std::abs(l - lum(low.at(x, y)));
            after += std::abs(l - lum(high.at(x, y)));
        }
    std::cout << "Critical annulus HDR L1 error ratio " << after / before << std::endl;
    if (!(after < before))
        throw std::runtime_error("Critical ring sampling regression");
    // Match total samples exactly. Synthesize the uniform baseline from
    // two adjacent integer spp levels with a scene-independent permutation.
    control.debug = 1;
    auto counts = render(1);
    int total = 0, pixels = r.w * r.h, originalSpp = r.spp;
    for (auto c : counts.p)
        total += int(std::lround(c.x * (originalSpp + control.boost)));
    control.debug = control.boost = 0;
    r.spp = total / pixels;
    auto lower = render(1);
    ++r.spp;
    auto upper = render(1);
    r.spp = originalSpp;
    double uniformRing = 0, uniformAll = 0, adaptiveAll = 0;
    for (int i = 0; i < pixels; ++i) {
        bool extra = (i * 104729LL) % pixels < total % pixels;
        double target = lum(ref.p[i]);
        double error = std::abs(target - lum(extra ? upper.p[i] : lower.p[i]));
        uniformAll += error;
        adaptiveAll += std::abs(target - lum(high.p[i]));
        if (std::abs(std::hypot(i % r.w + .5 - r.w * .5, i / r.w + .5 - r.h * .5) - radius) <= 2)
            uniformRing += error;
    }
    std::cout << "Equal samples " << total << " adaptive/uniform HDR L1 ring "
              << after / uniformRing << " full " << adaptiveAll / uniformAll << std::endl;
    r.resize(960, 540);
    Settings a;
    for (int i = 0; i < 8; i++) {
        a.preset(i);
        r.draw(a, 0, 1);
        r.save(0, root + "preset" + std::to_string(i));
        Settings b;
        if (!b.load(root + "preset" + std::to_string(i) + ".json") || std::memcmp(&a, &b, sizeof(a)))
            throw std::runtime_error("JSON roundtrip");
        std::cout << i << " ray " << r.slots[0].ray << " optics " << r.slots[0].optics << std::endl;
    }
    for (int i = 0; i < 5; i++) {
        a.camera(i);
        a.sky = i;
        r.draw(a, 1, 1);
        r.save(1, root + "view" + std::to_string(i), false);
    }
    a.preset(0);
    a.sky = 1;
    a.spectral = 1;
    for (int i = 0; i < 4; i++)
        r.draw(a, 0, 4);
    for (int i = 0; i < 4; i++) {
        a.tone = i;
        r.draw(a, 0, 4);
        if (r.slots[0].count != 4)
            throw std::runtime_error("HDR cache reset");
        r.save(0, root + "tone" + std::to_string(i), false);
    }
    a.preset(0);
    a.sky = 1;
    const Settings baseline = a;
    auto check = [&](std::string name) {
        r.draw(a, 0, 1);
        r.save(0, root + name, false);
        a = baseline;
        std::cout << name << " " << r.slots[0].ray << " + " << r.slots[0].optics << " ms\n";
    };
    check("baseline");
    a.ewa = 0;
    check("isotropic");
    a.bundle = 0;
    check("no_bundle");
    a.boost = 0;
    check("no_boost");
    a.doppler = 0;
    check("no_doppler");
    a.gravity = 0;
    check("no_gravity");
    a.sky = 5;
    check("nebula");
    a.diffraction = .8;
    check("diffraction");
    a.bloom = .4;
    check("bloom");
    a.preset(0);
    r.resize(3840, 2160);
    check("wide4k");
    r.resize(1280, 720);
    double ms = 0;
    for (int i = 0; i < 40; i++) {
        a.time = i / 30.f;
        r.draw(a, 0, 1);
        ms += r.slots[0].ray + r.slots[0].optics;
    }
    std::cout << "1280x720 moving GPU mean " << ms / 40 << " ms\n";
}
} // namespace studio
