#pragma once
// Halftime Intro & Outro (1:1 1000030120.mp4 2K27 crimson ribbon bumper) & Report (1000030016.png dual-team split card)
// Include after end_quarter.h (reuses ReportTeamStats, QuarterReportData, report_detail, and textures).
#include "end_quarter.h"
#include <atomic>
#include <cmath>

extern ImFont* g_sbMontFont;

static constexpr double kHtMaxSec = 14.0; // safety cap; dismissed automatically when HalftimeShowState_Menu_Draw stops

static constexpr double kHtOutroSec = 1.65;

struct HalftimeState {
    bool              active       = false;
    bool              outroActive  = false;
    double            outroStart   = 0.0;
    double            start        = 0.0;
    double            lastDrawSeen = 0.0;
    int               awayFga      = 0;
    int               homeFga      = 0;
    QuarterReportData data         = {};
};

struct HalftimeTexCache {
    bool          loaded      = false;
    CachedTexture awayLogo{};
    CachedTexture homeLogo{};
    CachedTexture nba{};
    CachedTexture logo2k27{};
    CachedTexture awayLeaderPic{};
    CachedTexture homeLeaderPic{};
};

inline HalftimeState     g_ht           = {};
inline HalftimeTexCache  g_htTex        = {};
inline std::atomic<bool> g_htMenuPinged{false};

inline void Halftime_Trigger(const QuarterReportData& data, int awayFga = 0, int homeFga = 0) {
    EndQuarter_Dismiss();
    Wipe_Dismiss();
    Lineup_Dismiss();
    g_htTex           = {};
    g_ht.data         = data;
    g_ht.awayFga      = awayFga;
    g_ht.homeFga      = homeFga;
    const double now  = ImGui::GetTime();
    g_ht.start        = now;
    g_ht.lastDrawSeen = now;
    g_ht.active       = true;
}

inline void Halftime_PingMenuDraw() {
    g_htMenuPinged.store(true, std::memory_order_relaxed);
}

inline void Halftime_TriggerOutro() {
    g_ht.active      = false;
    g_ht.outroStart  = ImGui::GetTime();
    g_ht.outroActive = true;
}

inline void Halftime_Dismiss() { g_ht.active = false; }

namespace halftime_detail {

inline ImU32 WithA(ImU32 col, float a) {
    const int ai = std::clamp(static_cast<int>(((col >> IM_COL32_A_SHIFT) & 0xFF) * a), 0, 255);
    return (col & 0x00FFFFFFu) | (static_cast<ImU32>(ai) << IM_COL32_A_SHIFT);
}

inline ImU32 ScaleRgb(ImU32 col, float k) {
    const int r = std::clamp(static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * k), 0, 255);
    const int g = std::clamp(static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * k), 0, 255);
    const int b = std::clamp(static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * k), 0, 255);
    return IM_COL32(r, g, b, (col >> IM_COL32_A_SHIFT) & 0xFF);
}

inline ImU32 PrimaryColor(const ReportTeamStats& tm, bool isAway) {
    // Prefer exact team primary (avoid PickTeamColors substituting yellow/gold secondary)
    if (tm.primary != 0 && ((tm.primary >> IM_COL32_A_SHIFT) & 0xFF) > 0) {
        return tm.primary | IM_COL32(0, 0, 0, 255);
    }
    return isAway ? IM_COL32(152, 0, 46, 255) : IM_COL32(36, 42, 52, 255);
}

inline void DrawCentered(ImDrawList* dl, ImFont* f, float cx, float cy, float fsz, ImU32 col, const char* txt) {
    const ImVec2 ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt);
    dl->AddText(f, fsz, ImVec2(cx - ts.x * 0.5f, cy - ts.y * 0.5f), col, txt);
}

inline void DrawFitLeft(ImDrawList* dl, ImFont* f, float x, float cy, float fsz, float maxW, ImU32 col, const char* txt) {
    ImVec2 ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt);
    if (ts.x > maxW && ts.x > 1.0f) { fsz *= (maxW / ts.x); ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt); }
    dl->AddText(f, fsz, ImVec2(x, cy - ts.y * 0.5f), col, txt);
}

inline void DrawFitRight(ImDrawList* dl, ImFont* f, float xR, float cy, float fsz, float maxW, ImU32 col, const char* txt) {
    ImVec2 ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt);
    if (ts.x > maxW && ts.x > 1.0f) { fsz *= (maxW / ts.x); ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt); }
    dl->AddText(f, fsz, ImVec2(xR - ts.x, cy - ts.y * 0.5f), col, txt);
}

inline void DrawImageFit(ImDrawList* dl, const CachedTexture& tex, float cx, float cy, float maxW, float maxH, float alpha) {
    if (tex.id == 0 || tex.w <= 0 || tex.h <= 0) return;
    const float asp = static_cast<float>(tex.w) / static_cast<float>(tex.h);
    float w = maxW, h = maxW / asp;
    if (h > maxH) { h = maxH; w = maxH * asp; }
    dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(tex.id)),
                 ImVec2(cx - w * 0.5f, cy - h * 0.5f),
                 ImVec2(cx + w * 0.5f, cy + h * 0.5f),
                 ImVec2(0, 0), ImVec2(1, 1), WithA(IM_COL32(255, 255, 255, 255), alpha));
}

inline CachedTexture LoadLeaderPortrait(const ReportPlayerLeader& lead, const char* tag) {
    if (!lead.valid) return {};
    CachedTexture pic = Wipe_GetPortrait(kPwipeDir, kPwipeDirAlt, lead.portraitKey, tag);
    if (pic.id == 0) pic = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, lead.portraitKey, tag);
    if (pic.id == 0 && lead.portraitId != 0) {
        char idKey[16];
        std::snprintf(idKey, sizeof(idKey), "%u", static_cast<unsigned>(lead.portraitId));
        pic = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, idKey, tag);
    }
    return pic;
}

