#pragma once
// Periodic Gaussian noise minus its half-resolution reconstruction (Laplacian
// pyramid band). One tile is reused at several scales in material coordinates.
inline GLuint detailTexture(gpu::Context &gl) {
    constexpr int n = 256;
    std::vector<float> a(n * n), b(n * n / 4);
    std::mt19937 rng(813);
    std::normal_distribution<float> gaussian(0, .62f);
    for (auto &v : a)
        v = gaussian(rng);
    auto idx = [](int x, int y, int w) { return ((y + w) % w) * w + (x + w) % w; };
    for (int y = 0; y < n / 2; y++)
        for (int x = 0; x < n / 2; x++)
            for (int i = -1; i <= 1; i++)
                for (int j = -1; j <= 1; j++)
                    b[y * n / 2 + x] += a[idx(2 * x + i, 2 * y + j, n)] * (i ? 1 : 2) * (j ? 1 : 2) / 16;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++)
            for (int i = 0; i < 2; i++)
                for (int j = 0; j < 2; j++)
                    a[y * n + x] -= .25f * b[idx((x + i) / 2, (y + j) / 2, n / 2)];
    GLuint id;
    glGenTextures(1, &id);
    gl.glActiveTexture(GL_TEXTURE7);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, n, n, 0, GL_RED, GL_FLOAT, a.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl.glActiveTexture(GL_TEXTURE0);
    return id;
}
