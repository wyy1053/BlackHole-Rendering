#pragma once
#include "materials.h"

namespace pt {
struct Ray {
    V o, d;
    double time = 0;
};
inline thread_local double path_time = 0;
inline bool area_enabled = true;
inline bool alpha_enabled = true, normal_enabled = true, roughness_enabled = true, mis_enabled = true,
            sah_enabled = true, roulette_enabled = true, uniform_control = false;
struct Tri {
    V a, b, c, n;
    int material;
    V na, nb, nc;
    bool smooth = false;
};
struct Hit {
    double t = 1e30;
    V p, n;
    int material = -1;
    bool front = true;
};
struct Bounds {
    V lo = V(1e30), hi = V(-1e30);
    void add(V p) {
        lo = minv(lo, p);
        hi = maxv(hi, p);
    }
    void add(const Bounds &b) {
        add(b.lo);
        add(b.hi);
    }
    double area() const {
        V d = maxv(hi - lo, V(0));
        return 2 * (d.x * d.y + d.y * d.z + d.z * d.x);
    }
    bool intersect(Ray r, double tmax) const {
        double tmin = 1e-5;
        for (int k = 0; k < 3; ++k) {
            if (std::abs(r.d[k]) < 1e-14) {
                if (r.o[k] < lo[k] || r.o[k] > hi[k])
                    return false;
                continue;
            }
            double a = (lo[k] - r.o[k]) / r.d[k], b = (hi[k] - r.o[k]) / r.d[k];
            if (a > b)
                std::swap(a, b);
            tmin = std::max(tmin, a);
            tmax = std::min(tmax, b);
            if (tmax < tmin)
                return false;
        }
        return true;
    }
};
struct Node {
    Bounds bounds;
    int left = -1, right = -1, start = 0, count = 0;
};
struct Scene {
    std::vector<Tri> triangles;
    std::vector<Material> materials;
    std::vector<int> order;
    std::vector<Node> nodes;
    int material(Material m) {
        materials.push_back(m);
        return int(materials.size()) - 1;
    }
    void triangle(V a, V b, V c, int m) { triangles.push_back({a, b, c, norm(cross(b - a, c - a)), m}); }
    void quad(V a, V b, V c, V d, int m) {
        triangle(a, b, c, m);
        triangle(a, c, d, m);
    }
    void box(V c, V h, int m) {
        V v[8];
        for (int i = 0; i < 8; ++i)
            v[i] = c + V((i & 1) ? h.x : -h.x, (i & 2) ? h.y : -h.y, (i & 4) ? h.z : -h.z);
        const int faces[6][4] = {{0, 4, 6, 2}, {1, 3, 7, 5}, {0, 1, 5, 4},
                                 {2, 6, 7, 3}, {0, 2, 3, 1}, {4, 5, 7, 6}};
        for (auto &f : faces)
            quad(v[f[0]], v[f[1]], v[f[2]], v[f[3]], m);
    }
    void cylinder(V c, double radius, double depth, int m, int segments = 64) {
        for (int i = 0; i < segments; ++i) {
            double a = i * 2 * PI / segments, b = (i + 1) * 2 * PI / segments;
            V p(radius * std::cos(a), radius * std::sin(a), 0),
                q(radius * std::cos(b), radius * std::sin(b), 0), z(0, 0, depth * .5);
            quad(c + p - z, c + q - z, c + q + z, c + p + z, m);
            triangle(c + z, c + p + z, c + q + z, m);
            triangle(c - z, c + q - z, c + p - z, m);
        }
    }
    void torus(V c, double R, double r, int m) {
        auto pos = [&](double u, double v) {
            return c + V((R + r * std::cos(v)) * std::cos(u), (R + r * std::cos(v)) * std::sin(u),
                         r * std::sin(v));
        };
        for (int i = 0; i < 72; ++i)
            for (int j = 0; j < 12; ++j) {
                double a = i * 2 * PI / 72, b = (i + 1) * 2 * PI / 72, t = j * 2 * PI / 12,
                       u = (j + 1) * 2 * PI / 12;
                quad(pos(a, t), pos(b, t), pos(b, u), pos(a, u), m);
            }
    }
    Bounds bounds(int i) const {
        Bounds b;
        b.add(triangles[i].a);
        b.add(triangles[i].b);
        b.add(triangles[i].c);
        V shift = materials[triangles[i].material].velocity;
        Bounds moved = b;
        moved.lo += shift;
        moved.hi += shift;
        b.add(moved);
        return b;
    }
    V centroid(int i) const { return (triangles[i].a + triangles[i].b + triangles[i].c) / 3; }
    int build_node(int begin, int end) {
        int id = int(nodes.size());
        nodes.emplace_back();
        Bounds b, cb;
        for (int i = begin; i < end; ++i) {
            b.add(bounds(order[i]));
            cb.add(centroid(order[i]));
        }
        nodes[id].bounds = b;
        int count = end - begin;
        if (count <= 4) {
            nodes[id].start = begin;
            nodes[id].count = count;
            return id;
        }
        constexpr int B = 12;
        double best = 1e300;
        int axis = -1, split = -1;
        for (int k = 0; sah_enabled && k < 3; ++k) {
            double extent = cb.hi[k] - cb.lo[k];
            if (extent < 1e-10)
                continue;
            Bounds bins[B];
            int counts[B] = {};
            for (int i = begin; i < end; ++i) {
                int bin = std::min(B - 1, int(B * (centroid(order[i])[k] - cb.lo[k]) / extent));
                counts[bin]++;
                bins[bin].add(bounds(order[i]));
            }
            for (int s = 0; s < B - 1; ++s) {
                Bounds l, r;
                int nl = 0, nr = 0;
                for (int j = 0; j <= s; ++j)
                    if (counts[j]) {
                        l.add(bins[j]);
                        nl += counts[j];
                    }
                for (int j = s + 1; j < B; ++j)
                    if (counts[j]) {
                        r.add(bins[j]);
                        nr += counts[j];
                    }
                if (!nl || !nr)
                    continue;
                double cost = l.area() * nl + r.area() * nr;
                if (cost < best) {
                    best = cost;
                    axis = k;
                    split = s;
                }
            }
        }
        int mid = begin + count / 2;
        if (!sah_enabled) {
            V extent = cb.hi - cb.lo;
            int k = extent.x > extent.y ? 0 : 1;
            if (extent.z > extent[k])
                k = 2;
            std::nth_element(order.begin() + begin, order.begin() + mid, order.begin() + end,
                             [&](int a, int b) { return centroid(a)[k] < centroid(b)[k]; });
        }
        if (axis >= 0) {
            double edge = cb.lo[axis] + (cb.hi[axis] - cb.lo[axis]) * (split + 1) / B;
            auto it = std::partition(order.begin() + begin, order.begin() + end,
                                     [&](int i) { return centroid(i)[axis] < edge; });
            mid = int(it - order.begin());
        }
        if (mid == begin || mid == end)
            mid = begin + count / 2;
        int left = build_node(begin, mid), right = build_node(mid, end);
        nodes[id].left = left;
        nodes[id].right = right;
        return id;
    }
    void build() {
        order.resize(triangles.size());
        std::iota(order.begin(), order.end(), 0);
        nodes.clear();
        if (!order.empty())
            build_node(0, int(order.size()));
    }
    bool triangle_hit(int i, Ray ray, Hit &hit) const {
        const Tri &t = triangles[i];
        V shift = materials[t.material].velocity * ray.time;
        ray.o = ray.o - shift;
        V e1 = t.b - t.a, e2 = t.c - t.a, p = cross(ray.d, e2);
        double det = dot(e1, p);
        if (std::abs(det) < 1e-12)
            return false;
        double inv = 1 / det;
        V tv = ray.o - t.a;
        double u = dot(tv, p) * inv;
        if (u < 0 || u > 1)
            return false;
        V q = cross(tv, e1);
        double v = dot(ray.d, q) * inv;
        if (v < 0 || u + v > 1)
            return false;
        double d = dot(e2, q) * inv;
        if (d <= 1e-5 || d >= hit.t)
            return false;
        V position = ray.o + ray.d * d + shift;
        if (materials[t.material].alpha && alpha_enabled) {
            double angle = std::atan2(position.z + 0.45, position.x - 2.05);
            double u = angle / (2 * PI) * 32, v = position.y * 13;
            double fu = u - std::floor(u), fv = v - std::floor(v);
            if (std::pow((fu - .5) / .34, 2) + std::pow((fv - .5) / .39, 2) < 1)
                return false;
        }
        hit.t = d;
        hit.p = position;
        hit.front = dot(ray.d, t.n) < 0;
        V sn = t.smooth ? norm(t.na * (1 - u - v) + t.nb * u + t.nc * v) : t.n;
        hit.n = hit.front ? sn : -sn;
        hit.material = t.material;
        return true;
    }
    bool intersect(Ray ray, Hit &hit, bool brute = false) const {
        bool found = false;
        if (brute) {
            for (size_t i = 0; i < triangles.size(); ++i)
                found = triangle_hit(int(i), ray, hit) || found;
            return found;
        }
        if (nodes.empty())
            return false;
        int stack[128], top = 0;
        stack[top++] = 0;
        while (top) {
            const Node &n = nodes[stack[--top]];
            if (!n.bounds.intersect(ray, hit.t))
                continue;
            if (n.count) {
                for (int j = 0; j < n.count; ++j)
                    found = triangle_hit(order[n.start + j], ray, hit) || found;
            } else {
                if (top > 125)
                    throw std::runtime_error("BVH stack overflow");
                stack[top++] = n.left;
                stack[top++] = n.right;
            }
        }
        return found;
    }
    bool visible(V p, V d, double distance = 1e30) const {
        Hit h;
        h.t = distance - 4e-4;
        return !intersect({p + d * 2e-4, d, path_time}, h);
    }
};

// Piecewise-constant luminance distribution with exact texel solid angles.
struct Environment {
    Image image;
    std::vector<double> cdf;
    double total = 0, pitch = 12 * PI / 180;
    explicit Environment(Image im, double elevation = 12)
        : image(std::move(im)), pitch(elevation * PI / 180) {
        cdf.reserve(image.p.size());
        for (int y = 0; y < image.h; ++y) {
            double solid = 2 * PI / image.w * (std::cos(PI * y / image.h) - std::cos(PI * (y + 1) / image.h));
            for (int x = 0; x < image.w; ++x) {
                total += (std::max(0., lum(image.at(x, y))) + 1e-5) * solid;
                cdf.push_back(total);
            }
        }
        if (total <= 0)
            throw std::runtime_error("Empty environment distribution");
    }
    V world(V d) const {
        return {d.x, d.y * std::cos(pitch) + d.z * std::sin(pitch),
                -d.y * std::sin(pitch) + d.z * std::cos(pitch)};
    }
    V camera(V d) const {
        return {d.x, d.y * std::cos(pitch) - d.z * std::sin(pitch),
                d.y * std::sin(pitch) + d.z * std::cos(pitch)};
    }
    V lookup(V d) const { return image.direction(world(d)); }
    double pdf(V d) const {
        d = world(norm(d));
        double u = std::atan2(d.z, d.x) / (2 * PI) + .5, v = std::acos(clamp(d.y, -1, 1)) / PI;
        int x = std::min(image.w - 1, int(u * image.w)), y = std::min(image.h - 1, int(v * image.h));
        return (std::max(0., lum(image.at(x, y))) + 1e-5) / total;
    }
    V sample(RNG &rng, double &pdf_out) const {
        size_t i =
            std::min(cdf.size() - 1,
                     size_t(std::lower_bound(cdf.begin(), cdf.end(), rng.get() * total) - cdf.begin()));
        int x = int(i % image.w), y = int(i / image.w);
        double u = (x + rng.get()) / image.w;
        double t = rng.get(),
               ct = (1 - t) * std::cos(PI * y / image.h) + t * std::cos(PI * (y + 1) / image.h);
        V d = camera(sphere_direction(u, std::acos(clamp(ct, -1, 1)) / PI));
        pdf_out = pdf(d);
        return d;
    }
};
inline double power(double a, double b) { return a * a / (a * a + b * b + 1e-100); }
inline Material at_surface(Material m, V p) {
    if (m.texture == 4) {
        // Low contrast walnut: growth bands with wavering fibre spacing.
        double v = p.z + .045 * std::sin(1.3 * p.x + 2 * p.z) + .009 * std::sin(5 * p.x + 3 * p.z);
        double u = 43 * v + 3 * std::sin(5 * v + .46 * p.x);
        m.color *= .83 + .09 * std::sin(u) + .045 * std::sin(3.2 * u) + .08 * std::sin(v * 11);
    }
    if (m.texture == 5) {
        double a = std::atan2(p.z - .48, p.x - .10);
        m.color *= .87 + .06 * std::cos(40 * a) + .055 * std::sin(11 * a + 13 * p.y);
        m.thickness *= 1.35 - .55 * clamp(p.y / .7) + .095 * std::cos(40 * a);
    }
    if (m.texture == 1) {
        double grain = std::sin(p.z * 95 + 5 * std::sin(p.x * 1.8) + 2 * std::sin(p.z * 7 + p.x));
        double pores = std::pow(.5 + .5 * std::sin(p.z * 280 + 8 * std::sin(p.x * 4)), 12);
        m.color *= .7 + .18 * grain + .12 * std::sin(p.z * 16 + p.x * 2);
        m.color *= 1 - .18 * pores;
    }
    if (m.texture == 2) {
        double a = std::atan2(p.z - .1, p.x + .25);
        m.color *= .90 + .10 * std::sin(a * 48);
    }
    if (m.texture == 3 && roughness_enabled)
        m.roughness = .22 + .17 * (.5 + .5 * std::sin(p.y * 230 + 3 * std::sin(p.x * 41)));
    if (m.textured) {
        double seams =
            (std::fmod(std::abs(p.x * 8), 1) < .035 || std::fmod(std::abs(p.y * 13), 1) < .035) ? .28 : 1;
        double wave = .92 + .08 * std::sin(p.x * 130 + p.y * 17);
        m.color *= seams * wave;
    }
    return m;
}

struct Lights {
    // A camera-facing rectangular panel. Its emissive geometry is also in the BVH.
    V center = V(-1.8, 2.5, -2.5), u = V(.8, 0, 0), v = V(0, .35, 0), normal = V(0, 0, -1),
      radiance = V(20, 24, 32);
    V point = V(3, .2, -3), intensity = V(55, 38, 15);
    double area() const { return 4 * length(cross(u, v)); }
    double pdf(V origin, V direction) const {
        double den = dot(direction, normal);
        if (std::abs(den) < 1e-12)
            return 0;
        double t = dot(center - origin, normal) / den;
        if (t <= 1e-5)
            return 0;
        V q = origin + direction * t - center;
        if (std::abs(dot(q, u) / dot(u, u)) > 1 || std::abs(dot(q, v) / dot(v, v)) > 1)
            return 0;
        return t * t / (std::max(1e-12, std::abs(den)) * area());
    }
};
inline V trace(Ray ray, const Scene &scene, const Environment &env, const Lights &lights, RNG &rng) {
    path_time = ray.time;
    V L, throughput(1);
    double previous_pdf = 0;
    bool delta = true;
    V previous;
    for (int depth = 0; depth < 12; ++depth) {
        Hit hit;
        if (!scene.intersect(ray, hit)) {
            double w = (delta || !mis_enabled) ? 1 : power(previous_pdf, env.pdf(ray.d));
            L += throughput * env.lookup(ray.d) * w;
            break;
        }
        Material m = at_surface(scene.materials[hit.material], hit.p);
        if (maxc(m.emission) > 0) {
            if (!area_enabled)
                break; // Keep the same opaque geometry when the panel is off.
            // The panel emits only from the -z side, matching its sampling normal.
            if (dot(lights.normal, -ray.d) > 0) {
                double w = (delta || !mis_enabled) ? 1 : power(previous_pdf, lights.pdf(previous, ray.d));
                L += throughput * m.emission * w;
            }
            break;
        }
        V wo = -ray.d, n = hit.n;
        if (m.texture == 3 && normal_enabled) {
            // Tangent-space normal texture: fine parallel brushing on turned metal.
            V tangent = norm(cross(V(0, 1, 0), n));
            if (length(tangent) < .1)
                tangent = V(1, 0, 0);
            V bitangent = cross(n, tangent);
            double nx = .055 * std::sin(hit.p.y * 450), ny = .025 * std::sin(hit.p.x * 180 + hit.p.z * 120);
            n = norm(tangent * nx + bitangent * ny + n);
            if (dot(n, wo) <= 0)
                n = hit.n;
        }
        if (m.glass) {
            double eta = hit.front ? 1 / 1.5 : 1.5, cosi = clamp(dot(wo, n)),
                   sin2 = eta * eta * (1 - cosi * cosi);
            double r0 = std::pow((1 - 1.5) / (1 + 1.5), 2), F = r0 + (1 - r0) * std::pow(1 - cosi, 5);
            V next;
            if (sin2 >= 1 || rng.get() < F)
                next = reflect(ray.d, n);
            else {
                next = ray.d * eta + n * (eta * cosi - std::sqrt(std::max(0., 1 - sin2)));
                throughput *= eta * eta;
                throughput *= m.color;
            }
            ray = {hit.p + next * 2e-4, norm(next), path_time};
            delta = true;
        } else {
            double epdf;
            V ed = env.sample(rng, epdf);
            BSDF eb = evaluate(m, n, wo, ed);
            double nl = std::max(0., dot(n, ed));
            if (mis_enabled && nl > 0 && scene.visible(hit.p, ed))
                L += throughput * eb.f * env.lookup(ed) * (nl * power(epdf, eb.pdf) / epdf);
            V lp = lights.center + lights.u * (2 * rng.get() - 1) + lights.v * (2 * rng.get() - 1),
              ld = lp - hit.p;
            double dist = length(ld);
            ld = ld / dist;
            double lc = dot(lights.normal, -ld), nd = dot(n, ld);
            if (mis_enabled && lc > 0 && nd > 0 && scene.visible(hit.p, ld, dist)) {
                double pdf = dist * dist / (lc * lights.area());
                BSDF b = evaluate(m, n, wo, ld);
                L += throughput * b.f * lights.radiance * (nd * power(pdf, b.pdf) / pdf);
            }
            V pd = lights.point - hit.p;
            double d2 = dot(pd, pd);
            pd = norm(pd);
            double pc = dot(n, pd);
            if (pc > 0 && scene.visible(hit.p, pd, std::sqrt(d2)))
                L += throughput * evaluate(m, n, wo, pd).f * lights.intensity * (pc / d2);
            V next = sample_bsdf(m, n, wo, rng);
            if (uniform_control) {
                double u = rng.get();
                next = sphere_direction(u, std::acos(1 - 2 * rng.get()) / PI);
                if (dot(n, next) < 0) next = -next;
            }
            BSDF b = evaluate(m, n, wo, next);
            if (uniform_control) b.pdf = 1 / (2 * PI);
            if (b.pdf <= 1e-15 || dot(n, next) <= 0)
                break;
            throughput *= b.f * (dot(n, next) / b.pdf);
            previous = hit.p;
            previous_pdf = b.pdf;
            delta = false;
            ray = {hit.p + next * 2e-4, norm(next), path_time};
        }
        if (roulette_enabled && depth >= 3) {
            double survival = clamp(maxc(throughput), .05, .95);
            if (rng.get() > survival)
                break;
            throughput *= 1 / survival;
        }
        if (!finite(throughput) || !finite(L))
            throw std::runtime_error("Non-finite PT throughput");
    }
    return maxv(L, V(0));
}
} // namespace pt