// Geometric black basketball-net lattice matching 1000030030.jpg
inline void DrawBlackNetWipe(ImDrawList* dl, float W, float H, float u, float alpha, float rotOffsetDeg = 0.0f, float scale = 1.0f) {
    const ImU32 kBlack = WithA(IM_COL32(8, 8, 8, 255), alpha);
    const float thick = 12.5f * u;
    const float cx = W * 0.5f;
    const float cy = H * 0.5f;
    const int N = 10;

    auto drawRing = [&](float rx, float ry, float rotDeg, float th) {
        const float rad = (rotDeg + rotOffsetDeg) * 3.14159265f / 180.0f;
        for (int i = 0; i < N; ++i) {
            const float a0 = rad + (i * 2.0f * 3.14159265f) / N;
            const float a1 = rad + ((i + 3) * 2.0f * 3.14159265f) / N;
            const ImVec2 p0(cx + std::cos(a0) * rx * scale, cy + std::sin(a0) * ry * scale);
            const ImVec2 p1(cx + std::cos(a1) * rx * scale, cy + std::sin(a1) * ry * scale);
            dl->AddLine(p0, p1, kBlack, th);
        }
    };
    drawRing(W * 0.56f, H * 0.80f, 18.0f, thick);
    drawRing(W * 0.56f, H * 0.80f, 0.0f,  thick * 0.88f);
    drawRing(W * 0.48f, H * 0.68f, 9.0f,  thick * 0.72f);
}

inline void FormatFullName(const ReportPlayerLeader& lead, const char* fallback, char* out, size_t cap) {
    if (lead.firstName[0] && lead.lastName[0]) {
        std::snprintf(out, cap, "%s %s", lead.firstName, lead.lastName);
    } else if (lead.lastName[0]) {
        std::snprintf(out, cap, "%s", lead.lastName);
    } else {
        std::snprintf(out, cap, "%s", fallback ? fallback : "Player");
    }
    bool capNext = true;
    for (size_t i = 0; i < cap && out[i]; ++i) {
        const unsigned char c = static_cast<unsigned char>(out[i]);
        if (c == ' ' || c == '-' || c == '\'' || c == '.') {
            capNext = true;
        } else if (c >= 'A' && c <= 'Z') {
            out[i] = static_cast<char>(capNext ? c : (c + 32));
            capNext = false;
        } else if (c >= 'a' && c <= 'z') {
            out[i] = static_cast<char>(capNext ? (c - 32) : c);
            capNext = false;
        } else {
            capNext = false;
        }
    }
}


inline float EaseOutExpo(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return (t >= 1.0f) ? 1.0f : (1.0f - std::pow(2.0f, -10.0f * t));
}

inline float EaseInExpo(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return (t <= 0.0f) ? 0.0f : std::pow(2.0f, 10.0f * t - 10.0f);
}

inline float EaseOutBack(float t, float s = 1.18f) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float u = t - 1.0f;
    return 1.0f + (s + 1.0f) * u * u * u + s * u * u;
}

// 1:1 2K27 Halftime court blueprint etching (matching 1000030120.mp4 00:20-00:23)
inline void DrawCourtBlueprint(ImDrawList* dl, float W, float H, float u, float alpha, float driftX) {
    const ImU32 lineCol = WithA(IM_COL32(255, 255, 255, 36), alpha);
    const ImU32 lineDim = WithA(IM_COL32(255, 255, 255, 22), alpha);
    const float cx = W * 0.5f + driftX;
    const float cy = H * 0.44f;
    const float lw = 1.6f * u;

    // Outer court boundary & half-court divider
    dl->AddRect(ImVec2(cx - W * 0.46f, H * 0.06f), ImVec2(cx + W * 0.46f, H * 0.88f), lineDim, 0.0f, 0, lw);
    dl->AddLine(ImVec2(cx, H * 0.06f), ImVec2(cx, H * 0.88f), lineCol, lw);

    // Center jump circles
    dl->AddCircle(ImVec2(cx, cy), H * 0.175f, lineCol, 64, lw);
    dl->AddCircle(ImVec2(cx, cy), H * 0.062f, lineDim, 40, lw);

    // Left & right key lanes + 3-point arcs
    const float keyW = W * 0.155f;
    const float keyH = H * 0.255f;
    dl->AddRect(ImVec2(cx - W * 0.46f, cy - keyH * 0.5f), ImVec2(cx - W * 0.46f + keyW, cy + keyH * 0.5f), lineDim, 0.0f, 0, lw);
    dl->AddRect(ImVec2(cx + W * 0.46f - keyW, cy - keyH * 0.5f), ImVec2(cx + W * 0.46f, cy + keyH * 0.5f), lineDim, 0.0f, 0, lw);

    auto drawArc = [&](float acx, float r, float a0, float a1, ImU32 col) {
        dl->PathClear();
        const int segs = 40;
        for (int i = 0; i <= segs; ++i) {
            const float rad = (a0 + (a1 - a0) * (static_cast<float>(i) / segs)) * 3.14159265f / 180.0f;
            dl->PathLineTo(ImVec2(acx + std::cos(rad) * r, cy + std::sin(rad) * r));
        }
        dl->PathStroke(col, 0, lw);
    };
    drawArc(cx - W * 0.46f + keyW, keyH * 0.38f, -90.0f, 90.0f, lineDim);
    drawArc(cx + W * 0.46f - keyW, keyH * 0.38f, 90.0f, 270.0f, lineDim);
    drawArc(cx - W * 0.40f, H * 0.42f, -72.0f, 72.0f, lineCol);
    drawArc(cx + W * 0.40f, H * 0.42f, 108.0f, 252.0f, lineCol);
}

