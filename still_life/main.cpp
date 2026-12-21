#include "pathtracer.h"
#include <omp.h>
#include <atomic>
using namespace pt;
// Revolve a radius/height profile. Adjacent rings share smooth profile normals.
void lathe(Scene &s, V c, std::vector<std::pair<double, double>> p, int m, int N = 128) {
    for (size_t j = 0; j + 1 < p.size(); ++j)
        for (int i = 0; i < N; ++i) {
            double a = 2 * PI * i / N, b = 2 * PI * (i + 1) / N;
            auto pos = [&](int k, double t) {
                return c + V(p[k].first * std::cos(t), p[k].second, p[k].first * std::sin(t));
            };
            auto normal = [&](int k, double t) {
                int lo = std::max(0, k - 1), hi = std::min(int(p.size()) - 1, k + 1);
                double dr = p[hi].first - p[lo].first, dy = p[hi].second - p[lo].second;
                return norm(V(dy * std::cos(t), -dr, dy * std::sin(t)));
            };
            V A = pos(j, a), B = pos(j + 1, a), C = pos(j + 1, b), D = pos(j, b);
            s.triangle(A, B, C, m);
            auto &t = s.triangles.back();
            t.na = normal(j, a);
            t.nb = normal(j + 1, a);
            t.nc = normal(j + 1, b);
            t.smooth = true;
            s.triangle(A, C, D, m);
            auto &q = s.triangles.back();
            q.na = normal(j, a);
            q.nb = normal(j + 1, b);
            q.nc = normal(j, b);
            q.smooth = true;
        }
}
struct Camera {
    V eye, target;
    double fov;
};
Camera camera(int style) {
    if (style == 1)
        return {V(2.3, 2.85, 7.6), V(.15, 1.05, 0), 25};
    if (style == 2)
        return {V(-1.1, 2.4, 7.6), V(.18, 1.06, 0), 24};
    if (style == 3)
        return {V(3.4, 3.65, 7.6), V(.19, 1.03, 0), 24};
    return {V(4.2, 3, 7.6), V(.15, 1.03, 0), 37};
}
Scene setup(Lights &l, bool principled = true, bool layered = true, int style = 0) {
    Scene s;
    auto mat = [&](V c, double r, double metal = 0, int tex = 0) {
        Material m{c, r, metal};
        m.texture = tex;
        return s.material(m);
    };
    int wood = mat(V(.19, .085, .035), .36, 0, 1), teal = mat(V(.055, .24, .21), .29, 0, 2),
        ivory = mat(V(.80, .73, .57), .48), gold = mat(V(.73, .46, .19), .30, 1, 3),
        silver = mat(V(.65, .72, .77), .28, 1, 3), back = mat(V(.065, .10, .105), .85);
    Material g{V(.97, .993, .99), .02, 0, true};
    int glass = s.material(g);
    int shade = mat(V(.36, .21, .085), .38, 1);
    s.materials[shade].alpha = true;
    int moving = mat(V(.72, .34, .08), .25, 1);
    s.materials[moving].velocity = V(.9, 0, 0);
    if (principled) {
        for (auto &m : s.materials)
            m.principled = !m.glass;
        for (int id : {gold, silver, shade, moving})
            s.materials[id].anisotropy = id == silver ? .84 : .64;
        auto &porcelain = s.materials[ivory];
        porcelain.subsurface = .22;
        porcelain.clearcoat = .52;
        porcelain.gloss = .6;
        auto &cloth = s.materials[back];
        cloth.sheen = .35;
        cloth.sheenTint = .8;
        cloth.specular = .17;
        s.materials[teal].specTint = .45;
        s.materials[teal].specular = .32;
        s.materials[wood].anisotropy = .46;
        s.materials[wood].specular = .24;
    }
    if (layered) {
        auto &glaze = s.materials[teal];
        glaze.ior = 1.53;
        glaze.thickness = .36;
        glaze.absorption = V(.85, .055, .15);
        glaze.coatRoughness = .16;
        auto &lacquer = s.materials[wood];
        lacquer.ior = 1.47;
        lacquer.thickness = .12;
        lacquer.absorption = V(.11, .45, .95);
        lacquer.coatRoughness = .26;
    }
    if (style) {
        s.materials[wood].texture = 4;
        s.materials[wood].color = V(.089, .037, .021);
        s.materials[wood].coatRoughness = .345;
        s.materials[back].color = style == 2 ? V(.034, .024, .021) : V(.009, .027, .033);
        s.materials[back].specular = .035;
        s.materials[back].sheen = 0;
        s.materials[teal].texture = 5;
        s.materials[teal].color = V(.048, .29, .23);
        s.materials[ivory].color = V(.56, .48, .33);
    }
    s.box(V(0, -.17, 0), V(200, .17, 200), wood);
    s.quad(V(-200, 0, -3.1), V(200, 0, -3.1), V(200, 200, -3.1), V(-200, 200, -3.1), back);
    auto bottleStart = s.triangles.size();
    // Closed thick glass decanter, including the interior wall and rounded lip.
    lathe(s, style ? V(-1.36, -.025, -.39) : V(-1.25, 0, .12),
          {{0, .025},
           {.39, .025},
           {.46, .07},
           {.49, .20},
           {.49, 1.25},
           {.46, 1.46},
           {.28, 1.71},
           {.23, 1.85},
           {.23, 2.10},
           {.21, 2.13},
           {.18, 2.10},
           {.18, 1.85},
           {.23, 1.69},
           {.41, 1.43},
           {.44, 1.23},
           {.44, .16},
           {.37, .11},
           {0, .11}},
          glass);
    lathe(s, style ? V(-1.36, 2.105, -.39) : V(-1.25, 2.13, .12),
          {{0, 0}, {.235, 0}, {.245, .04}, {.245, .13}, {.23, .17}, {0, .17}}, gold);
    if (style) {
        // Slightly shorter decanter. Transform the smooth normals by the inverse transpose.
        for (size_t i = bottleStart; i < s.triangles.size(); ++i) {
            auto &t = s.triangles[i];
            for (auto p : {&t.a, &t.b, &t.c})
                p->y *= .89;
            for (auto n : {&t.n, &t.na, &t.nb, &t.nc}) {
                n->y /= .89;
                *n = norm(*n);
            }
        }
    }
    // Ceramic bowl with an explicitly modeled inner surface.
    lathe(s, V(.10, style ? .02 : 0, .48),
          {{0, .025},
           {.33, .025},
           {.37, .07},
           {.40, .14},
           {.58, .28},
           {.76, .55},
           {.80, .66},
           {.79, .69},
           {.75, .68},
           {.71, .55},
           {.53, .31},
           {.33, .18},
           {0, .16}},
          teal);
    // Ivory plate beneath the bowl.
    lathe(s, V(.1, style ? -.012 : 0, .48),
          {{0, .012}, {.83, .012}, {.97, .055}, {1, .08}, {.98, .10}, {.88, .07}, {0, .055}}, ivory);
    // Clear tumbler, slightly behind the bowl.
    lathe(s, style ? V(.96, -.02, -.65) : V(-.18, 0, -.85),
          {{0, .02}, {.30, .02}, {.34, .07}, {.37, 1.05}, {.36, 1.08}, {.33, 1.08}, {.30, .14}, {0, .14}},
          glass);
    if (style) {
        // Turned tea caddy, stepped lid, brass inlay and finial.
        V tin(-1.54, 0, 1.04);
        lathe(s, tin,
              {{0, 0}, {.34, 0}, {.365, .025}, {.39, .1}, {.39, .47}, {.375, .51}, {.35, .53}, {0, .53}},
              silver);
        lathe(s, tin, {{.392, .09}, {.392, .113}}, gold);
        lathe(s, tin, {{.392, .45}, {.392, .465}}, gold);
        lathe(s, tin, {{0, .531}, {.368, .531}, {.38, .55}, {.37, .60}, {.31, .635}, {.13, .655}, {0, .655}},
              silver);
        lathe(s, tin, {{0, .655}, {.08, .655}, {.065, .68}, {.09, .73}, {.075, .77}, {0, .78}}, moving);
        lathe(s, V(.10, .02, .48), {{.794, .681}, {.792, .692}, {.771, .697}, {.75, .684}}, gold);
        lathe(s, V(.10, -.012, .48), {{.997, .079}, {1.003, .085}, {.982, .104}, {.969, .099}}, gold);
    } else {
        // Brushed metal sculptural spindle.
        lathe(s, V(1.28, 0, .62),
              {{0, .02},
               {.32, .02},
               {.36, .06},
               {.33, .13},
               {.17, .19},
               {.11, .30},
               {.15, .43},
               {.28, .56},
               {.33, .72},
               {.28, .89},
               {.16, 1.02},
               {0, 1.08}},
              silver);
        lathe(s, V(.98, 0, 1.29), {{0, .02}, {.16, .02}, {.19, .10}, {.17, .23}, {.09, .31}, {0, .33}},
              moving, 64);
    }
    // Brass lamp with alpha-masked shade and two solid rims.
    V lamp(2.05, 0, -.45);
    lathe(s, lamp, {{0, .015}, {.43, .015}, {.46, .06}, {.43, .12}, {0, .12}}, gold);
    lathe(s, lamp, {{0, .1}, {.055, .1}, {.055, 1.46}, {0, 1.46}}, gold, 48);
    lathe(s, lamp, {{.65, 1.32}, {.37, 2.27}}, shade);
    lathe(s, lamp, {{.65, 1.30}, {.66, 1.31}, {.66, 1.34}, {.645, 1.35}}, gold);
    lathe(s, lamp, {{.37, 2.25}, {.38, 2.26}, {.38, 2.29}, {.365, 2.30}}, gold);
    l.point = lamp + V(0, 1.72, 0);
    l.intensity = V(15, 9, 3.8);
    l.center = V(-2.4, 4, 1.8);
    l.u = V(1.55, 0, 0);
    l.v = V(0, 0, 1.2);
    l.normal = V(0, -1, 0);
    l.radiance = V(7, 8, 9);
    if (style) {
        l.intensity = style == 2 ? V(12, 6.5, 2.25) : V(9, 4.7, 1.9);
        l.center = style == 3 ? V(-3.6, 3.7, 1) : V(-4.4, 3.0, .45);
        l.u = V(.52, 1.52, 0);
        l.v = V(0, 0, style == 2 ? .58 : .91);
        l.normal = norm(cross(l.u, l.v));
        l.radiance = style == 2 ? V(10, 8.3, 6) : V(6.8, 9.4, 12);
    }
    int emitter = s.material({V(1), .5, 0, false, l.radiance});
    s.quad(l.center - l.u - l.v, l.center + l.u - l.v, l.center + l.u + l.v, l.center - l.u + l.v, emitter);
    s.build();
    return s;
}
Image studio(int style = 0) {
    Image im(512, 256);
    for (int y = 0; y < im.h; ++y)
        for (int x = 0; x < im.w; ++x) {
            V d = sphere_direction((x + .5) / im.w, (y + .5) / im.h);
            V c(.11, .14, .17);
            if (d.y < 0)
                c *= .3;
            if (d.x > .75 && d.y > .05 && d.y < .65)
                c += V(2.8, 2.1, 1.3);
            if (d.z < -.92 && d.y > .1)
                c += V(.7, 1.1, 1.4);
            if (style) {
                c *= .47;
                if (d.x < -.73 && d.z > .05 && d.z < .23 && d.y > -.15)
                    c += V(5, 6, 7);
                if (d.x > .75 && d.z > .25 && d.z < .4 && d.y > 0)
                    c += V(3.8, 2.5, 1.4);
            }
            im.at(x, y) = c;
        }
    return im;
}
int main(int argc, char **argv) {
    try {
        int w = argc > 1 ? std::stoi(argv[1]) : 960, h = argc > 2 ? std::stoi(argv[2]) : 540,
            spp = argc > 3 ? std::stoi(argv[3]) : 64;
        std::string name = argc > 4 ? argv[4] : "preview";
        double aperture = argc > 5 ? std::stod(argv[5]) : .025, shutter = argc > 6 ? std::stod(argv[6]) : 0;
        const std::string variant = argc > 7 ? argv[7] : "on";
        alpha_enabled = variant != "solid";
        normal_enabled = variant != "flat" && variant != "normal_off";
        roughness_enabled = variant != "flat" && variant != "roughness_off";
        area_enabled = variant != "area_off";
        mis_enabled = variant != "bsdf_only";
        sah_enabled = variant != "median";
        roulette_enabled = variant != "no_rr";
        uniform_control = variant == "uniform";
        if (uniform_control) mis_enabled = false; // Compare against BSDF-only without NEE.
        omp_set_num_threads(std::min(24, omp_get_num_procs()));
        Lights l;
        const std::string mode = argc > 8 ? argv[8] : "both";
        if (mode != "both" && mode != "legacy" && mode != "principled" && mode != "layered")
            throw std::runtime_error("Unknown material mode");
        int style = argc > 9 ? std::stoi(argv[9]) : 0;
        if (style < 0 || style > 3)
            throw std::runtime_error("Invalid still life style");
        Scene scene =
            setup(l, mode == "both" || mode == "principled", mode == "both" || mode == "layered", style);
        if (!area_enabled)
            l.radiance = V(0);
        if (variant == "point_off")
            l.intensity = V(0);
        for (auto &m : scene.materials) {
            if (variant == "opaque")
                m.glass = false;
            if (variant == "color_off" && (m.texture == 1 || m.texture == 2 || m.texture == 4 || m.texture == 5))
                m.texture = 0;
        }
        Image hdr = studio(style);
        if (variant == "env_off")
            std::fill(hdr.p.begin(), hdr.p.end(), V(0));
        Environment env(hdr, 0);
        if (variant != "env_off")
            hdr.hdr(style ? "output/studio_" + std::to_string(style) + ".hdr" : "output/studio.hdr");
        if (name == "check") {
            RNG rng(147);
            int hits = 0;
            for (int i = 0; i < 2500; ++i) {
                Ray r{V(0, 3, 7), norm(V((rng.get() - .5) * 7, -rng.get() * 4, -7)), rng.get()};
                Hit a, b;
                bool x = scene.intersect(r, a), y = scene.intersect(r, b, true);
                if (x != y || (x && std::abs(a.t - b.t) > 1e-8))
                    throw std::runtime_error("BVH mismatch");
                hits += x;
            }
            // Find a perforation and verify primary and shadow queries both obey it.
            int differences = 0, shadows = 0;
            for (int i = 0; i < 100; ++i) {
                double angle = i * .231;
                V target(2.05 + .6 * std::cos(angle), 1.65 + .3 * std::sin(i * 1.17),
                         -.45 + .6 * std::sin(angle));
                Ray r{l.point, norm(target - l.point)};
                Hit a, b;
                alpha_enabled = true;
                scene.intersect(r, a);
                alpha_enabled = false;
                scene.intersect(r, b);
                if (a.t > b.t + 1e-5) {
                    ++differences;
                    // End the shadow segment just beyond the opaque shade intersection.
                    bool blocked = !scene.visible(r.o, r.d, b.t + .001);
                    alpha_enabled = true;
                    if (blocked && scene.visible(r.o, r.d, b.t + .001))
                        ++shadows;
                }
            }
            alpha_enabled = true;
            if (!differences || !shadows)
                throw std::runtime_error("Alpha mask did not change intersections");
            double integral = 0;
            for (int y = 0; y < hdr.h; ++y)
                for (int x = 0; x < hdr.w; ++x)
                    integral += env.pdf(sphere_direction((x + .5) / hdr.w, (y + .5) / hdr.h)) * 2 * PI /
                                hdr.w * (std::cos(PI * y / hdr.h) - std::cos(PI * (y + 1) / hdr.h));
            if (std::abs(integral - 1) > 1e-8)
                throw std::runtime_error("PDF normalization");
            std::cout << "PASS BVH/brute 2500 rays, hits=" << hits << "; alpha changed " << differences
                      << " rays; shadow changes=" << shadows << "; environment PDF=" << integral << "\n";
            return 0;
        }
        auto cam = camera(style);
        V origin = cam.eye, target = cam.target, forward = norm(target - origin),
          right = norm(cross(forward, V(0, 1, 0))), up = cross(right, forward);
        double focus = length(target - origin), scale = std::tan(cam.fov * PI / 360);
        Image image(w, h);
        auto start = std::chrono::steady_clock::now();
        std::atomic<int> rows{0};
// Each pixel owns its RNG, independent of OpenMP scheduling and thread count.
#pragma omp parallel for schedule(dynamic, 1)
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                RNG rng(42 + uint64_t(y * w + x) * 104729);
                V c;
                for (int k = 0; k < spp; ++k) {
                    double px = (2 * (x + rng.get()) / w - 1) * double(w) / h * scale,
                           py = (1 - 2 * (y + rng.get()) / h) * scale;
                    V d = norm(forward + right * px + up * py), fp = origin + d * (focus / dot(d, forward));
                    double r = aperture * std::sqrt(rng.get()), a = 2 * PI * rng.get();
                    V o = origin + right * (r * std::cos(a)) + up * (r * std::sin(a));
                    c += trace({o, norm(fp - o), shutter * rng.get()}, scene, env, l, rng);
                }
                image.at(x, y) = c / double(spp);
            }
            int done = ++rows;
            if (done % 100 == 0)
                std::cerr << done << "/" << h << " rows\n";
        }
        validate_image(image);
        image.pfm("output/" + name + ".pfm");
        postprocess(image, .25, .015).ppm("output/" + name + ".ppm");
        double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::ofstream f("output/" + name + ".json");
        f << "{\"width\":" << w << ",\"height\":" << h << ",\"spp\":" << spp << ",\"seconds\":" << elapsed
          << ",\"triangles\":" << scene.triangles.size() << ",\"bvh_nodes\":" << scene.nodes.size()
          << ",\"aperture\":" << aperture << ",\"shutter\":" << shutter << ",\"variant\":\"" << variant
          << "\",\"materials\":\"" << mode << "\",\"style\":" << style << "}";
        std::cout << "Finished " << elapsed << " seconds\n";
    } catch (const std::exception &e) {
        std::cerr << e.what();
        return 1;
    }
    return 0;
}
