#include "renderer.h"
#include "techniques.h"
#include "checks.h"
#include "demos.h"
using namespace studio;
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
bool running = true;
LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (ImGui_ImplWin32_WndProcHandler(w, m, a, b))
        return 1;
    if (m == WM_CLOSE) {
        running = false;
        return 0;
    }
    if (m == WM_GETMINMAXINFO) {
        ((MINMAXINFO *)b)->ptMinTrackSize = {1080, 640};
        return 0;
    }
    return DefWindowProcW(w, m, a, b);
}
std::string root = "output/studio/";
std::string stamp() {
    return std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::system_clock::now().time_since_epoch())
                              .count());
}
void capture(std::string path, int w, int h) {
    std::vector<unsigned char> rgb(w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
    for (int y = 0; y < h / 2; y++)
        std::swap_ranges(rgb.begin() + y * w * 3, rgb.begin() + (y + 1) * w * 3,
                         rgb.begin() + (h - 1 - y) * w * 3);
    viewer::png(path, w, h, rgb);
}
int main(int argc, char **argv) try {
    wchar_t module[32768];
    if (GetModuleFileNameW(nullptr, module, 32768))
        std::filesystem::current_path(
            std::filesystem::path(module).parent_path().parent_path().parent_path());
    bool test = argc > 1 && std::string(argv[1]) == "--test";
    if (test)
        root += "checks/";
    std::filesystem::create_directories(root + "scenes");
    std::filesystem::create_directories(root + "exports");
    SetProcessDPIAware();
    CoInitialize(nullptr);
    WNDCLASSW wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"UmbraStudio";
    RegisterClassW(&wc);
    HWND hwnd =
        CreateWindowW(wc.lpszClassName, L"UMBRA   /   Black Hole Studio", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                      CW_USEDEFAULT, 1480, 900, nullptr, nullptr, wc.hInstance, nullptr);
    if (!hwnd)
        throw std::runtime_error("Cannot create studio window");
    gpu::Context g(hwnd);
    ImGui::CreateContext();
    auto &io = GetIO();
    io.IniFilename = nullptr;
    io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/msyh.ttc", 17, nullptr,
                                 io.Fonts->GetGlyphRangesChineseFull());
    theme();
    ImGui_ImplWin32_InitForOpenGL(hwnd);
    ImGui_ImplOpenGL3_Init("#version 430");
    const bool reel = argc > 1 && std::string(argv[1]) == "--reel";
    const bool stills = reel || (argc > 1 && std::string(argv[1]) == "--stills");
    bool demoBench = argc > 1 && std::string(argv[1]) == "--demo-bench";
    if (!test && !stills && !demoBench)
        ShowWindow(hwnd, SW_MAXIMIZE);
    Renderer r(g);
    if (demoBench) {
        benchmarkDemos(r, root);
        return 0;
    }
    if (stills) {
        if (argc < 6)
            throw std::runtime_error("--stills width height rounds scene.json [...]");
        int w = std::stoi(argv[2]), h = std::stoi(argv[3]), rounds = std::stoi(argv[4]);
        if (w < 64 || h < 64 || w > 4096 || h > 4096 || rounds < 1 || rounds > 512)
            throw std::runtime_error("Invalid still dimensions or sample count");
        r.resize(w, h);
        std::ofstream stream;
        std::vector<unsigned char> rgb;
        if (reel) {
            if (argc < 7 || std::filesystem::path(argv[5]).extension() != ".rgb")
                throw std::runtime_error("--reel width height rounds output.rgb scene.json [...]");
            stream.exceptions(std::ios::failbit | std::ios::badbit);
            stream.open(argv[5], std::ios::binary);
            rgb.resize(w*h*3);
        }
        for (int i = reel ? 6 : 5; i < argc; ++i) {
            Settings scene;
            std::filesystem::path path(argv[i]);
            if (path.extension() != ".json" || !scene.load(path.string()))
                throw std::runtime_error("Invalid scene: " + path.string());
            r.slots[0].count = 0;
            for (int j = 0; j < rounds; ++j)
                r.draw(scene, 0, rounds);
            if (reel) {
                glBindTexture(GL_TEXTURE_2D, r.slots[0].tex);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glGetTexImage(GL_TEXTURE_2D, 0, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
                glBindTexture(GL_TEXTURE_2D, g.skyTexture);
                stream.write(reinterpret_cast<const char *>(rgb.data()), rgb.size());
                if ((i-5)%24==0) std::cout << i-5 << " frames" << std::endl;
                continue;
            }
            r.save(0, path.replace_extension().string(), false);
            std::cout << "Rendered " << path.string() << std::endl;
        }
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--materials") {
        Settings a, b;
        Lab compare;
        compare.active = Group;
        std::filesystem::create_directories(root + "materials");
        a.preset(6);
        r.resize(768, 432);
        double ms[2] = {};
        for (int i = 0; i < 96; i++) {
            a.time = i / 24.f;
            Settings original = a;
            compare.pair(original, b, a);
            for (int j = 0; j < 2; j++) {
                r.draw(j ? b : a, j, 1);
                ms[j] += r.slots[j].ray + r.slots[j].optics;
                r.save(j, root + "materials/" + (j ? "old" : "new") + std::to_string(i), false);
            }
        }
        std::cout << "768x432 2 spp new " << ms[0] / 96 << " old " << ms[1] / 96 << " ms\n";
        return 0;
    }
    if (test)
        tests(r, root);
    Settings a, b;
    b = a;
    bool play = false, ab = false, hide = false, autoQuality = test;
    Lab lab;
    bool advanced = true;
    int quality = 1, slot = 1, frame = 0, preset = 0, view = 0, demo = 0,
        target = 16;
    float split = .5;
    std::string message = "左键环绕    右键转向    滚轮变焦    Tab 隐藏面板";
    auto selectDemo = [&](int id) {
        a = demoScene(id);
        demo = id;
        preset = id == 0 ? 16 : 8 + id;
        view = 5;
        lab.finish(ab);
        ab = autoQuality = false;
        b = a;
        play = true;
        message = "1–6 切换 Demo    R 复位    空格 暂停    Tab 隐藏面板    左键环绕    右键转向";
    };
    if (!test)
        selectDemo(0);
    while (running) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running)
            break;
        if (IsIconic(hwnd)) {
            Sleep(60);
            continue;
        }
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplWin32_NewFrame();
        if (test) {
            if (frame >= 39 && frame < 51)
                io.AddKeyEvent(ImGuiKey(ImGuiKey_1 + (frame - 39) / 2), frame % 2 == 1);
            if (frame == 51)
                io.AddKeyEvent(ImGuiKey_R, true);
            if (frame == 35 || frame == 36)
                io.AddKeyEvent(ImGuiKey_Space, frame == 35);
            if (frame == 37 || frame == 38)
                io.AddKeyEvent(ImGuiKey_Tab, frame == 37);
        }
        NewFrame();
        if (play && frame > 0)
            a.time += std::min(.1f, io.DeltaTime);
        if (!io.WantTextInput) {
            for (int i = 0; i < 6; ++i)
                if (IsKeyPressed(ImGuiKey(ImGuiKey_1 + i), false) ||
                    IsKeyPressed(ImGuiKey(ImGuiKey_Keypad1 + i), false))
                    selectDemo(i + 1);
            if (IsKeyPressed(ImGuiKey_R, false)) {
                bool wasPlaying = play;
                selectDemo(demo);
                play = wasPlaying;
            }
            if (IsKeyPressed(ImGuiKey_Escape, false))
                lab.finish(ab);
            if (IsKeyPressed(ImGuiKey_Tab, false))
                hide = !hide;
            if (IsKeyPressed(ImGuiKey_Space, false))
                play = !play;
        }
        auto [w, h] = io.DisplaySize;
        SetNextWindowPos({0, 0});
        SetNextWindowSize({w, h});
        Begin("Studio", nullptr,
              ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                  ImGuiWindowFlags_NoBringToFrontOnFocus);
        bool save = false, hi = false, grid = false;
        if (!hide) {
            TextColored(gold, "U M B R A");
            SameLine();
            TextColored(muted, " /  STUDIO    ");
            SameLine();
            SetNextItemWidth(148);
            if (Combo("##scene", &preset,
                      "默认深空\0Umbra "
                      "原版\0物理薄盘\0经典发光盘\0细胞纹理\0剪切流\0湍流近景\0柔和金环\0自定义场景\0"
                      "Demo 1\0Demo 2\0Demo 3\0Demo 4\0Demo 5\0Demo 6\0上次退出时的场景\0启动画面\0")) {
                if (preset == 16) {
                    selectDemo(0);
                } else if (preset == 15) {
                    lab.finish(ab);
                    ab = autoQuality = false;
                    if (!a.load(root + "scenes/latest.json"))
                        message = "没有可读取的退出存档";
                    preset = 8;
                    view = 5;
                } else if (preset >= 9) {
                    selectDemo(preset - 8);
                } else if (preset < 8) {
                lab.finish(ab);
                autoQuality = true;
                a.preset(preset);
                view = preset == 1 || preset >= 6 ? 5 : 0;
                if (preset == 7)
                    play = false;
                }
            }
            SameLine();
            SetNextItemWidth(140);
            if (Combo("##view", &view, "经典全景\0倾斜近景\0低角掠射\0高角俯视\0临界光环\0自定义机位\0") &&
                view < 5)
                a.camera(view);
            SameLine();
            SetNextItemWidth(146);
            Combo("##quality", &quality, "流畅   768\0标准   1280\0精细   1920\0");
            SameLine();
            if (Button("锁定 A")) {
                lab.finish(ab);
                b = a;
                ab = true;
            }
            SameLine();
            if (Checkbox("A/B", &ab))
                lab.finish(ab);
            SameLine();
            if (Button("导出 PNG"))
                save = true;
            SameLine();
            if (Button("导出 4K"))
                hi = true;
            Separator();
        }
        float panel = hide ? 0 : 340;
        auto origin = GetCursorScreenPos();
        float areaW = w - panel - 32, areaH = h - origin.y - (hide ? 12 : 118);
        float vw = std::min(areaW, areaH * 16 / 9), vh = vw * 9 / 16;
        ImVec2 p(origin.x + (areaW - vw) * .5f, origin.y + (areaH - vh) * .5f);
        if (!hide) {
            SetCursorScreenPos({w - panel, origin.y});
            BeginChild("parameters", {panel - 12, h - origin.y - 10}, ImGuiChildFlags_AlwaysUseWindowPadding);
            if (Button(advanced ? "盘面材质  /  当前" : "盘面材质", {145, 0}))
                advanced = true;
            SameLine();
            if (Button(advanced ? "参数与存档" : "参数与存档  /  当前", {145, 0})) {
                advanced = false;
                lab.finish(ab);
            }
            Separator();
            if (autoQuality) {
                a.bundle = a.ewa = 1;
                a.boost = quality == 0 ? 3 : quality == 1 ? 6 : 12;
                a.shutter = .018f;
            }
            auto before = a;
            if (advanced)
                lab.panel(a, play, ab, split);
            else {
                SetNextItemWidth(68);
                SliderInt("槽位", &slot, 1, 9, "%d", ImGuiSliderFlags_AlwaysClamp);
                std::string path = root + "scenes/slot" + std::to_string(slot) + ".json";
                SameLine();
                if (Button("保存")) {
                    a.save(path);
                    message = path;
                }
                SameLine();
                if (Button("读取")) {
                    message = a.load(path) ? path : "槽位为空或配置无效";
                    preset = 8;
                    view = 5;
                }
                SameLine();
                if (Button("重置")) {
                    if (preset >= 9)
                        selectDemo(demo);
                    else {
                        a = Settings{};
                        preset = view = 0;
                    }
                }
                Checkbox("自动画质", &autoQuality);
                inspector(a);
                section("输出与比较");
                SliderInt("累积轮数", &target, 1, 64, "%d", ImGuiSliderFlags_AlwaysClamp);
                if (Button("导出四种色调映射"))
                    grid = true;
                TextWrapped("PNG 和线性 PFM 保存在 output/studio/exports。");
            }
            if (before.bundle != a.bundle || before.ewa != a.ewa || before.boost != a.boost ||
                before.shutter != a.shutter)
                autoQuality = false;
            EndChild();
            SetCursorScreenPos({14, h - 104});
            if (Button(play ? "暂停" : "播放"))
                play = !play;
            SameLine();
            SetNextItemWidth(areaW - 185);
            if (SliderFloat("##time", &a.time, 0, std::max(30.f, a.time), "%.3f s",
                            ImGuiSliderFlags_AlwaysClamp))
                play = false;
            SameLine();
            TextColored(muted, "%.1f FPS", io.Framerate);
            auto &s = r.slots[0];
            Text("B  %d x %d    %d spp x %d    GPU   %.2f ms    光学   %.2f ms", r.w, r.h, r.spp, s.count,
                 s.ray, s.optics);
            if (ab) {
                SameLine();
                TextColored(gold, "    A   %.2f + %.2f ms", r.slots[1].ray, r.slots[1].optics);
            }
            if (lab.active >= 0) {
                TextColored(gold, "%s   A 关闭   /   B 开启    GPU 差值 %+.3f ms  (%d 轮)    Esc 退出",
                            effects[lab.active].title, lab.samples ? lab.mean : 0., lab.samples);
            } else
                TextColored(muted, "%s",
                            ab ? "拖动分界线   Shift + 左键环绕   按住 F 查看 A   共享时间、机位、曝光与种子"
                               : message.c_str());
        }
        SetCursorScreenPos(p);
        InvisibleButton("canvas", {vw, vh},
                        ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        if (IsItemHovered() && io.MouseWheel != 0) {
            view = 5;
            a.fov = std::clamp(a.fov * std::pow(.91f, io.MouseWheel), 3.f, 90.f);
        }
        if (IsItemActive()) {
            float dx = io.MouseDelta.x, dy = io.MouseDelta.y;
            if (!ab || io.KeyShift || IsMouseDown(1))
                view = 5;
            if (IsMouseDown(1)) {
                a.yaw = std::clamp(a.yaw + dx * .05f, -60.f, 60.f);
                a.pitch = std::clamp(a.pitch + dy * .05f, -60.f, 60.f);
            } else if (ab && !io.KeyShift)
                split = std::clamp((io.MousePos.x - p.x) / vw, 0.f, 1.f);
            else {
                a.inclination = std::clamp(a.inclination + dy * .12f, .1f, 89.f);
                a.azimuth = std::remainder(a.azimuth + dx * .15f, 360.f);
            }
        }
        if (test && frame == 18) {
            a.preset(6);
            preset = 6;
            view = 5;
            lab.start(Group, play, ab, split);
        }
        int width = quality == 0 ? 768 : quality == 1 ? 1280 : 1920;
        r.spp = quality == 0 ? 1 : quality == 1 ? 2 : 4;
        Settings right = a, left = b;
        auto qualityDefaults = [&](Settings &s) {
            if (!autoQuality)
                return;
            s.bundle = s.ewa = 1;
            s.boost = quality == 0 ? 3 : quality == 1 ? 6 : 12;
            s.shutter = .018f;
        };
        qualityDefaults(right);
        qualityDefaults(left);
        if (lab.active >= 0) {
            Settings source = right;
            lab.pair(source, left, right);
            if (lab.active == Motion)
                r.spp = std::max(4, r.spp);
        }
        for (auto &slotData : r.slots)
            if (slotData.spp != r.spp)
                slotData.count = 0;
        if (hi || grid) {
            play = false;
            r.resize(hi ? 3840 : width, hi ? 2160 : width * 9 / 16);
            for (int i = 0; i < target; i++)
                r.draw(right, 0, target);
            std::string base = root + "exports/" + stamp();
            r.save(0, base);
            if (grid)
                for (int i = 0; i < 4; i++) {
                    auto x = right;
                    x.tone = i;
                    r.draw(x, 0, target);
                    r.save(0, base + "_" + std::to_string(i), false);
                }
            message = base;
        }
        r.resize(width, width * 9 / 16);
        int rounds = play ? 1 : target;
        if (ab) {
            static_cast<View &>(left) = right;
            left.seed = right.seed;
            left.ev = right.ev;
            if (r.changed(right, 0) || r.changed(left, 1) || r.slots[0].count != r.slots[1].count)
                r.slots[0].count = r.slots[1].count = 0;
        }
        if (lab.active >= 0) {
            auto &A = r.slots[1];
            auto &B = r.slots[0];
            if (!lab.samples) {
                A.count = B.count = 0;
            }
            bool measuring = B.count < rounds;
            if (B.count == 0)
                lab.samples = 0;
            // Alternate issue order to reduce clock and cache bias.
            if (B.count % 2) {
                r.draw(left, 1, rounds);
                r.draw(right, 0, rounds);
            } else {
                r.draw(right, 0, rounds);
                r.draw(left, 1, rounds);
            }
            if (measuring)
                lab.record(B.optics - A.optics +
                           (lab.active >= Scatter && lab.active < Total ? 0 : B.ray - A.ray));
        } else {
            r.draw(right, 0, rounds);
            if (ab)
                r.draw(left, 1, rounds);
        }
        if (save) {
            message = root + "exports/" + stamp();
            r.save(0, message);
            if (ab)
                r.save(1, message + "_A");
        }
        auto dl = GetWindowDrawList();
        dl->AddImage(r.slots[0].tex, p, {p.x + vw, p.y + vh});
        if (ab) {
            float fraction = IsKeyDown(ImGuiKey_F) ? 1.f : split;
            float cut = p.x + fraction * vw;
            dl->AddImage(r.slots[1].tex, p, {cut, p.y + vh}, {0, 0}, {fraction, 1});
            dl->AddLine({cut, p.y}, {cut, p.y + vh}, IM_COL32(255, 191, 96, 210), 2);
            dl->AddText({p.x + 12, p.y + 10}, IM_COL32_WHITE, lab.active >= 0 ? "A  关闭" : "A");
            if (fraction < 1)
                dl->AddText({p.x + vw - (lab.active >= 0 ? 72 : 24), p.y + 10}, IM_COL32_WHITE,
                            lab.active >= 0 ? "B  开启" : "B");
        }
        End();
        Render();
        glViewport(0, 0, w, h);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(GetDrawData());
        if (test && (frame == 16 || frame == 34))
            capture(root + (ab ? "ab.png" : "ui.png"), w, h);
        SwapBuffers(g.dc);
        frame++;
        if (test && frame == 39) {
            if (!play || !hide || a.time <= 0 || r.slots[0].count != r.slots[1].count)
                throw std::runtime_error("Keyboard or A/B sync test failed");
            std::cout << "PASS keyboard playback, Tab and A/B sync\n";
        }
        if (test && frame >= 40 && frame <= 52 && frame % 2 == 0) {
            int id = std::min(6, (frame - 38) / 2);
            auto ref = demoScene(id);
            if (demo != id || preset != 8 + id || ab || autoQuality || !play ||
                ref.time != a.time || ref.shutter != a.shutter || ref.fov != a.fov || ref.hybrid != a.hybrid)
                throw std::runtime_error("Demo hotkey or reset failed");
        }
        if (test && frame == 52) {
            std::cout << "PASS Demo 1-6 and reset\n";
            selectDemo(0);
            auto ref = demoScene(0);
            if (demo != 0 || preset != 16 || autoQuality || ab || !play ||
                ref.time != a.time || ref.fov != a.fov || ref.ev != a.ev)
                throw std::runtime_error("Startup scene failed");
            std::cout << "PASS startup scene\n";
            break;
        }
        if (!play && r.slots[0].count >= target)
            Sleep(12);
    }
    if (!test)
        a.save(root + "scenes/latest.json");
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    return 0;
} catch (std::exception &e) {
    std::cerr << e.what() << std::endl;
    return 1;
}