// Multi-layer undulating red/black/perforated-white ribbon wave (matching 1000030120.mp4 00:20-00:23)
inline void DrawJerseyRibbonWave(ImDrawList* dl, float W, float H, float u, float phase, float alpha, float enterT) {
    static constexpr int kSegs = 44;
    const float lift = (1.0f - enterT) * H * 0.24f;

    auto waveY = [&](float t, float baseNy, float amp1, float freq1, float spd1, float amp2, float freq2) -> float {
        return (baseNy
            + std::sin(t * freq1 + phase * spd1) * amp1
            + std::cos(t * freq2 - phase * (spd1 * 0.65f)) * amp2) * H + lift;
    };

    // Layer A: Deep black/charcoal folded underside rising on the left
    for (int i = 0; i < kSegs; ++i) {
        const float t0 = static_cast<float>(i) / kSegs;
        const float t1 = static_cast<float>(i + 1) / kSegs;
        const float x0 = t0 * W, x1 = t1 * W + 0.9f;
        const float y0T = waveY(t0, 0.72f - (1.0f - t0) * 0.14f, 0.055f, 5.2f, 1.8f, 0.024f, 9.5f);
        const float y1T = waveY(t1, 0.72f - (1.0f - t1) * 0.14f, 0.055f, 5.2f, 1.8f, 0.024f, 9.5f);
        const float y0B = y0T + H * 0.24f;
        const float y1B = y1T + H * 0.24f;
        dl->AddQuadFilled(ImVec2(x0, y0T), ImVec2(x1, y1T), ImVec2(x1, y1B), ImVec2(x0, y0B),
                          WithA(IM_COL32(20, 18, 22, 245), alpha));
        // Subtle dark mesh perforation dots on underside
        if (i % 2 == 0) {
            for (int row = 1; row <= 3; ++row) {
                const float dy = row * 14.0f * u;
                dl->AddCircleFilled(ImVec2((x0 + x1) * 0.5f, (y0T + y1T) * 0.5f + dy), 1.9f * u,
                                    WithA(IM_COL32(0, 0, 0, 115), alpha), 6);
            }
        }
    }

    // Layer B: Crisp off-white / silver perforated trim band curling center-to-right
    for (int i = 0; i < kSegs; ++i) {
        const float t0 = static_cast<float>(i) / kSegs;
        const float t1 = static_cast<float>(i + 1) / kSegs;
        const float x0 = t0 * W, x1 = t1 * W + 0.9f;
        const float y0T = waveY(t0, 0.77f - t0 * 0.08f, 0.048f, 4.6f, 2.1f, 0.022f, 8.2f);
        const float y1T = waveY(t1, 0.77f - t1 * 0.08f, 0.048f, 4.6f, 2.1f, 0.022f, 8.2f);
        const float thick = H * (0.040f + 0.022f * std::sin(t0 * 3.14159265f));
        dl->AddQuadFilled(ImVec2(x0, y0T), ImVec2(x1, y1T),
                          ImVec2(x1, y1T + thick), ImVec2(x0, y0T + thick),
                          WithA(IM_COL32(218, 222, 228, 240), alpha));
        dl->AddLine(ImVec2(x0, y0T), ImVec2(x1, y1T), WithA(IM_COL32(255, 255, 255, 220), alpha), 1.5f * u);
        // Micro perforated jersey mesh dots along white band
        const float xm = (x0 + x1) * 0.5f;
        const float ym = (y0T + y1T) * 0.5f;
        dl->AddCircleFilled(ImVec2(xm, ym + thick * 0.30f), 1.5f * u, WithA(IM_COL32(75, 78, 86, 150), alpha), 6);
        dl->AddCircleFilled(ImVec2(xm + 5.0f * u, ym + thick * 0.66f), 1.5f * u, WithA(IM_COL32(75, 78, 86, 150), alpha), 6);
    }

    // Layer C: Bright crimson foreground ribbon crest sweeping to bottom
    for (int i = 0; i < kSegs; ++i) {
        const float t0 = static_cast<float>(i) / kSegs;
        const float t1 = static_cast<float>(i + 1) / kSegs;
        const float x0 = t0 * W, x1 = t1 * W + 0.9f;
        const float y0T = waveY(t0, 0.835f, 0.042f, 4.1f, 2.3f, 0.018f, 7.6f);
        const float y1T = waveY(t1, 0.835f, 0.042f, 4.1f, 2.3f, 0.018f, 7.6f);
        dl->AddQuadFilled(ImVec2(x0, y0T), ImVec2(x1, y1T), ImVec2(x1, H + lift), ImVec2(x0, H + lift),
                          WithA(IM_COL32(204, 18, 28, 252), alpha));
        dl->AddLine(ImVec2(x0, y0T), ImVec2(x1, y1T), WithA(IM_COL32(255, 96, 102, 185), alpha), 2.0f * u);
    }
}

// Diagonal crimson/white sweeping slash wipe matching 1000030120.mp4 00:19
inline void DrawDiagonalSlashWipe(ImDrawList* dl, float W, float H, float u, float progress, bool reverse, float alpha) {
    const float p = std::clamp(progress, 0.0f, 1.0f);
    const float dir = reverse ? -1.0f : 1.0f;
    const float skew = W * 0.22f;
    const float leadX = reverse
        ? (W + skew + 0.12f * W) - p * (W + skew * 2.0f + 0.28f * W)
        : (-skew - 0.12f * W) + p * (W + skew * 2.0f + 0.28f * W);
    const float bandW = W * 0.52f;
    const float x0 = leadX;
    const float x1 = leadX - dir * bandW;

    dl->AddQuadFilled(ImVec2(x0 + skew, 0), ImVec2(x1 + skew, 0), ImVec2(x1 - skew, H), ImVec2(x0 - skew, H),
                      WithA(IM_COL32(198, 16, 26, 250), alpha));
    // Crisp bright white leading edge blade
    const float bladeW = 18.0f * u;
    dl->AddQuadFilled(ImVec2(x0 + skew, 0), ImVec2(x0 - dir * bladeW + skew, 0),
                      ImVec2(x0 - dir * bladeW - skew, H), ImVec2(x0 - skew, H),
                      WithA(IM_COL32(248, 250, 255, 235), alpha));
    // Soft trailing dark charcoal accent stripe
    dl->AddQuadFilled(ImVec2(x1 + dir * 24.0f * u + skew, 0), ImVec2(x1 + skew, 0),
                      ImVec2(x1 - skew, H), ImVec2(x1 + dir * 24.0f * u - skew, H),
                      WithA(IM_COL32(16, 18, 22, 210), alpha));
}

