#pragma once
#include "core.h"
namespace pt {
struct Material {
    V color;
    double roughness = .4, metallic = 0;
    bool glass = false;
    V emission;
    bool textured = false;
    int texture = 0;
    bool alpha = false;
    V velocity;
    bool principled = false;
    double specular = .5, specTint = 0, anisotropy = 0, subsurface = 0;
    double sheen = 0, sheenTint = .5, clearcoat = 0, gloss = .5;
    // Separate absorbing overlayer. Thickness in mm, absorption in inverse mm.
    double thickness = 0, ior = 1.5, coatRoughness = .2;
    V absorption;
};
inline V fresnel(V f0, double c) { return f0 + (V(1) - f0) * std::pow(1 - clamp(c), 5); }
inline double ggxD(double nh, double alpha) {
    double a2 = alpha * alpha, t = nh * nh * (a2 - 1) + 1;
    return a2 / (PI * t * t);
}
inline double smith(double nv, double alpha) {
    return 2 * nv / (nv + std::sqrt(alpha * alpha + (1 - alpha * alpha) * nv * nv));
}
struct BSDF {
    V f;
    double pdf = 0;
};
inline BSDF legacy_eval(const Material &m, V n, V wo, V wi) {
    double nv = dot(n, wo), nl = dot(n, wi);
    if (nv <= 0 || nl <= 0)
        return {};
    V h = norm(wo + wi);
    double nh = std::max(0., dot(n, h)), vh = std::max(0., dot(wo, h));
    double alpha = std::max(.025, m.roughness * m.roughness), D = ggxD(nh, alpha),
           G = smith(nv, alpha) * smith(nl, alpha);
    V F = fresnel(mix(V(.04), m.color, m.metallic), vh);
    V diffuse = (V(1) - F) * m.color * ((1 - m.metallic) / PI), spec = F * (D * G / (4 * nv * nl));
    double prob = .35 + .55 * m.metallic;
    return {diffuse + spec, (1 - prob) * nl / PI + prob * D * nh / std::max(4 * vh, 1e-12)};
}
inline V legacy_sample(const Material &m, V n, V wo, RNG &rng) {
    double prob = .35 + .55 * m.metallic;
    if (rng.get() >= prob)
        return cosine(n, rng);
    double alpha = std::max(.025, m.roughness * m.roughness), u = rng.get(), phi = 2 * PI * rng.get();
    double ct = std::sqrt((1 - u) / (1 + (alpha * alpha - 1) * u)), st = std::sqrt(std::max(0., 1 - ct * ct));
    V h = local(n, {st * std::cos(phi), st * std::sin(phi), ct});
    return reflect(-wo, h);
}

// Disney 2012 opaque lobes. All directions point away from the hit.
// Roughness and colour are shared with the baseline and its mapped attributes.
inline double sq(double x) { return x * x; }
inline double edge5(double c) {
    double x = 1 - clamp(c);
    return sq(sq(x)) * x;
}
struct Frame {
    V x, y, z;
    double ax, ay;
    Frame(const Material &m, V n) : z(n) {
        x = local(n, V(1, 0, 0));
        y = cross(n, x);
        double aspect = std::sqrt(1 - .9 * m.anisotropy);
        ax = std::max(.001, sq(m.roughness) / aspect);
        ay = std::max(.001, sq(m.roughness) * aspect);
    }
    double distribution(V h) const {
        double l = sq(dot(h, x) / ax) + sq(dot(h, y) / ay) + sq(dot(h, z));
        return 1 / (PI * ax * ay * l * l);
    }
    double mask(V v) const {
        double c = dot(v, z);
        return 2 * c / (c + std::sqrt(sq(c) + sq(ax * dot(v, x)) + sq(ay * dot(v, y))));
    }
};
inline double coatAlpha(const Material &m) { return .1 - .099 * m.gloss; }
inline double coatProb(const Material &m) { return .12 * m.clearcoat; }
inline double specProb(const Material &m) { return .32 + .68 * m.metallic; }
inline BSDF principled_eval(const Material &m, V n, V wo, V wi) {
    double a = dot(n, wo), b = dot(n, wi);
    if (a <= 0 || b <= 0)
        return {};
    V h = norm(wi + wo);
    double c = clamp(dot(wo, h)), nh = clamp(dot(n, h));
    double fl = edge5(b), fv = edge5(a), fh = edge5(c);
    double r = m.roughness * c * c;
    auto grazing = [&](double g) { return (1 + (g - 1) * fl) * (1 + (g - 1) * fv); };
    double fd = grazing(.5 + 2 * r);
    double ss = 1.25 * (.5 + grazing(r) * (1 / (a + b) - .5));
    V tint = lum(m.color) > 1e-8 ? m.color / lum(m.color) : V(1);
    V base = m.color * ((fd + (ss - fd) * m.subsurface) / PI) + mix(V(1), tint, m.sheenTint) * (m.sheen * fh);
    V f0 = mix(mix(V(1), tint, m.specTint) * (.08 * m.specular), m.color, m.metallic);
    Frame frame(m, n);
    double d = frame.distribution(h);
    V f = base * (1 - m.metallic) + fresnel(f0, c) * (d * frame.mask(wo) * frame.mask(wi) / (4 * a * b));
    double p = specProb(m), q = coatProb(m), jac = nh / std::max(4 * c, 1e-12);
    double pdf = (1 - p) * b / PI + p * d * jac;
    if (q > 0) {
        // Normalized GTR1 distribution for the artistic clearcoat lobe.
        double k = sq(coatAlpha(m)) - 1;
        double dc = k / (PI * std::log1p(k) * (1 + k * nh * nh));
        f += V(.25 * m.clearcoat * (.04 + .96 * fh) * dc * smith(a, .25) * smith(b, .25) / (4 * a * b));
        pdf = (1 - q) * pdf + q * dc * jac;
    }
    return {f, pdf};
}
inline V sample_half(V n, double ax, double ay, RNG &rng, bool gtr1 = false) {
    double u = rng.get(), phi = 2 * PI * rng.get();
    if (gtr1) {
        double k = ax * ax - 1;
        double z2 = clamp(std::expm1(u * std::log1p(k)) / k);
        return local(n,
                     V(std::sqrt(1 - z2) * std::cos(phi), std::sqrt(1 - z2) * std::sin(phi), std::sqrt(z2)));
    }
    double t = std::sqrt(u / (1 - u));
    return norm(local(n, V(ax * t * std::cos(phi), ay * t * std::sin(phi), 1)));
}
// First return from a rough dielectric interface over a pigmented substrate.
// Snell angles determine optical path lengths, with no lateral ray displacement.
inline double internalCos(double mu, double eta) { return std::sqrt(1 - (1 - mu * mu) / (eta * eta)); }
inline double dielectric(double mu, double eta) {
    double t = internalCos(mu, eta);
    return .5 * (sq((mu - eta * t) / (mu + eta * t)) + sq((t - eta * mu) / (t + eta * mu)));
}
inline double interfaceProb(const Material &m, double mu) {
    return clamp(.22 + .65 * dielectric(mu, m.ior), .22, .9);
}
inline BSDF evaluate(const Material &m, V n, V wo, V wi) {
    double a = dot(n, wo), b = dot(n, wi);
    if (a <= 0 || b <= 0)
        return {};
    BSDF substrate = m.principled ? principled_eval(m, n, wo, wi) : legacy_eval(m, n, wo, wi);
    if (m.thickness <= 0)
        return substrate;
    double path = m.thickness * (1 / internalCos(a, m.ior) + 1 / internalCos(b, m.ior));
    V beer;
    for (int i = 0; i < 3; ++i)
        beer[i] = std::exp(-path * m.absorption[i]);
    double through = (1 - dielectric(a, m.ior)) * (1 - dielectric(b, m.ior));
    V h = norm(wo + wi);
    double c = clamp(dot(h, wo)), nh = clamp(dot(h, n));
    double alpha = sq(m.coatRoughness), d = ggxD(nh, alpha), p = interfaceProb(m, a);
    double top = dielectric(c, m.ior) * d * smith(a, alpha) * smith(b, alpha) / (4 * a * b);
    return {V(top) + substrate.f * beer * through,
            (1 - p) * substrate.pdf + p * d * nh / std::max(4 * c, 1e-12)};
}
inline V sample_bsdf(const Material &m, V n, V wo, RNG &rng) {
    // Below-surface reflections are null samples. Resampling would bias the PDF.
    if (m.thickness > 0 && rng.get() < interfaceProb(m, dot(n, wo))) {
        double a = sq(m.coatRoughness);
        return reflect(-wo, sample_half(n, a, a, rng));
    }
    if (!m.principled)
        return legacy_sample(m, n, wo, rng);
    if (m.clearcoat > 0 && rng.get() < coatProb(m))
        return reflect(-wo, sample_half(n, coatAlpha(m), 0, rng, true));
    if (rng.get() >= specProb(m))
        return cosine(n, rng);
    Frame frame(m, n);
    return reflect(-wo, sample_half(n, frame.ax, frame.ay, rng));
}
} // namespace pt
