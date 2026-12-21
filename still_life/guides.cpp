#define main still_life_entry
#include "main.cpp"
#undef main
int main(int argc, char **argv) {
    omp_set_num_threads(16);
    Lights l;
    int style = argc > 4 ? std::stoi(argv[4]) : 0;
    auto scene = setup(l, true, true, style);
    int w = argc > 1 ? std::stoi(argv[1]) : 3840, h = argc > 2 ? std::stoi(argv[2]) : 2160;
    std::string prefix = argc > 3 ? std::string("output/") + argv[3] + "_guide_" : "output/guide_";
    Image normal(w, h), albedo(w, h), depth(w, h);
    auto cam = camera(style);
    V o = cam.eye, target = cam.target, forward = norm(target - o), right = norm(cross(forward, V(0, 1, 0))),
      up = cross(right, forward);
    double scale = std::tan(cam.fov * PI / 360);
#pragma omp parallel for schedule(dynamic, 1)
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            V d = norm(forward + right * ((2 * (x + .5) / w - 1) * double(w) / h * scale) +
                       up * ((1 - 2 * (y + .5) / h) * scale));
            Hit hit;
            if (scene.intersect({o, d}, hit)) {
                normal.at(x, y) = hit.n;
                albedo.at(x, y) = at_surface(scene.materials[hit.material], hit.p).color;
                depth.at(x, y) = V(hit.t);
            }
        }
    normal.pfm(prefix + "normal.pfm");
    albedo.pfm(prefix + "albedo.pfm");
    depth.pfm(prefix + "depth.pfm");
}