// Unified 1:1 2K27 Halftime Bumper (used for both Intro & Outro)
inline void Draw2K27HalftimeBumper(ImDrawList* dl, ImFont* fTitle, ImFont* fFallback2K,
                                    const CachedTexture& nbaTex, const CachedTexture& k27Tex,
                                    float W, float H, float u, double t, double dur, bool isOutro, float alpha) {
    const float p = std::clamp(static_cast<float>(t / dur), 0.0f, 1.0f);
    const float inT  = EaseOutExpo(std::clamp(static_cast<float>(t / 0.36), 0.0f, 1.0f));
    const float outT = EaseInExpo(std::clamp(static_cast<float>((t - (dur - 0.34)) / 0.34), 0.0f, 1.0f));
    const float bgA  = alpha * std::min(std::clamp(static_cast<float>(t / 0.14), 0.0f, 1.0f), 1.0f - outT * 0.92f);
    const float ctrX = W * 0.5f;
    const float ctrY = H * 0.5f;

    // 1. Deep crimson studio gradient backdrop
    dl->AddRectFilledMultiColor(
        ImVec2(0, 0), ImVec2(W, H),
        WithA(IM_COL32(98, 10, 16, 255), bgA),  WithA(IM_COL32(98, 10, 16, 255), bgA),
        WithA(IM_COL32(148, 16, 24, 255), bgA), WithA(IM_COL32(148, 16, 24, 255), bgA)
    );
    // Soft feathered center studio glow (zero hard ring edge)
    for (int gi = 0; gi < 5; ++gi) {
        const float r = W * (0.52f - gi * 0.085f);
        dl->AddCircleFilled(ImVec2(ctrX, H * 0.44f), r, WithA(IM_COL32(214, 26, 36, 20), bgA), 64);
    }

    // 2. Drifting white court blueprint lines
    const float drift = (isOutro ? 1.0f : -1.0f) * p * W * 0.025f;
    DrawCourtBlueprint(dl, W, H, u, bgA, drift);

    // 3. Undulating red/black/perforated-white jersey ribbon wave
    const float phase = static_cast<float>(t * 2.1) + (isOutro ? 1.8f : 0.0f);
    DrawJerseyRibbonWave(dl, W, H, u, phase, bgA, inT);

    // 4. Stacked centered lockup: [nba.png] [2k27.png] + metallic condensed "HALFTIME"
    const float popT = EaseOutBack(std::clamp(static_cast<float>((t - 0.16) / 0.42), 0.0f, 1.0f), 1.15f);
    const float lockA = alpha * std::clamp(static_cast<float>((t - 0.12) / 0.22), 0.0f, 1.0f) * (1.0f - outT);
    const float breathe = 1.0f + p * 0.045f;
    const float s = (0.86f + 0.14f * popT) * breathe;

    // Top row: [nba.png] + [2k27.png] (soft feathered dark glow behind red 2K — no boxy rectangle!)
    const float topY = H * 0.34f;
    if (k27Tex.id != 0 && k27Tex.w > 0 && k27Tex.h > 0) {
        const float lockH = H * 0.155f * s;
        const float nbaAsp = (nbaTex.id != 0 && nbaTex.h > 0)
            ? (static_cast<float>(nbaTex.w) / static_cast<float>(nbaTex.h)) : 0.46f;
        const float nbaH = lockH * 0.92f;
        const float nbaW = (nbaTex.id != 0) ? (nbaH * nbaAsp) : 0.0f;
        const float kAsp = static_cast<float>(k27Tex.w) / static_cast<float>(k27Tex.h);
        float kH = lockH * 0.88f;
        float kW = kH * kAsp;
        const float maxKW = W * 0.26f * s;
        if (kW > maxKW) { kW = maxKW; kH = kW / kAsp; }
        const float gap = (nbaTex.id != 0) ? (14.0f * u * s) : 0.0f;
        const float totalW = nbaW + gap + kW;
        const float x0 = ctrX - totalW * 0.5f;

        // Soft multi-ring feathered shadow halo behind logo lockup (no visible hard circle edge)
        for (int hi = 0; hi < 4; ++hi) {
            const float hr = totalW * (0.44f - hi * 0.08f);
            dl->AddCircleFilled(ImVec2(ctrX, topY), hr, WithA(IM_COL32(12, 8, 10, 22), lockA), 48);
        }
        if (nbaTex.id != 0) {
            dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(nbaTex.id)),
                         ImVec2(x0 + 2.0f * u, topY - nbaH * 0.5f + 3.0f * u),
                         ImVec2(x0 + nbaW + 2.0f * u, topY + nbaH * 0.5f + 3.0f * u),
                         ImVec2(0, 0), ImVec2(1, 1), WithA(IM_COL32(0, 0, 0, 145), lockA));
            dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(nbaTex.id)),
                         ImVec2(x0, topY - nbaH * 0.5f),
                         ImVec2(x0 + nbaW, topY + nbaH * 0.5f),
                         ImVec2(0, 0), ImVec2(1, 1), WithA(IM_COL32(255, 255, 255, 255), lockA));
        }
        const float kx0 = x0 + nbaW + gap;
        dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(k27Tex.id)),
                     ImVec2(kx0 + 3.0f * u, topY - kH * 0.5f + 4.0f * u),
                     ImVec2(kx0 + kW + 3.0f * u, topY + kH * 0.5f + 4.0f * u),
                     ImVec2(0, 0), ImVec2(1, 1), WithA(IM_COL32(0, 0, 0, 165), lockA));
        dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(k27Tex.id)),
                     ImVec2(kx0, topY - kH * 0.5f),
                     ImVec2(kx0 + kW, topY + kH * 0.5f),
                     ImVec2(0, 0), ImVec2(1, 1), WithA(IM_COL32(255, 255, 255, 255), lockA));
    } else {
        const float f2kSz = 92.0f * u * s;
        DrawCentered(dl, fFallback2K, ctrX + 3.0f * u, topY + 4.0f * u, f2kSz, WithA(IM_COL32(0, 0, 0, 155), lockA), "2K27");
        DrawCentered(dl, fFallback2K, ctrX, topY, f2kSz, WithA(IM_COL32(252, 253, 255, 255), lockA), "2K27");
    }

    // Bottom row: tall metallic brushed-silver "HALFTIME"
    const float htY = H * 0.555f;
    const float htSz = 112.0f * u * s;
    const ImVec2 htTs = fTitle->CalcTextSizeA(htSz, 10000.0f, 0.0f, "HALFTIME");
    const ImVec2 htPos(ctrX - htTs.x * 0.5f, htY - htTs.y * 0.5f);
    // Grounded drop shadow
    dl->AddText(fTitle, htSz, ImVec2(htPos.x + 4.0f * u, htPos.y + 6.0f * u),
                WithA(IM_COL32(14, 8, 10, 185), lockA), "HALFTIME");
    // Lower darker metallic face
    dl->AddText(fTitle, htSz, htPos, WithA(IM_COL32(188, 194, 204, 255), lockA), "HALFTIME");
    // Bright top metallic highlight clipped to upper half
    dl->PushClipRect(ImVec2(htPos.x - 4.0f, htPos.y - 4.0f), ImVec2(htPos.x + htTs.x + 4.0f, htY), true);
    dl->AddText(fTitle, htSz, htPos, WithA(IM_COL32(252, 253, 255, 255), lockA), "HALFTIME");
    dl->PopClipRect();

    // 5. Horizontal specular flare bar resting directly under HALFTIME
    const float flareW = W * 0.36f * EaseOutExpo(std::clamp(static_cast<float>((t - 0.18) / 0.45), 0.0f, 1.0f));
    const float flareY = htY + htTs.y * 0.48f;
    dl->AddRectFilledMultiColor(
        ImVec2(ctrX - flareW, flareY - 2.0f * u), ImVec2(ctrX, flareY + 2.0f * u),
        WithA(IM_COL32(255, 255, 255, 0), lockA), WithA(IM_COL32(255, 255, 255, 225), lockA),
        WithA(IM_COL32(255, 255, 255, 225), lockA), WithA(IM_COL32(255, 255, 255, 0), lockA)
    );
    dl->AddRectFilledMultiColor(
        ImVec2(ctrX, flareY - 2.0f * u), ImVec2(ctrX + flareW, flareY + 2.0f * u),
        WithA(IM_COL32(255, 255, 255, 225), lockA), WithA(IM_COL32(255, 255, 255, 0), lockA),
        WithA(IM_COL32(255, 255, 255, 0), lockA), WithA(IM_COL32(255, 255, 255, 225), lockA)
    );
    dl->AddCircleFilled(ImVec2(ctrX, flareY), 6.0f * u, WithA(IM_COL32(255, 255, 255, 210), lockA), 16);

    // 6. Diagonal sweeping slash wipe on entry & exit
    if (t < 0.40) {
        DrawDiagonalSlashWipe(dl, W, H, u, static_cast<float>(t / 0.40), false, alpha);
    } else if (t > dur - 0.40) {
        DrawDiagonalSlashWipe(dl, W, H, u, static_cast<float>((t - (dur - 0.40)) / 0.40), true, alpha);
    }
}

} // namespace halftime_detail

