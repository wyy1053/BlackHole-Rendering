#define main still_life_entry
#include "main.cpp"
#undef main

// Integrate the BRDF and its directional PDF independently of the sampler.
// A rejected microfacet direction carries zero contribution and probability mass.
void check_material(std::ostream &out, const char *name, const Material &m) {
    const V n(0, 1, 0), wo = norm(V(.55, .72, .35));
    constexpr int rows = 600, cols = 1200, N = 250000;
    V integral;
    double mass = 0;
    for (int y = 0; y < rows; ++y) {
        double theta = (y + .5) * PI / (2 * rows), r = std::sin(theta), mu = std::cos(theta);
        double dw = r * PI * PI / (rows * cols);
        for (int x = 0; x < cols; ++x) {
            double phi = (x + .5) * 2 * PI / cols;
            V wi(r * std::cos(phi), mu, r * std::sin(phi));
            BSDF b = evaluate(m, n, wo, wi);
            if (!finite(b.f) || maxc(-b.f) > 0 || !(b.pdf >= 0) || !std::isfinite(b.pdf))
                throw std::runtime_error("Invalid BSDF");
            if (x % 47 == 0 && length(b.f - evaluate(m, n, wi, wo).f) > 1e-7 * (1 + length(b.f)))
                throw std::runtime_error("Reciprocity regression");
            integral += b.f * (mu * dw);
            mass += b.pdf * dw;
        }
    }
    RNG rng(9127);
    int accepted = 0;
    V sum, sum2;
    for (int i = 0; i < N; ++i) {
        V wi = sample_bsdf(m, n, wo, rng);
        if (!finite(wi) || std::abs(length(wi) - 1) > 1e-8)
            throw std::runtime_error("Bad direction");
        if (dot(wi, n) <= 0)
            continue;
        ++accepted;
        BSDF b = evaluate(m, n, wo, wi);
        if (!(b.pdf > 0))
            throw std::runtime_error("Missing PDF");
        V weight = b.f * (dot(wi, n) / b.pdf);
        if (!finite(weight))
            throw std::runtime_error("Bad sample weight");
        sum += weight;
        sum2 += weight * weight;
    }
    V mean = sum / N, var = sum2 / N - mean * mean;
    double rate = double(accepted) / N;
    out << name << " integral=" << lum(integral) << " sampled=" << lum(mean) << " pdfMass=" << mass
        << " validRate=" << rate << "\n";
    if (maxc(integral) > 1.001 || mass > 1.001 || mass < .5 || std::abs(mass - rate) > .004)
        throw std::runtime_error("Energy or PDF mass regression");
    for (int i = 0; i < 3; ++i)
        if (std::abs(mean[i] - integral[i]) > .0001 + 5 * std::sqrt(std::max(0., var[i]) / N))
            throw std::runtime_error("Material sampling mismatch");
}
int main() {
    omp_set_num_threads(8);
    Lights l;
    auto s = setup(l);
    Environment env(studio(), 0);
    std::ofstream f("output/validation.txt");
    std::vector<Ray> rays;
    RNG rng(832);
    for (int i = 0; i < 20000; ++i)
        rays.push_back({V(4.2, 3, 7.6), norm(V((rng.get() - .5) * 7, -rng.get() * 4, -8)), rng.get()});
    std::vector<double> ref;
    for (auto r : rays) {
        Hit h;
        s.intersect(r, h);
        ref.push_back(h.t);
    }
    for (bool sah : {true, false}) {
        sah_enabled = sah;
        s.build();
        auto start = std::chrono::steady_clock::now();
        double sum = 0;
        for (int rep = 0; rep < 5; ++rep)
            for (size_t i = 0; i < rays.size(); ++i) {
                Hit h;
                s.intersect(rays[i], h);
                if (std::abs(h.t - ref[i]) > 1e-8)
                    throw std::runtime_error("median/SAH mismatch");
                sum += std::min(h.t, 1000.);
            }
        f << (sah ? "SAH" : "Median") << " 100000 queries seconds="
          << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()
          << " checksum=" << sum << "\n";
    }
    double means[2], variances[2];
    int index = 0;
    for (bool mis : {true, false}) {
        mis_enabled = mis;
        double sum = 0, sum2 = 0;
        int N = 300000;
#pragma omp parallel for reduction(+ : sum, sum2)
        for (int i = 0; i < N; ++i) {
            RNG r(12345 + i * 104729ULL);
            double v = lum(trace({V(.1, 1.2, 4), norm(V(.1, .45, .9) - V(.1, 1.2, 4))}, s, env, l, r));
            sum += v;
            sum2 += v * v;
        }
        double mean = sum / N, var = (sum2 / N - mean * mean);
        means[index] = mean;
        variances[index++] = var;
        f << (mis ? "MIS" : "BSDF-only") << " N=" << N << " mean=" << mean << " variance=" << var
          << " stderr=" << std::sqrt(var / N) << "\n";
    }
    if (std::abs(means[0] - means[1]) > 5 * std::sqrt((variances[0] + variances[1]) / 300000))
        throw std::runtime_error("MIS mean consistency regression");
    if (variances[0] >= variances[1])
        throw std::runtime_error("MIS variance regression");
    f << "PASS mean consistency within 5 standard errors; MIS variance reduced\n";
    for (auto &m : s.materials) {
        if (m.texture == 2) {
            check_material(f, "both-glaze", m);
            auto bare = m;
            bare.thickness = 0;
            check_material(f, "principled-bare", bare);
            auto layer = m;
            layer.principled = false;
            check_material(f, "layered-legacy", layer);
            V n(0, 1, 0);
            auto thick = m;
            thick.thickness *= 2;
            if (maxc(evaluate(thick, n, n, n).f - evaluate(m, n, n, n).f) >= 0)
                throw std::runtime_error("Absorption must increase with thickness");
        } else if (m.texture == 1)
            check_material(f, "wood", m);
        else if (m.anisotropy > .8)
            check_material(f, "brushed-metal", m);
        else if (m.clearcoat > 0)
            check_material(f, "porcelain", m);
        else if (m.sheen > 0)
            check_material(f, "cloth", m);
    }
    f << "PASS 7 material probes, reciprocity, directional energy, PDF mass, RGB means, attenuation\n";
    std::cout << "Wrote output/validation.txt\n";
}
