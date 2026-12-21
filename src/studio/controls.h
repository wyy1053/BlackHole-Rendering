#pragma once
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_opengl3.h"
namespace studio {
using namespace ImGui;
const ImVec4 gold(1, .72, .35, 1), muted(.56, .63, .7, 1);
void theme() {
    auto &s = GetStyle();
    s.FrameRounding = 5;
    s.WindowRounding = 0;
    s.GrabRounding = 4;
    s.ScrollbarSize = 9;
    s.WindowPadding = {14, 12};
    s.FramePadding = {8, 5};
    s.ItemSpacing = {8, 7};
    auto c = s.Colors;
    c[ImGuiCol_WindowBg] = {.052, .063, .08, 1};
    c[ImGuiCol_ChildBg] = {.075, .09, .113, 1};
    c[ImGuiCol_FrameBg] = {.13, .155, .19, 1};
    c[ImGuiCol_Button] = c[ImGuiCol_FrameBg];
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_FrameBgHovered] = {.22, .27, .33, 1};
    c[ImGuiCol_ButtonActive] = c[ImGuiCol_FrameBgActive] = {.35, .26, .16, 1};
    c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = c[ImGuiCol_SliderGrabActive] = gold;
    c[ImGuiCol_Header] = {.15, .19, .24, 1};
    c[ImGuiCol_HeaderHovered] = {.28, .33, .39, 1};
    c[ImGuiCol_Separator] = {.2, .23, .27, 1};
}
void section(const char *name) {
    Spacing();
    TextColored(gold, "%s", name);
    Separator();
}
void toggle(const char *name, float &v) {
    bool b = v != 0;
    if (Checkbox(name, &b))
        v = b;
}
void slider(const char *name, float &v, float lo, float hi, const char *format = "%.2f") {
    SliderFloat(name, &v, lo, hi, format, ImGuiSliderFlags_AlwaysClamp);
}
void number(const char *name, float &v, int lo, int hi) {
    int n = int(v);
    if (SliderInt(name, &n, lo, hi, "%d", ImGuiSliderFlags_AlwaysClamp))
        v = n;
}
void choice(const char *name, float &v, const char *list) {
    int n = int(v);
    if (Combo(name, &n, list))
        v = n;
}
void inspector(Settings &a) {
    PushItemWidth(GetContentRegionAvail().x * .62f);
    if (CollapsingHeader("场景   /   Scene", ImGuiTreeNodeFlags_DefaultOpen)) {
        float old = a.model;
        choice("盘面", a.model, "Umbra\0物理薄盘\0经典发光盘\0细胞纹理\0剪切流\0");
        if (old != a.model && a.model == 1)
            a.spectral = 1;
        slider("发光强度", a.gain, 0, 6);
        slider("旋转速度", a.speed, 0, a.model == 0 ? 5 : 40);
        slider("内缘 Rs", a.inner, 1.56, 6);
        slider("外缘 Rs", a.outer, 7, 80);
        choice("背景", a.sky, "稀疏恒星\0银河 ESO\0冷蓝星河\0纯黑\0经纬网格\0暗红星云\0");
        if (a.sky == 1 || a.sky == 2 || a.sky == 5)
            slider("银河亮度", a.diffuse, 0, 4);
        if (a.sky < 3 || a.sky == 5) {
            toggle("独立恒星", a.stars);
            if (a.stars)
                slider("星点亮度", a.power, 0, 5);
            slider("天球经度", a.longitude, 0, 1);
            number("随机种子", a.seed, 0, 999);
        }
    }
    if (CollapsingHeader("辐射   /   Radiation", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (a.model == 0)
            toggle("Umbra 原版配色", a.original);
        toggle("多普勒", a.doppler);
        SameLine();
        toggle("引力红移", a.gravity);
        toggle("黑体光谱 LUT", a.spectral);
        if (a.model == 1 || a.spectral)
            slider("温度 K", a.temp, 2000, 20000, "%.0f");
        if (a.model == 1)
            slider("光学厚度", a.tau, 0, 12);
        if (a.model == 0 && a.original && !a.spectral)
            TextColored(muted, "原版配色使用经验增亮，忽略引力红移");
    }
    if (CollapsingHeader("光学   /   Optics", ImGuiTreeNodeFlags_DefaultOpen)) {
        choice("映射", a.tone, "ACES fitted\0AgX base\0Reinhard\0Linear\0");
        slider("曝光 EV", a.ev, -6, 5);
        slider("散射 PSF", a.scatter, 0, .6);
        slider("Bloom", a.bloom, 0, 1);
        slider("衍射", a.diffraction, 0, 1);
        if (a.diffraction)
            slider("衍射半径", a.spread, .2, 5);
        slider("冷暖", a.warmth, -1, 1);
        slider("饱和度", a.saturation, 0, 2);
        slider("暗角", a.vignette, 0, .6);
    }
    if (CollapsingHeader("采样   /   Sampling", ImGuiTreeNodeFlags_DefaultOpen)) {
        toggle("光束微分", a.bundle);
        SameLine();
        BeginDisabled(!a.bundle);
        toggle("EWA 星图", a.ewa);
        EndDisabled();
        number("临界加采", a.boost, 0, 32);
        slider("盘面快门", a.shutter, 0, .08, "%.3f");
        choice("诊断视图", a.debug, "最终画面\0采样分布\0光束面积\0频移贡献\0");
    }
    if (CollapsingHeader("相机   /   Camera")) {
        slider("仰角", a.inclination, .1, 89);
        slider("方位", a.azimuth, -180, 180);
        slider("距离 Rs", a.distance, 6, 80);
        slider("视场", a.fov, 3, 90);
        slider("横滚", a.roll, -180, 180);
        slider("偏航", a.yaw, -60, 60);
        slider("俯仰", a.pitch, -60, 60);
    }
    PopItemWidth();
}
} // namespace studio