inline void Halftime_Draw() {
    if (!g_ht.active) return;
    const double now = ImGui::GetTime();
    if (g_htMenuPinged.exchange(false, std::memory_order_relaxed)) g_ht.lastDrawSeen = now;
    const double elapsed = now - g_ht.start;
    if (elapsed < 0.0 || elapsed >= kHtMaxSec) { g_ht.active = false; return; }

    static constexpr double kIntroSec = 2.45;
    static constexpr double kFadeOut  = 0.25;

    const float inA  = std::min(static_cast<float>(elapsed / 0.16), 1.0f);
    const float outA = std::min(static_cast<float>((kHtMaxSec - elapsed) / kFadeOut), 1.0f);
    const float alpha = std::max(0.0f, std::min(inA, outA));

    const QuarterReportData& d = g_ht.data;

    if (!g_htTex.loaded) {
        g_htTex.loaded        = true;
        g_htTex.awayLogo      = Wipe_LoadTeamLogo(d.away.logoKey, d.away.teamName);
        g_htTex.homeLogo      = Wipe_LoadTeamLogo(d.home.logoKey, d.home.teamName);
        g_htTex.nba           = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo");
        g_htTex.logo2k27      = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "2k27", "logo2k27");
        if (g_htTex.logo2k27.id == 0) g_htTex.logo2k27 = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba2k27", "logo2k27");
        g_htTex.awayLeaderPic = halftime_detail::LoadLeaderPortrait(d.away.leader, "hta");
        g_htTex.homeLeaderPic = halftime_detail::LoadLeaderPortrait(d.home.leader, "hth");
    }

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    const float W = sz.x, H = sz.y;
    const float u = std::clamp(H / 720.0f, 0.55f, 2.0f);
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    // Font matching: g_sbMontFont (Montserrat ExtraBold) for headers/scores/names/stats,
    // Barlow SemiBold (ImGui::GetFont()) for tiny muted labels, g_wipeNameFont for fallback 2K27 text
    ImFont* fSans  = g_sbMontFont ? g_sbMontFont : ImGui::GetFont();
    ImFont* fCond  = ImGui::GetFont();
    ImFont* f2K    = g_wipeNameFont ? g_wipeNameFont : fSans;

    // =========================================================================
    // PHASE 1: 1:1 2K27 HALFTIME INTRO BUMPER (1000030120.mp4 00:19-00:23)
    // =========================================================================
    if (elapsed < kIntroSec) {
        halftime_detail::Draw2K27HalftimeBumper(
            dl, f2K, f2K, g_htTex.nba, g_htTex.logo2k27,
            W, H, u, elapsed, kIntroSec, false, alpha
        );
        return;
    }

    // =========================================================================
    // PHASE 2: EXACT 1000030016.png DUAL-TEAM HALFTIME REPORT CARD
    // =========================================================================
    const float rIn = std::min(static_cast<float>((elapsed - kIntroSec) / 0.22), 1.0f);
    const float ra = alpha * rIn;

    const ImU32 aPri = halftime_detail::PrimaryColor(d.away, true);
    const ImU32 hPri = halftime_detail::PrimaryColor(d.home, false);
    const ImU32 kWhite = IM_COL32(248, 250, 253, 255);
    const ImU32 kMuted = IM_COL32(176, 184, 198, 255);
    const ImU32 kDark  = IM_COL32(20, 24, 30, 255);

    // 50/50 split dark desaturated backdrop with oversized clipped team logos
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W * 0.5f, H), halftime_detail::WithA(IM_COL32(16, 19, 25, 255), ra));
    dl->AddRectFilled(ImVec2(W * 0.5f, 0), ImVec2(W, H), halftime_detail::WithA(IM_COL32(12, 14, 18, 255), ra));
    dl->PushClipRect(ImVec2(0, 0), ImVec2(W * 0.5f, H), true);
    halftime_detail::DrawImageFit(dl, g_htTex.awayLogo, W * 0.14f, H * 0.5f, H * 0.92f, H * 0.92f, ra * 0.16f);
    dl->PopClipRect();
    dl->PushClipRect(ImVec2(W * 0.5f, 0), ImVec2(W, H), true);
    halftime_detail::DrawImageFit(dl, g_htTex.homeLogo, W * 0.86f, H * 0.5f, H * 0.92f, H * 0.92f, ra * 0.16f);
    dl->PopClipRect();

    // Centered floating card (~82% W x ~78% H)
    const float cardW = W * 0.82f;
    const float cardH = H * 0.78f;
    const float cx0   = std::floor((W - cardW) * 0.5f);
    const float cy0   = std::floor((H - cardH) * 0.5f);
    const float cx1   = cx0 + cardW;
    const float cy1   = cy0 + cardH;
    const float midX  = cx0 + cardW * 0.5f;

    // Soft outer drop shadow
    dl->AddRectFilled(ImVec2(cx0 + 6.0f * u, cy0 + 8.0f * u), ImVec2(cx1 + 6.0f * u, cy1 + 8.0f * u),
                      halftime_detail::WithA(IM_COL32(0, 0, 0, 155), ra), 2.0f * u);

    // Row 1: Metallic silver-white header bar ("HALFTIME REPORT")
    const float hdrH = cardH * 0.110f;
    dl->AddRectFilledMultiColor(
        ImVec2(cx0, cy0), ImVec2(midX, cy0 + hdrH),
        halftime_detail::WithA(IM_COL32(162, 168, 178, 255), ra),
        halftime_detail::WithA(IM_COL32(236, 240, 245, 255), ra),
        halftime_detail::WithA(IM_COL32(204, 210, 219, 255), ra),
        halftime_detail::WithA(IM_COL32(138, 144, 154, 255), ra)
    );
    dl->AddRectFilledMultiColor(
        ImVec2(midX, cy0), ImVec2(cx1, cy0 + hdrH),
        halftime_detail::WithA(IM_COL32(236, 240, 245, 255), ra),
        halftime_detail::WithA(IM_COL32(162, 168, 178, 255), ra),
        halftime_detail::WithA(IM_COL32(138, 144, 154, 255), ra),
        halftime_detail::WithA(IM_COL32(204, 210, 219, 255), ra)
    );
    dl->AddLine(ImVec2(cx0, cy0 + 1.0f * u), ImVec2(cx1, cy0 + 1.0f * u),
                halftime_detail::WithA(IM_COL32(255, 255, 255, 130), ra), 1.0f * u);
    halftime_detail::DrawCentered(dl, fSans, midX, cy0 + hdrH * 0.5f, 32.0f * u,
                                  halftime_detail::WithA(kDark, ra), "HALFTIME REPORT");

    // Row 2: Split team color strips with oversized bleeding logos & team nicknames
    const float stripY0 = cy0 + hdrH;
    const float stripH  = cardH * 0.112f;
    const float stripY1 = stripY0 + stripH;

    char aMascot[48], hMascot[48];
    report_detail::MakeMascot(d.away.teamName, d.away.logoKey, aMascot, sizeof(aMascot));
    report_detail::MakeMascot(d.home.teamName, d.home.logoKey, hMascot, sizeof(hMascot));

    // Left (Away) strip
    dl->AddRectFilled(ImVec2(cx0, stripY0), ImVec2(midX, stripY1), halftime_detail::WithA(aPri, ra));
    dl->PushClipRect(ImVec2(cx0, stripY0), ImVec2(midX, stripY1), true);
    halftime_detail::DrawImageFit(dl, g_htTex.awayLogo, cx0 + 36.0f * u, stripY0 + stripH * 0.56f,
                                  196.0f * u, 196.0f * u, ra);
    dl->PopClipRect();
    halftime_detail::DrawFitRight(dl, fSans, midX - 24.0f * u, stripY0 + stripH * 0.5f, 24.0f * u,
                                  cardW * 0.30f, halftime_detail::WithA(kWhite, ra), aMascot);

    // Right (Home) strip
    dl->AddRectFilled(ImVec2(midX, stripY0), ImVec2(cx1, stripY1), halftime_detail::WithA(hPri, ra));
    dl->PushClipRect(ImVec2(midX, stripY0), ImVec2(cx1, stripY1), true);
    halftime_detail::DrawImageFit(dl, g_htTex.homeLogo, cx1 - 36.0f * u, stripY0 + stripH * 0.56f,
                                  196.0f * u, 196.0f * u, ra);
    dl->PopClipRect();
    halftime_detail::DrawFitLeft(dl, fSans, midX + 24.0f * u, stripY0 + stripH * 0.5f, 24.0f * u,
                                 cardW * 0.30f, halftime_detail::WithA(kWhite, ra), hMascot);

    // Row 3: Symmetric split dark body
    const float bodyY0 = stripY1;
    const float bodyH  = cy1 - bodyY0;
    dl->AddRectFilledMultiColor(
        ImVec2(cx0, bodyY0), ImVec2(cx1, cy1),
        halftime_detail::WithA(IM_COL32(28, 36, 46, 255), ra),
        halftime_detail::WithA(IM_COL32(28, 36, 46, 255), ra),
        halftime_detail::WithA(IM_COL32(14, 18, 24, 255), ra),
        halftime_detail::WithA(IM_COL32(14, 18, 24, 255), ra)
    );

    // Header drop-shadow lip + center seam shadow + hairline dividers
    dl->AddRectFilledMultiColor(
        ImVec2(cx0, stripY0), ImVec2(cx1, stripY0 + 6.0f * u),
        halftime_detail::WithA(IM_COL32(0, 0, 0, 95), ra), halftime_detail::WithA(IM_COL32(0, 0, 0, 95), ra),
        halftime_detail::WithA(IM_COL32(0, 0, 0, 0), ra),  halftime_detail::WithA(IM_COL32(0, 0, 0, 0), ra)
    );
    dl->AddRectFilledMultiColor(
        ImVec2(midX - 10.0f * u, bodyY0), ImVec2(midX, cy1),
        halftime_detail::WithA(IM_COL32(0, 0, 0, 0), ra),  halftime_detail::WithA(IM_COL32(0, 0, 0, 68), ra),
        halftime_detail::WithA(IM_COL32(0, 0, 0, 68), ra), halftime_detail::WithA(IM_COL32(0, 0, 0, 0), ra)
    );
    dl->AddRectFilledMultiColor(
        ImVec2(midX, bodyY0), ImVec2(midX + 10.0f * u, cy1),
        halftime_detail::WithA(IM_COL32(0, 0, 0, 68), ra), halftime_detail::WithA(IM_COL32(0, 0, 0, 0), ra),
        halftime_detail::WithA(IM_COL32(0, 0, 0, 0), ra),  halftime_detail::WithA(IM_COL32(0, 0, 0, 68), ra)
    );
    dl->AddLine(ImVec2(midX, stripY0), ImVec2(midX, cy1), halftime_detail::WithA(IM_COL32(255, 255, 255, 42), ra), 1.0f * u);
    dl->AddRect(ImVec2(cx0, cy0), ImVec2(cx1, cy1), halftime_detail::WithA(IM_COL32(220, 226, 236, 95), ra), 0.0f, 0, 1.2f * u);

    auto drawHalf = [&](bool isAway) {
        const ReportTeamStats& tm = isAway ? d.away : d.home;
        const int fga = isAway ? g_ht.awayFga : g_ht.homeFga;
        const CachedTexture& pic = isAway ? g_htTex.awayLeaderPic : g_htTex.homeLeaderPic;
        const float hx0 = isAway ? cx0 : midX;
        const float hx1 = isAway ? midX : cx1;
        const float hW  = hx1 - hx0;

        // Big recessed score box positioned toward center seam
        const float sbW = 162.0f * u;
        const float sbH = 100.0f * u;
        const float sbY = bodyY0 + 32.0f * u;
        const float sbX0 = isAway ? (hx1 - 38.0f * u - sbW) : (hx0 + 38.0f * u);
        const float sbX1 = sbX0 + sbW;
        dl->AddRectFilled(ImVec2(sbX0 + 2.0f * u, sbY + 3.0f * u), ImVec2(sbX1 + 2.0f * u, sbY + sbH + 3.0f * u),
                          halftime_detail::WithA(IM_COL32(0, 0, 0, 110), ra));
        dl->AddRectFilled(ImVec2(sbX0, sbY), ImVec2(sbX1, sbY + sbH), halftime_detail::WithA(IM_COL32(11, 14, 19, 255), ra));
        dl->AddRect(ImVec2(sbX0, sbY), ImVec2(sbX1, sbY + sbH), halftime_detail::WithA(IM_COL32(255, 255, 255, 46), ra), 0.0f, 0, 1.2f * u);
        dl->AddLine(ImVec2(sbX0 + 1.0f * u, sbY + 1.0f * u), ImVec2(sbX1 - 1.0f * u, sbY + 1.0f * u),
                    halftime_detail::WithA(IM_COL32(0, 0, 0, 160), ra), 1.5f * u);
        dl->AddLine(ImVec2(sbX0 + 1.0f * u, sbY + sbH - 1.0f * u), ImVec2(sbX1 - 1.0f * u, sbY + sbH - 1.0f * u),
                    halftime_detail::WithA(IM_COL32(255, 255, 255, 60), ra), 1.0f * u);
        char scBuf[12];
        std::snprintf(scBuf, sizeof(scBuf), "%d", tm.score);
        halftime_detail::DrawCentered(dl, fSans, (sbX0 + sbX1) * 0.5f, sbY + sbH * 0.5f, 72.0f * u,
                                      halftime_detail::WithA(kWhite, ra), scBuf);

        // 4 compact stat rows: FG% (or FGM if fga==0), REB, AST, STL
        const char* rLbl[4] = { (fga > 0) ? "FG%" : "FGM", "REB", "AST", "STL" };
        char rVal[4][16];
        if (fga > 0) std::snprintf(rVal[0], sizeof(rVal[0]), "%d%%", std::clamp(static_cast<int>(tm.fgm * 100.0f / fga + 0.5f), 0, 100));
        else         std::snprintf(rVal[0], sizeof(rVal[0]), "%d", tm.fgm);
        std::snprintf(rVal[1], sizeof(rVal[1]), "%d", tm.reb);
        std::snprintf(rVal[2], sizeof(rVal[2]), "%d", tm.ast);
        std::snprintf(rVal[3], sizeof(rVal[3]), "%d", tm.stl);

        const float statTop = bodyY0 + 34.0f * u;
        const float statGap = 41.0f * u;
        for (int i = 0; i < 4; ++i) {
            const float ry = statTop + i * statGap + 12.0f * u;
            if (isAway) {
                halftime_detail::DrawFitRight(dl, fCond, hx0 + 98.0f * u, ry, 18.5f * u, 76.0f * u, halftime_detail::WithA(kMuted, ra), rLbl[i]);
                halftime_detail::DrawFitLeft(dl, fSans,  hx0 + 114.0f * u, ry, 29.0f * u, 120.0f * u, halftime_detail::WithA(kWhite, ra), rVal[i]);
            } else {
                halftime_detail::DrawFitRight(dl, fSans, hx1 - 114.0f * u, ry, 29.0f * u, 120.0f * u, halftime_detail::WithA(kWhite, ra), rVal[i]);
                halftime_detail::DrawFitLeft(dl, fCond,  hx1 - 98.0f * u, ry, 18.5f * u, 76.0f * u, halftime_detail::WithA(kMuted, ra), rLbl[i]);
            }
        }

        // Player portrait cutout (inward near center seam, bottom-clipped flush with card bottom)
        const float portW = 292.0f * u;
        const float portH = 300.0f * u;
        const float portCx = isAway ? (hx1 - portW * 0.48f) : (hx0 + portW * 0.48f);
        const float portCy = cy1 - portH * 0.49f;
        dl->PushClipRect(ImVec2(hx0, bodyY0), ImVec2(hx1, cy1), true);
        if (pic.id != 0) {
            halftime_detail::DrawImageFit(dl, pic, portCx, portCy, portW, portH, ra);
        }
        dl->PopClipRect();

        // Outer TOP PERFORMER text stack (tiny muted labels + bold Mont name & stat values)
        char pName[64], vPts[12], vReb[12], vAst[12];
        halftime_detail::FormatFullName(tm.leader, tm.abbrev, pName, sizeof(pName));
        std::snprintf(vPts, sizeof(vPts), "%d", tm.leader.pts);
        std::snprintf(vReb, sizeof(vReb), "%d", tm.leader.reb);
        std::snprintf(vAst, sizeof(vAst), "%d", tm.leader.ast);

        const float txtEdge = isAway ? (hx0 + 28.0f * u) : (hx1 - 28.0f * u);
        const float txtMaxW = hW * 0.72f;
        const float yEye    = cy1 - 92.0f * u;
        const float yNm     = cy1 - 60.0f * u;
        const float ySt     = cy1 - 26.0f * u;
        const ImU32 nameShd = halftime_detail::WithA(IM_COL32(0, 0, 0, 175), ra);
        const float lSz = 12.5f * u;
        const float vSz = 21.0f * u;
        const float kvGap = 6.0f * u;
        const float pGap  = 22.0f * u;
        const char* pLbls[3] = { "PTS", "REB", "AST" };
        const char* pVals[3] = { vPts, vReb, vAst };

        if (isAway) {
            halftime_detail::DrawFitLeft(dl, fCond, txtEdge, yEye, 13.5f * u, txtMaxW, halftime_detail::WithA(kMuted, ra), "TOP PERFORMER");
            halftime_detail::DrawFitLeft(dl, fSans, txtEdge + 1.5f * u, yNm + 1.5f * u, 31.0f * u, txtMaxW, nameShd, pName);
            halftime_detail::DrawFitLeft(dl, fSans, txtEdge, yNm,  31.0f * u, txtMaxW, halftime_detail::WithA(kWhite, ra), pName);
            float sx = txtEdge;
            for (int i = 0; i < 3; ++i) {
                const ImVec2 ls = fCond->CalcTextSizeA(lSz, 1000.0f, 0.0f, pLbls[i]);
                const ImVec2 vs = fSans->CalcTextSizeA(vSz, 1000.0f, 0.0f, pVals[i]);
                dl->AddText(fCond, lSz, ImVec2(sx, ySt - ls.y * 0.42f), halftime_detail::WithA(kMuted, ra), pLbls[i]);
                sx += ls.x + kvGap;
                dl->AddText(fSans, vSz, ImVec2(sx, ySt - vs.y * 0.50f), halftime_detail::WithA(kWhite, ra), pVals[i]);
                sx += vs.x + pGap;
            }
        } else {
            halftime_detail::DrawFitRight(dl, fCond, txtEdge, yEye, 13.5f * u, txtMaxW, halftime_detail::WithA(kMuted, ra), "TOP PERFORMER");
            halftime_detail::DrawFitRight(dl, fSans, txtEdge + 1.5f * u, yNm + 1.5f * u, 31.0f * u, txtMaxW, nameShd, pName);
            halftime_detail::DrawFitRight(dl, fSans, txtEdge, yNm,  31.0f * u, txtMaxW, halftime_detail::WithA(kWhite, ra), pName);
            float sx = txtEdge;
            for (int i = 2; i >= 0; --i) {
                const ImVec2 ls = fCond->CalcTextSizeA(lSz, 1000.0f, 0.0f, pLbls[i]);
                const ImVec2 vs = fSans->CalcTextSizeA(vSz, 1000.0f, 0.0f, pVals[i]);
                sx -= vs.x;
                dl->AddText(fSans, vSz, ImVec2(sx, ySt - vs.y * 0.50f), halftime_detail::WithA(kWhite, ra), pVals[i]);
                sx -= (kvGap + ls.x);
                dl->AddText(fCond, lSz, ImVec2(sx, ySt - ls.y * 0.42f), halftime_detail::WithA(kMuted, ra), pLbls[i]);
                sx -= pGap;
            }
        }
    };

    drawHalf(true);
    drawHalf(false);
}

inline void Halftime_DrawOutro() {
    if (!g_ht.outroActive) return;
    const double ot = ImGui::GetTime() - g_ht.outroStart;
    if (ot < 0.0) return;
    if (ot >= kHtOutroSec) { g_ht.outroActive = false; return; }

    if (!g_htTex.loaded) {
        g_htTex.loaded   = true;
        g_htTex.nba      = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo");
        g_htTex.logo2k27 = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "2k27", "logo2k27");
        if (g_htTex.logo2k27.id == 0)
            g_htTex.logo2k27 = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba2k27", "logo2k27");
    }

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    const float W = sz.x, H = sz.y;
    const float u = std::clamp(H / 720.0f, 0.55f, 2.0f);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* f2K = g_wipeNameFont ? g_wipeNameFont : (g_sbMontFont ? g_sbMontFont : ImGui::GetFont());

    halftime_detail::Draw2K27HalftimeBumper(
        dl, f2K, f2K, g_htTex.nba, g_htTex.logo2k27,
        W, H, u, ot, kHtOutroSec, false, 1.0f
    );
}