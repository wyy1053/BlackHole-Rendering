#pragma once
#include "controls.h"
namespace studio {
enum Effect {
    Hybrid,
    Flow,
    Waves,
    Heating,
    Relief,
    Mist,
    Delay,
    Doppler,
    Redshift,
    Spectrum,
    Beam,
    Ewa,
    Adaptive,
    Motion,
    Scatter,
    Bloom,
    Diffraction,
    Tone,
    Total,
    Group = Total
};
struct Technique {
    const char *title;
    float Settings::*field;
    float level;
};
constexpr Technique effects[] = {{"混合光谱", &Settings::hybrid, .9f},
                                 {"旋涡流场输运", &Settings::flow, .92f},
                                 {"小波细节", &Settings::waves, 1.2f},
                                 {"加热与冷却", &Settings::heating, 1.25f},
                                 {"光球起伏", &Settings::relief, .024f},
                                 {"体积散射", &Settings::mist, .045f},
                                 {"光行时延迟", &Settings::delay, .06f},
                                 {"多普勒增亮", &Settings::doppler, 1},
                                 {"引力红移", &Settings::gravity, 1},
                                 {"黑体光谱", &Settings::spectral, 1},
                                 {"光束微分", &Settings::bundle, 1},
                                 {"EWA 星图过滤", &Settings::ewa, 1},
                                 {"临界自适应采样", &Settings::boost, 12},
                                 {"盘面运动模糊", &Settings::shutter, .045f},
                                 {"光学散射 PSF", &Settings::scatter, .2f},
                                 {"辉光 Bloom", &Settings::bloom, .28f},
                                 {"光圈衍射", &Settings::diffraction, .5f},
                                 {"色调映射", &Settings::tone, 0},
                                 {"整组材质", nullptr, 0}};
static_assert(sizeof(effects) / sizeof(*effects) == Total + 1);
struct Lab {
    int active = -1, samples = 0;
    float levels[Total];
    double mean = 0;
    Lab() {
        for (int i = 0; i < Total; i++)
            levels[i] = effects[i].level;
    }
    static bool enabled(const Settings &s, int i) {
        float v = s.*effects[i].field;
        return i == Tone ? v != 3 : v > 0;
    }
    void set(Settings &s, int i, bool on) {
        float &v = s.*effects[i].field;
        if (enabled(s, i))
            levels[i] = v;
        v = on ? levels[i] : (i == Tone ? 3 : 0);
    }
    void bulk(Settings &s, int mode) {
        for (int i = 0; i < Doppler; i++)
            s.*effects[i].field = mode ? effects[i].level : 0;
        if (mode)
            s.cooling = .36f;
    }
    static bool hasMap(const Settings &s) { return s.sky == 1 || s.sky == 2 || s.sky == 5; }
    // Temporary pair. Do not save fallback sky or material changes in the user's scene.
    void pair(const Settings &scene, Settings &left, Settings &right) {
        right = scene;
        right.debug = 0;
        if (active == Group) {
            left = right;
            bulk(left, 0);
            bool any = false;
            for (int i = 0; i < Doppler; i++)
                any |= enabled(right, i);
            if (!any)
                bulk(right, 1);
            return;
        }
        if (active == Spectrum)
            right.hybrid = 0;
        if (active == Ewa || active == Beam) {
            if (!hasMap(right))
                right.sky = 1;
            if (right.diffuse == 0)
                right.diffuse = .77f;
            if (active == Ewa)
                right.bundle = 1;
        }
        if (active == Redshift)
            right.original = 0;
        if (active == Motion && right.speed == 0)
            right.speed = right.model == 0 ? 1.3f : 12.f;
        left = right;
        set(left, active, false);
        set(right, active, true);
    }
    void start(int i, bool &play, bool &ab, float &split) {
        active = i;
        play = false;
        ab = true;
        split = .5f;
        samples = 0;
    }
    void finish(bool &ab) {
        if (active >= 0)
            ab = false;
        active = -1;
        samples = 0;
    }
    void record(double delta) { mean += (delta - mean) / ++samples; }
    void panel(Settings &s, bool &play, bool &ab, float &split) {
        if (Button("原盘")) {
            finish(ab);
            bulk(s, 0);
        }
        SameLine();
        if (Button("推荐材质")) {
            finish(ab);
            bulk(s, 1);
        }
        SameLine();
        if (Button(active == Group ? "结束对比" : "整组对比")) {
            if (active == Group)
                finish(ab);
            else
                start(Group, play, ab, split);
        }
        section("吸积盘材质");
        for (int i = 0; i < Total; i++) {
            if (i == Hybrid)
                PushItemWidth(160);
            if (i == Doppler) {
                PopItemWidth();
                section("相对论与辐射");
            }
            if (i == Beam && !CollapsingHeader("画质与显示对比"))
                break;
            if (i == Scatter)
                section("镜头与显示");
            PushID(i);
            bool v = enabled(s, i);
            if (Checkbox(effects[i].title, &v)) {
                finish(ab);
                set(s, i, v);
                if (i == Spectrum)
                    s.hybrid = 0;
                if (i == Redshift && v)
                    s.original = 0;
                if (i == Beam && !v)
                    s.ewa = 0;
                if (i == Ewa && v) {
                    s.bundle = 1;
                    if (!hasMap(s))
                        s.sky = 1;
                    if (!s.diffuse)
                        s.diffuse = .77f;
                }
            }
            SameLine(GetWindowWidth() - 90);
            bool selected = active == i;
            if (selected)
                PushStyleColor(ImGuiCol_Text, gold);
            if (Button(selected ? "结束" : "对比", {64, 0})) {
                if (selected)
                    finish(ab);
                else
                    start(i, play, ab, split);
            }
            if (selected)
                PopStyleColor();
            if (i == Doppler && s.model == 0 && (!s.spectral || s.hybrid > 0)) {
                PushItemWidth(166);
                slider("增亮强度", s.beamStrength, 0, 1);
                slider("冷暖色差", s.beamTint, 0, 1);
                if (Button("柔和")) {
                    s.beamStrength = .42f;
                    s.beamTint = .28f;
                    s.doppler = 1;
                }
                SameLine();
                if (Button("原强度")) {
                    s.beamStrength = s.beamTint = 1;
                    s.doppler = 1;
                }
                PopItemWidth();
            }
            if (i < Doppler && v) {
                constexpr float caps[] = {1, 1.6, 2, 2.5, .08, .9, .18};
                slider("##amount", s.*effects[i].field, .001f, caps[i], "%.3f");
                if (i == Heating)
                    slider("冷却时间", s.cooling, .05f, 1.5f);
            }
            PopID();
        }
        Spacing();
        if (active >= 0) {
            TextColored(gold, "临时对比  /  %s", effects[active].title);
            TextWrapped("左 A 关闭，右 B 开启。勾选框表示原场景。按 Esc 退出对比。");
            if (active == Ewa || active == Beam)
                TextWrapped("使用星图背景，EWA 测试两侧均开启光束微分。");
            if (active == Redshift)
                TextWrapped("两侧均使用频移模型，跳过原版经验增亮。");
        } else {
            TextWrapped("点击对比自动暂停并分屏。强度和映射算法可在参数页调整。");
            if (s.hybrid > 0)
                TextColored(muted, "混合光谱优先，滑条控制艺术色占比");
            if (s.original && s.model == 0 && !s.spectral)
                TextColored(muted, "原版配色忽略引力红移");
            if (!hasMap(s) || !s.bundle)
                TextColored(muted, "EWA 需要星图和光束微分");
        }
    }
};
} // namespace studio
