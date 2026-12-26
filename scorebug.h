#pragma once

#include "imgui.h"
#include "player_wipe.h"
#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

// Dedicated Prime-style scorebug fonts (initialized in main.cpp InitImGui)
inline ImFont* g_sbWideFont = nullptr; // EurostileExtendedBlack.ttf
inline ImFont* g_sbCondFont = nullptr; // BarlowCondensed-Bold.ttf

enum SbDrawerMode {
    SB_DRAWER_NONE    = 0,
    SB_DRAWER_SUB     = 1,
    SB_DRAWER_BIO     = 2,
    SB_DRAWER_INSIGHT = 3
};

enum ScorebugStyle {
    SB_STYLE_2K27    = 0,
    SB_STYLE_NBC     = 1,
    SB_STYLE_FANDUEL = 2,
    SB_STYLE_2K25    = 3
};

enum SbPillMode {
    SB_PILL_NONE    = 0,
    SB_PILL_VIOL    = 1,
    SB_PILL_TIMEOUT = 2,
    SB_PILL_BONUS   = 3,
    SB_PILL_FOUL    = 4,
    SB_PILL_TECH    = 5
};

struct SbPlayerSlot {
    char     firstName[32];
    char     lastName[32];
    char     pos[8];
    char     portraitKey[64];
    uint16_t portraitId;
    int      jersey;
    int      pts;
    int      reb;
    int      ast;
    int      fgm;
    int      tpm;
    int      ftm;
    int      plusMinus;
    bool     valid;
};

struct SbTeamInfo {
    char  teamName[48];
    char  abbrev[12];
    char  logoKey[48];
    ImU32 primary;
    ImU32 secondary;
    int   score;
    int   fouls;
    int   timeoutsLeft;
    bool  inBonus;
    bool  prevBonus;
};

struct ScorebugState {
    bool       inGame         = false;
    bool       isPaused       = false;
    bool       inQuarterBreak = false;
    bool       suppressHud    = false;
    int        quarter        = 1;
    int        clockSec       = 0;
    int        shotClock      = 24;
    bool       hasClock       = false;
    bool          hasShotClock   = false;
    ScorebugStyle style          = SB_STYLE_2K27;

    SbTeamInfo away           = {};
    SbTeamInfo home           = {};

    // Score transition (Messi2K: sweep + rising logo + 2-stage roll; frames @30fps)
    int        burstSide      = 0; // 0 = none, 1 = away, 2 = home
    int        burstPts       = 0;
    int        burstOldScore  = 0;
    double     burstStart     = -100.0;
    double     burstDur       = 1.40; // 42f, or 52f for a 3PT

    // Left expandable drawer (Sub / Player Stats)
    SbDrawerMode drawerMode   = SB_DRAWER_NONE;
    bool         drawerAway   = true;
    double       drawerStart  = -100.0;
    double       drawerDur    = 4.20;
    SbPlayerSlot subIn        = {};
    SbPlayerSlot subOut       = {};
    struct SubQueueItem {
        bool         isAway = true;
        SbPlayerSlot inP    = {};
        SbPlayerSlot outP   = {};
        double       dur    = 4.2;
    };
    SubQueueItem subQueue[4]  = {};
    int          subQueueCount = 0;
    SbPlayerSlot bioPlayer    = {};

    // Broadcast Insight rotating card (Run / Drought / Team FG / Team Stats / Watch / Lead / Quarter)
    char         insHeader[48] = "";
    char         insTag[20]    = "";
    char         insLine1[64]  = "";
    char         insLine2[64]  = "";
    ImU32        insAccent     = IM_COL32(245, 197, 24, 255);
    bool         insHasPort    = false;
    SbPlayerSlot insPlayer     = {};

    // Top pill (Timeout / Bonus)
    SbPillMode pillMode       = SB_PILL_NONE;
    char       pillText[64]   = "";
    double     pillStart      = -100.0;
    double     pillDur        = 3.00;

    // Phase 3: Top-right Foul / Violation toast
    bool         toastActive     = false;
    bool         toastIsFoul     = false;
    bool         toastInBonus    = false;
    double       toastStart      = -100.0;
    double       toastDur        = 3.20;
    char         toastLabel[48]  = "";
    char         toastBadge[12]  = "PF";
    int          toastPF         = -1;
    int          toastTF         = -1;
    ImU32        toastTeamCol    = IM_COL32(0, 119, 192, 255);
    SbPlayerSlot toastPlayer     = {};
};

inline ScorebugState g_sb = {};

namespace sb_detail {


// Exact 30-team palettes ported from Messi2K Scorebug Patcher (NBC Peacock & Prime Video V2)
inline bool LookupBroadcastPalette(const char* abbr, int style, ImU32& outPri, ImU32& outSec) {
    if (!abbr || !abbr[0]) return false;
    char a[8]{};
    for (int i = 0; i < 4 && abbr[i]; ++i) a[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(abbr[i])));
    struct Entry { const char* k; float r1, g1, b1, r2, g2, b2; };
    static const Entry kNbc[30] = {
        {"ATL", 0.72f,0.06f,0.14f, 0.08f,0.09f,0.12f}, {"BOS", 0.02f,0.42f,0.20f, 0.92f,0.93f,0.95f},
        {"BKN", 0.08f,0.09f,0.11f, 0.92f,0.93f,0.95f}, {"CHA", 0.04f,0.46f,0.54f, 0.30f,0.14f,0.48f},
        {"CHI", 0.74f,0.08f,0.18f, 0.09f,0.10f,0.12f}, {"CLE", 0.48f,0.07f,0.16f, 0.94f,0.72f,0.16f},
        {"DAL", 0.04f,0.32f,0.72f, 0.70f,0.74f,0.80f}, {"DEN", 0.06f,0.14f,0.32f, 0.95f,0.75f,0.16f},
        {"DET", 0.04f,0.28f,0.68f, 0.78f,0.10f,0.20f}, {"GSW", 0.08f,0.26f,0.62f, 0.96f,0.78f,0.16f},
        {"HOU", 0.64f,0.06f,0.14f, 0.09f,0.10f,0.12f}, {"IND", 0.05f,0.16f,0.36f, 0.96f,0.78f,0.12f},
        {"LAC", 0.06f,0.20f,0.56f, 0.78f,0.10f,0.20f}, {"LAL", 0.34f,0.14f,0.52f, 0.96f,0.76f,0.14f},
        {"MEM", 0.06f,0.16f,0.34f, 0.44f,0.64f,0.86f}, {"MIA", 0.58f,0.08f,0.12f, 0.09f,0.10f,0.12f},
        {"MIL", 0.03f,0.28f,0.16f, 0.88f,0.84f,0.72f}, {"MIN", 0.05f,0.15f,0.30f, 0.48f,0.74f,0.92f},
        {"NOP", 0.05f,0.16f,0.36f, 0.82f,0.65f,0.28f}, {"NYK", 0.04f,0.28f,0.64f, 0.94f,0.42f,0.12f},
        {"OKC", 0.04f,0.16f,0.38f, 0.38f,0.66f,0.92f}, {"ORL", 0.05f,0.16f,0.38f, 0.78f,0.10f,0.20f},
        {"PHI", 0.06f,0.16f,0.38f, 0.80f,0.10f,0.18f}, {"PHX", 0.22f,0.08f,0.38f, 0.85f,0.36f,0.08f},
        {"POR", 0.08f,0.09f,0.11f, 0.78f,0.10f,0.16f}, {"SAC", 0.34f,0.16f,0.56f, 0.74f,0.76f,0.80f},
        {"SAS", 0.13f,0.14f,0.17f, 0.72f,0.75f,0.80f}, {"TOR", 0.66f,0.06f,0.16f, 0.09f,0.10f,0.12f},
        {"UTA", 0.26f,0.08f,0.44f, 0.32f,0.78f,0.28f}, {"WAS", 0.04f,0.16f,0.38f, 0.92f,0.40f,0.08f}
    };
    for (int i = 0; i < 30; ++i) {
        if (std::strcmp(a, kNbc[i].k) == 0) {
            float r1 = kNbc[i].r1, g1 = kNbc[i].g1, b1 = kNbc[i].b1;
            float r2 = kNbc[i].r2, g2 = kNbc[i].g2, b2 = kNbc[i].b2;
            // Prime Video V2 uses light silver panels for SAS & BKN so dark logos pop
            if (style == SB_STYLE_FANDUEL) {
                if (std::strcmp(a, "BKN") == 0) { r1=0.68f; g1=0.70f; b1=0.73f; r2=0.10f; g2=0.11f; b2=0.13f; }
                else if (std::strcmp(a, "SAS") == 0) { r1=0.66f; g1=0.68f; b1=0.72f; r2=0.14f; g2=0.15f; b2=0.18f; }
                else if (std::strcmp(a, "POR") == 0) { r1=0.58f; g1=0.08f; b1=0.12f; r2=0.09f; g2=0.10f; b2=0.12f; }
            }
            outPri = IM_COL32((int)(r1 * 255.0f), (int)(g1 * 255.0f), (int)(b1 * 255.0f), 255);
            outSec = IM_COL32((int)(r2 * 255.0f), (int)(g2 * 255.0f), (int)(b2 * 255.0f), 255);
            return true;
        }
    }
    return false;
}

inline void DrawPeacockFeathers(ImDrawList* dl, ImVec2 center, float s) {
    // 6-feather frosted Peacock fan matching Messi2K NBC shader
    static const float kAng[6] = { -1.14f, -0.68f, -0.23f, 0.23f, 0.68f, 1.14f };
    static const ImU32 kCol[6] = {
        IM_COL32(252, 211,  77, 232),
        IM_COL32(249, 115,  22, 232),
        IM_COL32(239,  68,  68, 232),
        IM_COL32(168,  85, 247, 232),
        IM_COL32( 59, 130, 246, 232),
        IM_COL32( 34, 197,  94, 232)
    };
    for (int i = 0; i < 6; ++i) {
        const float a = kAng[i] - 1.570796f;
        const ImVec2 tip(center.x + std::cos(a) * 14.0f * s, center.y + std::sin(a) * 11.0f * s);
        dl->AddCircleFilled(tip, 4.6f * s, kCol[i], 12);
        dl->AddCircle(tip, 4.6f * s, IM_COL32(255, 255, 255, 165), 12, 1.0f);
    }
}

inline float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline float EaseOutCubic(float t) {
    t = Clamp01(t);
    const float u = 1.0f - t;
    return 1.0f - u * u * u;
}
inline float EaseInCubic(float t) {
    t = Clamp01(t);
    return t * t * t;
}

inline ImU32 WithAlpha(ImU32 col, float a) {
    const int baseA = (col >> IM_COL32_A_SHIFT) & 0xFF;
    const int outA  = std::clamp(static_cast<int>(baseA * Clamp01(a)), 0, 255);
    return (col & ~(0xFFu << IM_COL32_A_SHIFT)) | (static_cast<ImU32>(outA) << IM_COL32_A_SHIFT);
}

inline ImU32 ScaleRgb(ImU32 col, float factor) {
    const int r = static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * factor);
    const int g = static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * factor);
    const int b = static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * factor);
    const int a = (col >> IM_COL32_A_SHIFT) & 0xFF;
    return IM_COL32(std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(b, 0, 255), a);
}

inline ImU32 MixRgb(ImU32 a, ImU32 b, float t) {
    t = Clamp01(t);
    const int ar = (a >> IM_COL32_R_SHIFT) & 0xFF;
    const int ag = (a >> IM_COL32_G_SHIFT) & 0xFF;
    const int ab = (a >> IM_COL32_B_SHIFT) & 0xFF;
    const int aa = (a >> IM_COL32_A_SHIFT) & 0xFF;
    const int br = (b >> IM_COL32_R_SHIFT) & 0xFF;
    const int bg = (b >> IM_COL32_G_SHIFT) & 0xFF;
    const int bb = (b >> IM_COL32_B_SHIFT) & 0xFF;
    const int ba = (b >> IM_COL32_A_SHIFT) & 0xFF;
    return IM_COL32(
        static_cast<int>(ar + (br - ar) * t),
        static_cast<int>(ag + (bg - ag) * t),
        static_cast<int>(ab + (bb - ab) * t),
        static_cast<int>(aa + (ba - aa) * t));
}

inline float Luminance(ImU32 c) {
    const float r = ((c >> IM_COL32_R_SHIFT) & 0xFF) / 255.0f;
    const float g = ((c >> IM_COL32_G_SHIFT) & 0xFF) / 255.0f;
    const float b = ((c >> IM_COL32_B_SHIFT) & 0xFF) / 255.0f;
    return 0.2126f * r + 0.7152f * g + 0.0722f * b;
}

inline void UpperCopy(char* dst, size_t cap, const char* src) {
    if (!dst || cap == 0) return;
    size_t i = 0;
    if (src) {
        for (; src[i] && i + 1 < cap; ++i)
            dst[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(src[i])));
    }
    dst[i] = '\0';
}

inline void FormatClock(int sec, char* buf, size_t cap) {
    if (sec < 0) sec = 0;
    std::snprintf(buf, cap, "%d:%02d", sec / 60, sec % 60);
}

inline void FormatQuarter(int q, char* buf, size_t cap) {
    switch (q) {
        case 1: std::snprintf(buf, cap, "1st"); break;
        case 2: std::snprintf(buf, cap, "2nd"); break;
        case 3: std::snprintf(buf, cap, "3rd"); break;
        case 4: std::snprintf(buf, cap, "4th"); break;
        default: {
            const int ot = q - 4;
            if (ot <= 1) std::snprintf(buf, cap, "OT");
            else std::snprintf(buf, cap, "%dOT", ot);
            break;
        }
    }
}

inline float FitFontSize(ImFont* font, float desired, float minFs, const char* text, float maxW) {
    if (!font || !text || !text[0] || maxW <= 0.0f) return desired;
    const ImVec2 sz = font->CalcTextSizeA(desired, FLT_MAX, 0.0f, text);
    if (sz.x <= maxW || sz.x <= 0.001f) return desired;
    return std::max(minFs, desired * (maxW / sz.x));
}

inline void TrimTextToWidth(ImFont* font, float fs, const char* src, float maxW, char* dst, size_t cap) {
    if (!dst || cap == 0) return;
    dst[0] = '\0';
    if (!src || !src[0]) return;
    if (!font || maxW <= 0.0f) {
        std::snprintf(dst, cap, "%s", src);
        return;
    }
    if (font->CalcTextSizeA(fs, FLT_MAX, 0.0f, src).x <= maxW) {
        std::snprintf(dst, cap, "%s", src);
        return;
    }
    const size_t n = std::min(std::strlen(src), cap - 1);
    for (size_t len = n; len > 0; --len) {
        std::memcpy(dst, src, len);
        dst[len] = '\0';
        if (len >= 2 && len + 1 < cap) {
            dst[len - 1] = '.';
            dst[len] = '\0';
        }
        if (font->CalcTextSizeA(fs, FLT_MAX, 0.0f, dst).x <= maxW) return;
    }
    dst[0] = '\0';
}

inline void DrawCenteredText(ImDrawList* dl, ImFont* font, float fontSize,
                             ImVec2 center, ImU32 col, const char* text) {
    if (!text || !text[0]) return;
    ImFont* f = font ? font : ImGui::GetFont();
    const ImVec2 sz = f->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text);
    dl->AddText(f, fontSize, ImVec2(center.x - sz.x * 0.5f, center.y - sz.y * 0.5f), col, text);
}

// Draw a label+value token pair and return the new X cursor
inline float DrawKV(ImDrawList* dl, ImFont* font, float fs, float x, float y,
                    const char* lbl, const char* val, ImU32 lblCol, ImU32 valCol, float gapAfter) {
    dl->AddText(font, fs, ImVec2(x, y), lblCol, lbl);
    x += font->CalcTextSizeA(fs, FLT_MAX, 0.0f, lbl).x + 2.0f;
    dl->AddText(font, fs, ImVec2(x, y), valCol, val);
    x += font->CalcTextSizeA(fs, FLT_MAX, 0.0f, val).x + gapAfter;
    return x;
}

// Measure total width of a KV sequence
inline float MeasureKVWidth(ImFont* font, float fs, const char* const* lbls, const char* const* vals,
                            int count, float gapAfter) {
    float w = 0.0f;
    for (int i = 0; i < count; ++i) {
        w += font->CalcTextSizeA(fs, FLT_MAX, 0.0f, lbls[i]).x + 2.0f;
        w += font->CalcTextSizeA(fs, FLT_MAX, 0.0f, vals[i]).x;
        if (i + 1 < count) w += gapAfter;
    }
    return w;
}

// Draw zoomed/clipped team logo that fills its box with zero dead margin
inline void DrawZoomedLogo(ImDrawList* dl, const CachedTexture& tex,
                           ImVec2 p0, ImVec2 p1, float zoom, float yAnchor, float alpha) {
    if (tex.id == 0 || tex.w <= 0 || tex.h <= 0) return;
    const float bw = p1.x - p0.x;
    const float bh = p1.y - p0.y;
    const float texAspect = static_cast<float>(tex.w) / static_cast<float>(tex.h);
    const float boxAspect = bw / bh;
    float dw, dh;
    // Cover fit multiplied by zoom for tight broadcast crop
    if (texAspect > boxAspect) {
        dh = bh * zoom;
        dw = dh * texAspect;
    } else {
        dw = bw * zoom;
        dh = dw / texAspect;
    }
    const float cx = (p0.x + p1.x) * 0.5f;
    const float cy = p0.y + bh * yAnchor;
    dl->PushClipRect(p0, p1, true);
    dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(tex.id)),
                 ImVec2(cx - dw * 0.5f, cy - dh * 0.5f),
                 ImVec2(cx + dw * 0.5f, cy + dh * 0.5f),
                 ImVec2(0, 0), ImVec2(1, 1),
                 WithAlpha(IM_COL32(255, 255, 255, 255), alpha));
    dl->PopClipRect();
}

// Draw crisp player portrait with silhouette fallback and jersey badge
inline void DrawPortrait(ImDrawList* dl, const SbPlayerSlot& p,
                         ImVec2 p0, ImVec2 p1, float rounding, ImU32 ringCol, bool drawBadge, float alpha) {
    const float w = p1.x - p0.x;
    const float h = p1.y - p0.y;
    dl->AddRectFilled(p0, p1, WithAlpha(IM_COL32(10, 14, 20, 225), alpha), rounding);

    CachedTexture tex{};
    if (p.portraitKey[0]) {
        tex = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, p.portraitKey, "s5");
    }
    if (tex.id == 0 && p.portraitId != 0) {
        char idKey[16];
        std::snprintf(idKey, sizeof(idKey), "%u", static_cast<unsigned>(p.portraitId));
        tex = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, idKey, "s5id");
    }
    if (tex.id == 0 && p.portraitKey[0]) {
        tex = Wipe_GetPortrait(kPwipeDir, kPwipeDirAlt, p.portraitKey, "pw");
    }
    if (tex.id == 0 && p.portraitKey[0]) {
        tex = Wipe_GetPortrait(kPortraitDir, kPortraitDirAlt, p.portraitKey, "port");
    }
    if (tex.id != 0 && tex.w > 0 && tex.h > 0) {
        const float aspect = static_cast<float>(tex.w) / static_cast<float>(tex.h);
        float dw = w, dh = h;
        if (aspect > (w / h)) { dh = h; dw = dh * aspect; }
        else                  { dw = w; dh = dw / aspect; }
        const float cx = (p0.x + p1.x) * 0.5f;
        const float cy = (p0.y + p1.y) * 0.5f;
        dl->PushClipRect(p0, p1, true);
        dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(tex.id)),
                     ImVec2(cx - dw * 0.5f, cy - dh * 0.5f),
                     ImVec2(cx + dw * 0.5f, cy + dh * 0.5f),
                     ImVec2(0, 0), ImVec2(1, 1),
                     WithAlpha(IM_COL32(255, 255, 255, 255), alpha));
        dl->PopClipRect();
    } else {
        const ImVec2 c((p0.x + p1.x) * 0.5f, p0.y + h * 0.52f);
        const float headR = std::min(w, h) * 0.21f;
        dl->AddCircleFilled(ImVec2(c.x, p0.y + h * 0.36f), headR, WithAlpha(IM_COL32(226, 232, 240, 235), alpha), 18);
        dl->PushClipRect(p0, p1, true);
        dl->AddCircleFilled(ImVec2(c.x, p1.y + h * 0.12f), w * 0.44f, WithAlpha(IM_COL32(203, 213, 225, 225), alpha), 20);
        dl->PopClipRect();
    }

    dl->AddRect(p0, p1, WithAlpha(ringCol, alpha), rounding, 0, 1.5f);

    if (drawBadge && p.jersey >= 0) {
        char nbuf[12];
        std::snprintf(nbuf, sizeof(nbuf), "#%d", p.jersey);
        ImFont* nf = g_sbCondFont ? g_sbCondFont : ImGui::GetFont();
        const float nfs = std::max(10.0f, h * 0.21f);
        const ImVec2 nsz = nf->CalcTextSizeA(nfs, FLT_MAX, 0.0f, nbuf);
        const float padX = std::max(2.0f, h * 0.05f);
        const float padY = 1.0f;
        const ImVec2 bp1(p1.x - 1.5f, p1.y - 1.5f);
        const ImVec2 bp0(bp1.x - nsz.x - padX * 2.0f, bp1.y - nsz.y - padY * 2.0f);
        dl->AddRectFilled(bp0, bp1, WithAlpha(IM_COL32(8, 10, 14, 230), alpha), 2.0f);
        dl->AddText(nf, nfs, ImVec2(bp0.x + padX, bp0.y + padY), WithAlpha(IM_COL32(248, 250, 252, 255), alpha), nbuf);
    }
}

// Amazon Prime smile vector mark for the center bottom strip
inline void DrawPrimeSmile(ImDrawList* dl, ImVec2 center, float w, float h, ImU32 col) {
    const float x0 = center.x - w * 0.5f;
    const float y0 = center.y - h * 0.5f;
    const ImVec2 p0(x0 + w * 0.08f, y0 + h * 0.29f);
    const ImVec2 p1(x0 + w * 0.30f, y0 + h * 0.80f);
    const ImVec2 p2(x0 + w * 0.63f, y0 + h * 0.84f);
    const ImVec2 p3(x0 + w * 0.88f, y0 + h * 0.41f);
    dl->AddBezierCubic(p0, p1, p2, p3, col, std::max(1.8f, h * 0.16f), 20);
    const ImVec2 a0(x0 + w * 0.81f, y0 + h * 0.32f);
    const ImVec2 a1(x0 + w * 0.92f, y0 + h * 0.35f);
    const ImVec2 a2(x0 + w * 0.87f, y0 + h * 0.71f);
    dl->AddLine(a0, a1, col, std::max(1.6f, h * 0.14f));
    dl->AddLine(a1, a2, col, std::max(1.6f, h * 0.14f));
}

inline void DrawFallbackCrest(ImDrawList* dl, ImVec2 center, float size, const char* abbrev) {
    const float r = size * 0.46f;
    dl->AddCircleFilled(center, r, IM_COL32(255, 255, 255, 28), 24);
    dl->AddCircle(center, r, IM_COL32(255, 255, 255, 110), 24, 1.5f);
    ImFont* wf = g_sbWideFont ? g_sbWideFont : ImGui::GetFont();
    const float fs = FitFontSize(wf, size * 0.34f, 10.0f, abbrev, r * 1.65f);
    DrawCenteredText(dl, wf, fs, center, IM_COL32(248, 250, 252, 255), abbrev);
}

// Ultra-compact timeout dashes + FOULS text stacked inside 134x23 slot
inline void DrawTimeoutAndFouls(ImDrawList* dl, float x0, float y0, float w, float h,
                                int timeoutsLeft, int fouls, bool inBonus, float scale) {
    const int clampedTO = std::clamp(timeoutsLeft, 0, 7);
    const float dashW = 16.0f * scale;
    const float dashH = std::max(3.0f, 4.0f * scale);
    const float gap   = 2.5f * scale;
    const float totalDashW = 7.0f * dashW + 6.0f * gap;
    const float dxStart = x0 + (w - totalDashW) * 0.5f;
    const float dy = y0 + 3.0f * scale;
    for (int i = 0; i < 7; ++i) {
        const float dx = dxStart + i * (dashW + gap);
        const ImU32 dc = (i < clampedTO) ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 255, 255, 62);
        dl->AddRectFilled(ImVec2(dx, dy), ImVec2(dx + dashW, dy + dashH), dc, 1.0f);
    }

    char fbuf[24];
    std::snprintf(fbuf, sizeof(fbuf), "FOULS: %d", std::max(0, fouls));
    ImFont* cf = g_sbCondFont ? g_sbCondFont : ImGui::GetFont();
    const float fs = FitFontSize(cf, 14.5f * scale, 10.5f * scale, fbuf, w - 8.0f * scale);
    const ImU32 fc = inBonus ? IM_COL32(250, 204, 21, 255) : IM_COL32(255, 255, 255, 255);
    DrawCenteredText(dl, cf, fs, ImVec2(x0 + w * 0.5f, y0 + h * 0.67f), fc, fbuf);
}

inline float Smooth(float a, float b, float x) {
    const float t = Clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

// scoreLighting port: slanted highlight + trailing shadow. u = 0 at the team's outer edge, 1 at halfW.
inline void DrawScoreSweep(ImDrawList* dl, float cx0, float cx1, float y0, float y1,
                           float outerX, float halfW, ImU32 top, float frame, float end) {
    const float st = Smooth(0.0f, 5.0f, frame) * (1.0f - Smooth(end - 14.0f, end - 2.0f, frame))
                   * Smooth(0.0f, 4.0f, frame);
    if (st < 0.002f) return;
    const float pale = Smooth(0.38f, 0.64f, Luminance(top));
    const ImU32 lamp = MixRgb(MixRgb(top, IM_COL32(99, 166, 252, 255), 0.60f),
                              IM_COL32(252, 252, 252, 255), pale);
    const float head = 0.12f + 0.75f * Smooth(0.0f, 25.0f, frame);
    auto lit = [&](float x, float y) {
        const float u  = std::fabs(x - outerX) / halfW;
        const float sw = Clamp01(1.0f - std::fabs(u - head + 0.062f * (y - 0.5f)) * 3.6f);
        const float hd = Clamp01(1.0f - std::fabs(u - 0.41f) * 2.4f);
        return WithAlpha(lamp, st * (0.30f * hd * hd + 0.31f * sw * sw));
    };
    auto shade = [&](float x) {
        const float u  = std::fabs(x - outerX) / halfW;
        const float sh = Clamp01(1.0f - std::fabs(u - head + 0.27f) * 3.8f);
        return WithAlpha(IM_COL32(0, 5, 20, 255), st * sh * sh * (0.20f + 0.14f * pale) * 0.36f);
    };
    constexpr int kCols = 16;
    const float dx = (cx1 - cx0) / kCols;
    for (int i = 0; i < kCols; ++i) {
        const float a = cx0 + dx * i, b = a + dx;
        dl->AddRectFilledMultiColor(ImVec2(a, y0), ImVec2(b, y1),
                                    lit(a, 0.0f), lit(b, 0.0f), lit(b, 1.0f), lit(a, 1.0f));
        dl->AddRectFilledMultiColor(ImVec2(a, y0), ImVec2(b, y1), shade(a), shade(b), shade(b), shade(a));
    }
}

// Mild per-team boost for wide/padded 512x512 PNGs so all 30 logos look balanced unclipped
inline float LogoContainBoost(const char* key) {
    if (!key || !key[0]) return 1.0f;
    if (std::strcmp(key, "pelicans") == 0)     return 1.44f;
    if (std::strcmp(key, "thunder") == 0)      return 1.38f;
    if (std::strcmp(key, "lakers") == 0)       return 1.34f;
    if (std::strcmp(key, "jazz") == 0)         return 1.32f;
    if (std::strcmp(key, "magic") == 0)        return 1.24f;
    if (std::strcmp(key, "knicks") == 0)       return 1.16f;
    if (std::strcmp(key, "suns") == 0)         return 1.14f;
    if (std::strcmp(key, "cavaliers") == 0)    return 1.14f;
    if (std::strcmp(key, "bulls") == 0)        return 1.12f;
    if (std::strcmp(key, "rockets") == 0)      return 1.06f;
    if (std::strcmp(key, "bucks") == 0)        return 1.04f;
    if (std::strcmp(key, "spurs") == 0)        return 1.04f;
    if (std::strcmp(key, "76ers") == 0)        return 1.03f;
    return 1.0f;
}

// Draw unclipped contain-fit logo centered in box with gentle width-aware boost
inline void DrawContainLogo(ImDrawList* dl, const CachedTexture& tex,
                            ImVec2 p0, ImVec2 p1, float boost, float alpha) {
    if (tex.id == 0 || tex.w <= 0 || tex.h <= 0 || alpha <= 0.004f) return;
    const float bw = p1.x - p0.x;
    const float bh = p1.y - p0.y;
    if (bw <= 1.0f || bh <= 1.0f) return;
    const float texAspect = static_cast<float>(tex.w) / static_cast<float>(tex.h);
    const float pad = 0.94f;
    float dh = bh * pad;
    float dw = dh * texAspect;
    if (dw > bw * pad) {
        dw = bw * pad;
        dh = dw / texAspect;
    }
    const float b = std::clamp(boost, 0.85f, 1.48f);
    dw *= b;
    dh *= b;
    // Clamp width so wide boosted logos never spill into the adjacent score digits
    const float maxW = bw * 1.02f;
    if (dw > maxW) {
        const float k = maxW / dw;
        dw *= k;
        dh *= k;
    }
    const float cx = (p0.x + p1.x) * 0.5f;
    const float cy = (p0.y + p1.y) * 0.5f;
    dl->PushClipRect(p0, p1, true);
    dl->AddImage((ImTextureID)(uintptr_t)tex.id,
                 ImVec2(cx - dw * 0.5f, cy - dh * 0.5f),
                 ImVec2(cx + dw * 0.5f, cy + dh * 0.5f),
                 ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                 WithAlpha(IM_COL32(255, 255, 255, 255), alpha));
    dl->PopClipRect();
}

// Team logo: rises oversized from the bottom, settles cleanly unclipped into its slot.
// mirror = home side. frame < 0 means idle.
inline void DrawTeamLogo(ImDrawList* dl, const CachedTexture& tex, ImVec2 p0, ImVec2 p1,
                         float outerX, float halfW, bool mirror, ImU32 top, float frame, float end,
                         const char* logoKey = nullptr) {
    const float boost = LogoContainBoost(logoKey);
    if (frame < 0.0f) {
        DrawContainLogo(dl, tex, p0, p1, boost, 1.0f);
        return;
    }
    const float h     = p1.y - p0.y;
    const float reset = Smooth(end - 9.0f, end, frame);
    const float rise  = Smooth(1.0f, 7.8f, frame);
    const float pale  = Smooth(0.43f, 0.68f, Luminance(top));
    const float dir   = mirror ? -1.0f : 1.0f;
    const float lx0   = outerX - dir * halfW * (32.0f / 360.0f);
    const float lx1   = lx0 + dir * halfW * (235.0f / 360.0f);
    const float ly0   = p0.y + h * ((134.0f + (12.0f - 134.0f) * rise) - 14.0f) / 120.0f;
    auto mix = [reset](float a, float b) { return a + (b - a) * reset; };
    const ImVec2 q0(mix(std::min(lx0, lx1), p0.x), mix(ly0, p0.y));
    const ImVec2 q1(mix(std::max(lx0, lx1), p1.x), mix(ly0 + h * 1.5f, p1.y));
    const float big   = (0.96f + (0.59f - 0.96f) * pale) * rise;
    dl->PushClipRect(ImVec2(mirror ? outerX - halfW : outerX, p0.y),
                     ImVec2(mirror ? outerX : outerX + halfW, p1.y), true);
    if (reset > 0.85f) {
        DrawContainLogo(dl, tex, p0, p1, boost, 1.0f);
    } else {
        DrawContainLogo(dl, tex, q0, q1, mix(1.0f, boost), mix(big, 1.0f));
    }
    dl->PopClipRect();
}

inline void DrawScoreTransition(ImDrawList* dl, ImFont* wideFont,
                                float x0, float y0, float w, float h,
                                int score, ImU32 numCol,
                                int burstPts, int oldScore, float frame,
                                float scale) {
    char sBuf[16];
    std::snprintf(sBuf, sizeof(sBuf), "%d", std::max(0, score));
    const float maxScoreFs = std::min(62.0f * scale, h * 0.80f);
    const float fs = FitFontSize(wideFont, maxScoreFs, 30.0f * scale, sBuf, w - 12.0f * scale);
    const ImVec2 center(x0 + w * 0.5f, y0 + h * 0.485f);
    const float step = h * (34.0f / 120.0f);

    const float sVis = (burstPts == 3 && frame >= 0.0f)
        ? 1.0f - Smooth(2.0f, 8.0f, frame) * (1.0f - Smooth(38.0f, 46.0f, frame)) : 1.0f;

    dl->PushClipRect(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h), true);

    if (frame >= 0.0f && frame < 10.0f) {        // old score slides up and out
        const float k = Smooth(0.0f, 10.0f, frame);
        char oBuf[16];
        std::snprintf(oBuf, sizeof(oBuf), "%d", std::max(0, oldScore));
        const float oFs = FitFontSize(wideFont, maxScoreFs, 30.0f * scale, oBuf, w - 12.0f * scale);
        DrawCenteredText(dl, wideFont, oFs, ImVec2(center.x, center.y - step * k),
                         WithAlpha(numCol, (1.0f - k) * sVis), oBuf);
    } else if (frame >= 10.0f && frame < 22.0f) { // new score slides in from below
        const float k = Smooth(10.0f, 22.0f, frame);
        DrawCenteredText(dl, wideFont, fs, ImVec2(center.x, center.y + step * (1.0f - k)),
                         WithAlpha(numCol, k * sVis), sBuf);
    } else {
        DrawCenteredText(dl, wideFont, fs, center, WithAlpha(numCol, sVis), sBuf);
    }

    dl->PopClipRect();
}

// +3 "OK" hand, rasterized once from capsules on a 112x126 canvas. layer 0 = fill, 1 = outline + creases.
inline GLuint HandTexture(int layer) {
    static GLuint ids[2] = {0, 0};
    if (ids[layer]) return ids[layer];
    constexpr int W = 224, H = 252;
    auto seg = [](float x, float y, float ax, float ay, float bx, float by, float r) {
        const float dx = bx - ax, dy = by - ay;
        const float t = Clamp01(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy));
        return std::hypot(x - ax - t * dx, y - ay - t * dy) - r;
    };
    auto cov = [](float d) { return Clamp01(0.5f - d * 2.0f); };
    std::vector<uint8_t> px(W * H * 4, 255);
    for (int j = 0; j < H; ++j) {
        for (int i = 0; i < W; ++i) {
            const float x = (i + 0.5f) * 0.5f, y = (j + 0.5f) * 0.5f;
            const float d = std::min({
                seg(x, y, 60, 72, 57, 13, 9.5f), seg(x, y, 74, 74, 82, 21, 9.0f),   // middle, ring
                seg(x, y, 84, 82, 101, 43, 8.0f), seg(x, y, 60, 88, 70, 87, 25.0f), // pinky, palm
                seg(x, y, 62, 96, 57, 140, 18.0f), seg(x, y, 52, 100, 27, 82, 10.0f), // wrist, thumb
                seg(x, y, 58, 68, 41, 50, 9.0f),                                    // index
                std::fabs(std::hypot(x - 33.0f, y - 66.0f) - 17.0f) - 7.5f});       // OK circle
            float a = cov(d);
            if (layer == 1) {
                const float crease = std::min({seg(x, y, 66, 66, 70, 30, 1.2f), seg(x, y, 78, 72, 89, 42, 1.2f),
                                               seg(x, y, 38, 88, 52, 77, 1.2f)});
                a = std::max(cov(std::fabs(d + 1.6f) - 1.6f), std::min(cov(crease), a));
            }
            px[(j * W + i) * 4 + 3] = static_cast<uint8_t>(a * 255.0f + 0.5f);
        }
    }
    GLint prev = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev);
    glGenTextures(1, &ids[layer]);
    glBindTexture(GL_TEXTURE_2D, ids[layer]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev));
    return ids[layer];
}

// frame 2..48 pop over the score cell; mirror = home side.
inline void DrawThreeHand(ImDrawList* dl, ImFont* font, float cx, float bottom, float cellH,
                          ImU32 primary, ImU32 secondary, bool mirror, float frame) {
    if (frame < 2.0f || frame >= 48.0f) return;
    const float op = Smooth(2.0f, 10.0f, frame) * (1.0f - Smooth(38.0f, 48.0f, frame));
    const float pop = 0.84f + 0.18f * Smooth(2.0f, 12.0f, frame) - 0.02f * Smooth(12.0f, 22.0f, frame);
    const float h = cellH * 1.3f * pop, w = h * (112.0f / 126.0f);
    const ImVec2 p0(cx - w * 0.5f, bottom - h), p1(cx + w * 0.5f, bottom);
    const ImVec2 uv0(mirror ? 1.0f : 0.0f, 0.0f), uv1(mirror ? 0.0f : 1.0f, 1.0f);
    ImU32 accent = secondary;
    if (std::fabs(Luminance(accent) - Luminance(primary)) < 0.25f)
        accent = Luminance(primary) > 0.5f ? IM_COL32(12, 16, 28, 255) : IM_COL32(255, 255, 255, 255);
    const ImU32 dark = IM_COL32(5, 8, 15, 255);
    const ImTextureID fill = static_cast<ImTextureID>(static_cast<uintptr_t>(HandTexture(0)));
    const ImTextureID line = static_cast<ImTextureID>(static_cast<uintptr_t>(HandTexture(1)));
    dl->AddImage(fill, ImVec2(p0.x + 2.0f, p0.y + 2.0f), ImVec2(p1.x + 2.0f, p1.y + 2.0f), uv0, uv1,
                 WithAlpha(dark, 0.55f * op));
    dl->AddImage(fill, p0, p1, uv0, uv1, WithAlpha(primary, op));
    dl->AddImage(line, p0, p1, uv0, uv1, WithAlpha(accent, op));

    const float dir = mirror ? -1.0f : 1.0f;
    auto label = [&](float dx, float dy, float fs, float a) {
        const ImVec2 c(cx + dir * dx * w, bottom - dy * h);
        DrawCenteredText(dl, font, fs, ImVec2(c.x + 1.5f, c.y + 1.5f), WithAlpha(dark, a), "+3");
        DrawCenteredText(dl, font, fs, c, WithAlpha(accent, a), "+3");
    };
    label(0.07f, 0.29f, h * 0.22f, op);                     // in the palm
    const float up = 0.14f * Smooth(6.0f, 36.0f, frame);    // small ones float up beside the fingers
    label(-0.46f, 0.74f + up, h * 0.16f, op);
    label(0.56f, 0.78f + up, h * 0.16f, op);
}

} // namespace sb_detail

// --- Triggers called from main.cpp ---
inline void Scorebug_TriggerBurst(int side, int pts, int oldScore = -1) {
    if (side != 1 && side != 2) return;
    if (pts <= 0) return;
    g_sb.burstSide     = side;
    g_sb.burstPts      = pts;
    g_sb.burstOldScore = (oldScore >= 0) ? oldScore : std::max(0, (side == 1 ? g_sb.away.score : g_sb.home.score) - pts);
    g_sb.burstStart    = ImGui::GetTime();
    g_sb.burstDur      = (pts == 3 ? 52.0 : 42.0) / 30.0;
}

inline void Scorebug_TriggerPill(SbPillMode mode, const char* text, double dur = 3.0) {
    if (mode == SB_PILL_NONE || !text || !text[0]) return;
    g_sb.pillMode  = mode;
    sb_detail::UpperCopy(g_sb.pillText, sizeof(g_sb.pillText), text);
    g_sb.pillStart = ImGui::GetTime();
    g_sb.pillDur   = dur;
}

inline void Scorebug_TriggerSub(bool isAway, const SbPlayerSlot& inP, const SbPlayerSlot& outP, double dur = 4.2) {
    const double now = ImGui::GetTime();
    // If a sub drawer is currently active for the other team (or mid-animation), queue it so neither team is dropped
    if (g_sb.drawerMode == SB_DRAWER_SUB && (now - g_sb.drawerStart) < g_sb.drawerDur - 0.15) {
        if (g_sb.subQueueCount < 4) {
            auto& q = g_sb.subQueue[g_sb.subQueueCount++];
            q.isAway = isAway;
            q.inP    = inP;
            q.outP   = outP;
            q.dur    = dur;
        }
        return;
    }
    g_sb.drawerMode  = SB_DRAWER_SUB;
    g_sb.drawerAway  = isAway;
    g_sb.subIn       = inP;
    g_sb.subOut      = outP;
    g_sb.drawerStart = now;
    g_sb.drawerDur   = dur;
}

inline void Scorebug_TriggerInsight(
    bool isAway, const char* header, const char* tag,
    const char* line1, const char* line2,
    ImU32 accentCol, const SbPlayerSlot* optPlayer = nullptr, double dur = 4.6
) {
    g_sb.drawerMode   = SB_DRAWER_INSIGHT;
    g_sb.drawerAway   = isAway;
    g_sb.drawerStart  = ImGui::GetTime();
    g_sb.drawerDur    = std::max(2.4, dur);
    std::snprintf(g_sb.insHeader, sizeof(g_sb.insHeader), "%s", (header && header[0]) ? header : "INSIGHT");
    std::snprintf(g_sb.insTag,    sizeof(g_sb.insTag),    "%s", (tag && tag[0])       ? tag    : "");
    std::snprintf(g_sb.insLine1,  sizeof(g_sb.insLine1),  "%s", (line1 && line1[0])   ? line1  : "");
    std::snprintf(g_sb.insLine2,  sizeof(g_sb.insLine2),  "%s", (line2 && line2[0])   ? line2  : "");
    g_sb.insAccent  = accentCol ? accentCol : IM_COL32(245, 197, 24, 255);
    g_sb.insHasPort = (optPlayer && optPlayer->valid);
    if (g_sb.insHasPort) g_sb.insPlayer = *optPlayer;
    else                 g_sb.insPlayer = {};
}

inline void Scorebug_DismissToast() {
    g_sb.toastActive  = false;
    g_sb.toastInBonus = false;
    g_sb.toastLabel[0] = '\0';
    g_sb.toastBadge[0] = '\0';
    g_sb.toastPF       = -1;
    g_sb.toastTF       = -1;
    g_sb.toastPlayer   = {};
}

inline void Scorebug_DismissTimeoutPill() {
    if (g_sb.pillMode == SB_PILL_TIMEOUT) {
        g_sb.pillMode    = SB_PILL_NONE;
        g_sb.pillText[0] = '\0';
    }
}

inline void Scorebug_TriggerBio(bool isAway, const SbPlayerSlot& p, double dur = 4.5) {
    g_sb.drawerMode  = SB_DRAWER_BIO;
    g_sb.drawerAway  = isAway;
    g_sb.bioPlayer   = p;
    g_sb.drawerStart = ImGui::GetTime();
    g_sb.drawerDur   = dur;
}

inline void Scorebug_TriggerViolToast(const char* callName, double dur = 3.0) {
    if (!callName || !callName[0]) return;
    g_sb.toastActive  = true;
    g_sb.toastIsFoul  = false;
    g_sb.toastInBonus = false;
    g_sb.toastStart   = ImGui::GetTime();
    g_sb.toastDur     = std::max(1.5, dur);
    std::snprintf(g_sb.toastLabel, sizeof(g_sb.toastLabel), "%s", callName);
    g_sb.toastBadge[0] = '\0';
    g_sb.toastPF       = -1;
    g_sb.toastTF       = -1;
    g_sb.toastPlayer   = {};
}

inline void Scorebug_TriggerFoulToast(const char* callName, const char* badge,
                                      const SbPlayerSlot& player, int pf, int tf,
                                      bool inBonus, ImU32 teamPrimaryCol, double dur = 3.6) {
    if (!callName || !callName[0]) return;
    g_sb.toastActive  = true;
    g_sb.toastIsFoul  = true;
    g_sb.toastInBonus = inBonus;
    g_sb.toastStart   = ImGui::GetTime();
    g_sb.toastDur     = std::max(1.8, dur);
    std::snprintf(g_sb.toastLabel, sizeof(g_sb.toastLabel), "%s", callName);
    std::snprintf(g_sb.toastBadge, sizeof(g_sb.toastBadge), "%s", (badge && badge[0]) ? badge : "PF");
    g_sb.toastPF      = pf;
    g_sb.toastTF      = tf;
    g_sb.toastTeamCol = teamPrimaryCol ? teamPrimaryCol : IM_COL32(0, 119, 192, 255);
    g_sb.toastPlayer  = player;
}

inline void Scorebug_DrawToast(ImDrawList* dl, float sw, float sh, double now) {
    if (!g_sb.toastActive || !g_sb.toastLabel[0]) return;
    const double elapsed = now - g_sb.toastStart;
    if (elapsed < 0.0 || elapsed >= g_sb.toastDur) {
        g_sb.toastActive = false;
        return;
    }

    const float scale = std::clamp(sh / 1080.0f, 0.55f, 1.85f);
    const float margin = 18.0f * scale;

    const float inDur  = 0.34f;
    const float outDur = 0.26f;
    float slide = 1.0f;
    float alpha = 1.0f;
    if (elapsed < inDur) {
        const float u = static_cast<float>(elapsed / inDur);
        slide = sb_detail::EaseOutCubic(u);
        alpha = sb_detail::Clamp01(static_cast<float>(elapsed / 0.24));
    } else if (elapsed > g_sb.toastDur - outDur) {
        const float u = static_cast<float>((elapsed - (g_sb.toastDur - outDur)) / outDur);
        slide = 1.0f - sb_detail::EaseInCubic(u);
        alpha = sb_detail::Clamp01(1.0f - u);
    }

    ImFont* wideFont = g_sbWideFont ? g_sbWideFont : ImGui::GetFont();
    ImFont* condFont = g_sbCondFont ? g_sbCondFont : ImGui::GetFont();
    ImFont* nameFont = g_wipeNameFont ? g_wipeNameFont : condFont;

    const bool nbcCenterToast = (g_sb.style == SB_STYLE_NBC);
    const float nbcCoreH = (196.0f * (std::clamp(sh / 1080.0f, 0.55f, 1.85f) * 0.72f));
    const float nbcCoreTopY = std::floor(sh - 20.0f * scale - nbcCoreH);
    const float subsPillClearY = margin + 52.0f * std::clamp(std::min(sw / 1344.0f, sh / 756.0f), 0.55f, 2.20f);
    const ImU32 themeBarCol = (g_sb.style == SB_STYLE_NBC)     ? IM_COL32(245, 158, 11, 255)
                            : (g_sb.style == SB_STYLE_FANDUEL) ? IM_COL32(0, 168, 255, 255)
                            : (g_sb.style == SB_STYLE_2K25)    ? IM_COL32(241, 245, 249, 255)
                                                               : IM_COL32(239, 68, 68, 255);
    if (!g_sb.toastIsFoul) {
        // ---- Violation Pill (below upper-right SUBS pill, zero overlap) ----
        const float h = 82.0f * scale;
        const float tagFs = 22.0f * scale;
        const float valFs = 34.0f * scale;
        const char* tagStr = "VIOLATION";
        const float tagW = condFont->CalcTextSizeA(tagFs, FLT_MAX, 0.0f, tagStr).x;
        const float valW = nameFont->CalcTextSizeA(valFs, FLT_MAX, 0.0f, g_sb.toastLabel).x;
        const float barW = 10.0f * scale;
        const float padL = 22.0f * scale;
        const float padR = 24.0f * scale;
        const float gap  = 20.0f * scale;
        const float w = std::max(540.0f * scale, barW + padL + tagW + gap + valW + padR);

        float x0, x1, y0, y1;
        if (nbcCenterToast) {
            x0 = std::floor((sw - w) * 0.5f);
            x1 = x0 + w;
            y1 = nbcCoreTopY - 12.0f * scale + (1.0f - slide) * 18.0f * scale;
            y0 = y1 - h;
        } else {
            const float x1Base = sw - margin;
            const float slideOff = (w + margin + 8.0f * scale) * (1.0f - slide);
            x1 = x1Base + slideOff;
            x0 = x1 - w;
            y0 = subsPillClearY;
            y1 = y0 + h;
        }
        const float rad = 7.0f * scale;

        const ImU32 bgL = sb_detail::WithAlpha(IM_COL32(16, 19, 26, 245), alpha);
        const ImU32 bgR = sb_detail::WithAlpha(IM_COL32(25, 29, 38, 245), alpha);
        const ImU32 amber = sb_detail::WithAlpha(themeBarCol, alpha);
        const ImU32 border = sb_detail::WithAlpha(IM_COL32(255, 255, 255, 36), alpha);

        dl->AddRectFilled(ImVec2(x0, y0 + 4.0f * scale), ImVec2(x1, y1 + 4.0f * scale),
                          sb_detail::WithAlpha(IM_COL32(0, 0, 0, 120), alpha), rad);
        dl->AddRectFilledMultiColor(ImVec2(x0 + rad * 0.4f, y0), ImVec2(x1 - rad * 0.4f, y1), bgL, bgR, bgR, bgL);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), sb_detail::WithAlpha(IM_COL32(18, 21, 28, 242), alpha), rad);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + barW, y1), amber, rad, ImDrawFlags_RoundCornersLeft);
        dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), border, rad, 0, 1.0f);

        const float midY = (y0 + y1) * 0.5f;
        const ImVec2 tsz = condFont->CalcTextSizeA(tagFs, FLT_MAX, 0.0f, tagStr);
        dl->AddText(condFont, tagFs, ImVec2(x0 + barW + padL, midY - tsz.y * 0.5f), amber, tagStr);

        const float fitValFs = sb_detail::FitFontSize(nameFont, valFs, 14.0f * scale, g_sb.toastLabel,
                                                      w - barW - padL - tagW - gap - padR);
        const ImVec2 vsz = nameFont->CalcTextSizeA(fitValFs, FLT_MAX, 0.0f, g_sb.toastLabel);
        dl->AddText(nameFont, fitValFs, ImVec2(x1 - padR - vsz.x, midY - vsz.y * 0.5f),
                    sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), alpha), g_sb.toastLabel);
        return;
    }

    // ---- Player Foul Card (~560 x 112 px + 100 px portrait) ----
    const float w = 560.0f * scale;
    const float h = 112.0f * scale;
    const float barW = 9.0f * scale;
    const float portW = 100.0f * scale;
    const float rad = 9.0f * scale;

    float x0, x1, y0, y1;
    if (nbcCenterToast) {
        x0 = std::floor((sw - w) * 0.5f);
        x1 = x0 + w;
        y1 = nbcCoreTopY - 12.0f * scale + (1.0f - slide) * 18.0f * scale;
        y0 = y1 - h;
    } else {
        const float slideOff = (w + margin + 8.0f * scale) * (1.0f - slide);
        x1 = sw - margin + slideOff;
        x0 = x1 - w;
        y0 = subsPillClearY;
        y1 = y0 + h;
    }

    const ImU32 darkTeam = sb_detail::ScaleRgb(g_sb.toastTeamCol, 0.42f);
    const ImU32 bgL = sb_detail::WithAlpha(darkTeam, 0.96f * alpha);
    const ImU32 bgR = sb_detail::WithAlpha(IM_COL32(18, 22, 31, 246), alpha);
    const ImU32 red = sb_detail::WithAlpha(IM_COL32(239, 68, 68, 255), alpha);
    const ImU32 border = sb_detail::WithAlpha(IM_COL32(255, 255, 255, 38), alpha);

    // Shadow
    dl->AddRectFilled(ImVec2(x0, y0 + 5.0f * scale), ImVec2(x1, y1 + 5.0f * scale),
                      sb_detail::WithAlpha(IM_COL32(0, 0, 0, 140), alpha), rad);

    // Card background gradient clipped to rounded box
    dl->PushClipRect(ImVec2(x0, y0), ImVec2(x1, y1), true);
    dl->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x1, y1), bgL, bgR, bgR, bgL);
    dl->PopClipRect();

    // Red left accent bar
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + barW, y1), red, rad, ImDrawFlags_RoundCornersLeft);

    // Portrait slot
    const ImVec2 p0(x0 + barW, y0);
    const ImVec2 p1(x0 + barW + portW, y1);
    sb_detail::DrawPortrait(dl, g_sb.toastPlayer, p0, p1, 0.0f,
                            sb_detail::WithAlpha(IM_COL32(255, 255, 255, 36), alpha), false, alpha);
    dl->AddLine(ImVec2(p1.x, y0), ImVec2(p1.x, y1),
                sb_detail::WithAlpha(IM_COL32(255, 255, 255, 36), alpha), 1.0f);

    // Hairline border
    dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), border, rad, 0, 1.0f);

    // Body layout
    const float bodyL = p1.x + 14.0f * scale;
    const float bodyR = x1 - 14.0f * scale;
    const float bodyW = bodyR - bodyL;

    // Top row: foul label + badge
    const float badgeFs = 19.0f * scale;
    const char* badgeStr = g_sb.toastBadge[0] ? g_sb.toastBadge : "PF";
    const ImVec2 bsz = wideFont->CalcTextSizeA(badgeFs, FLT_MAX, 0.0f, badgeStr);
    const float bPadX = 11.0f * scale;
    const float bH = 31.0f * scale;
    const float bW = bsz.x + bPadX * 2.0f;
    const float bX0 = bodyR - bW;
    const float bY0 = y0 + 18.0f * scale;
    dl->AddRectFilled(ImVec2(bX0, bY0), ImVec2(bodyR, bY0 + bH), red, 6.0f * scale);
    sb_detail::DrawCenteredText(dl, wideFont, badgeFs, ImVec2(bX0 + bW * 0.5f, bY0 + bH * 0.5f),
                                sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), alpha), badgeStr);

    const float lblFs = sb_detail::FitFontSize(nameFont, 28.0f * scale, 18.0f * scale,
                                               g_sb.toastLabel, bodyW - bW - 14.0f * scale);
    const ImVec2 lsz = nameFont->CalcTextSizeA(lblFs, FLT_MAX, 0.0f, g_sb.toastLabel);
    dl->AddText(nameFont, lblFs, ImVec2(bodyL, bY0 + (bH - lsz.y) * 0.5f),
                sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), alpha), g_sb.toastLabel);

    // Bottom row: #jersey LASTNAME + P<pf> | T<tf>
    char cntBuf[28] = "";
    if (g_sb.toastPF >= 0 && g_sb.toastTF >= 0)
        std::snprintf(cntBuf, sizeof(cntBuf), "P%d | T%d", g_sb.toastPF, g_sb.toastTF);
    else if (g_sb.toastPF >= 0)
        std::snprintf(cntBuf, sizeof(cntBuf), "P%d", g_sb.toastPF);
    else if (g_sb.toastTF >= 0)
        std::snprintf(cntBuf, sizeof(cntBuf), "T%d", g_sb.toastTF);

    float cW = 0.0f;
    const float subY0 = y0 + 62.0f * scale;
    const float cH = 31.0f * scale;
    if (cntBuf[0]) {
        const float cFs = 20.0f * scale;
        const ImVec2 csz = condFont->CalcTextSizeA(cFs, FLT_MAX, 0.0f, cntBuf);
        cW = csz.x + 20.0f * scale;
        const float cX0 = bodyR - cW;
        dl->AddRectFilled(ImVec2(cX0, subY0), ImVec2(bodyR, subY0 + cH),
                          sb_detail::WithAlpha(IM_COL32(0, 0, 0, 120), alpha), 5.0f * scale);
        dl->AddRect(ImVec2(cX0, subY0), ImVec2(bodyR, subY0 + cH),
                    sb_detail::WithAlpha(IM_COL32(255, 255, 255, 36), alpha), 5.0f * scale, 0, 1.0f);
        sb_detail::DrawCenteredText(dl, condFont, cFs, ImVec2(cX0 + cW * 0.5f, subY0 + cH * 0.5f),
                                    sb_detail::WithAlpha(IM_COL32(253, 230, 138, 255), alpha), cntBuf);
    }

    char nameBuf[64] = "";
    if (g_sb.toastPlayer.valid && g_sb.toastPlayer.lastName[0]) {
        std::snprintf(nameBuf, sizeof(nameBuf), "#%d %s", g_sb.toastPlayer.jersey, g_sb.toastPlayer.lastName);
    } else if (g_sb.toastPlayer.lastName[0]) {
        std::snprintf(nameBuf, sizeof(nameBuf), "%s", g_sb.toastPlayer.lastName);
    }
    if (nameBuf[0]) {
        const float maxNameW = bodyW - (cW > 0.0f ? (cW + 10.0f * scale) : 0.0f);
        const float nFs = sb_detail::FitFontSize(condFont, 23.0f * scale, 16.0f * scale, nameBuf, maxNameW);
        const ImVec2 nsz = condFont->CalcTextSizeA(nFs, FLT_MAX, 0.0f, nameBuf);
        dl->AddText(condFont, nFs, ImVec2(bodyL, subY0 + (cH - nsz.y) * 0.5f),
                    sb_detail::WithAlpha(IM_COL32(226, 232, 240, 255), alpha), nameBuf);
    }

    // Optional TEAM BONUS micro-tag right below the card
    if (g_sb.toastInBonus) {
        const char* bonusStr = "TEAM BONUS";
        const float bpFs = 16.0f * scale;
        const ImVec2 bpsz = wideFont->CalcTextSizeA(bpFs, FLT_MAX, 0.0f, bonusStr);
        const float bpW = bpsz.x + 22.0f * scale;
        const float bpH = 26.0f * scale;
        const float bpY0 = y1 + 6.0f * scale;
        dl->AddRectFilled(ImVec2(x1 - bpW, bpY0), ImVec2(x1, bpY0 + bpH),
                          sb_detail::WithAlpha(IM_COL32(220, 38, 38, 255), alpha), 4.0f * scale);
        sb_detail::DrawCenteredText(dl, wideFont, bpFs, ImVec2(x1 - bpW * 0.5f, bpY0 + bpH * 0.5f),
                                    sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), alpha), bonusStr);
    }
}


namespace sb_detail {

// Rotates a single glyph / short text string by angleRad around center (zero shaders, zero FBOs)
inline void DrawRotatedText(ImDrawList* dl, ImFont* font, float fs, ImVec2 center, ImU32 col, const char* txt, float angleRad) {
    if (!font || !txt || !txt[0]) return;
    const ImVec2 sz = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, txt);
    const ImVec2 pos(center.x - sz.x * 0.5f, center.y - sz.y * 0.5f);
    const int vtxStart = dl->VtxBuffer.Size;
    dl->AddText(font, fs, pos, col, txt);
    const int vtxEnd = dl->VtxBuffer.Size;
    const float c = std::cos(angleRad);
    const float s = std::sin(angleRad);
    for (int i = vtxStart; i < vtxEnd; ++i) {
        ImVec2& p = dl->VtxBuffer[i].pos;
        const float dx = p.x - center.x;
        const float dy = p.y - center.y;
        p.x = center.x + dx * c - dy * s;
        p.y = center.y + dx * s + dy * c;
    }
}

// Draws a crisp 6-feather frosted NBC Peacock fan centered at apex
inline void DrawNbcPeacockFan(ImDrawList* dl, ImVec2 c, float u) {
    static const ImU32 kCols[6] = {
        IM_COL32(246, 189,  35, 255), // yellow
        IM_COL32(240, 114,  34, 255), // orange
        IM_COL32(218,  41,  56, 255), // red
        IM_COL32(138,  72, 168, 255), // purple
        IM_COL32( 36, 116, 198, 255), // blue
        IM_COL32( 46, 174,  92, 255), // green
    };
    const float fLen = 19.0f * u;
    const float fRad = 4.2f * u;
    for (int i = 0; i < 6; ++i) {
        const float ang = (-1.18f + 0.472f * i) - 1.5707963f;
        const ImVec2 tip(c.x + std::cos(ang) * fLen, c.y + std::sin(ang) * fLen);
        const ImVec2 mid(c.x + std::cos(ang) * (fLen * 0.55f), c.y + std::sin(ang) * (fLen * 0.55f));
        dl->AddLine(c, tip, IM_COL32(255, 255, 255, 65), fRad * 2.15f);
        dl->AddLine(c, mid, kCols[i], fRad * 1.65f);
        dl->AddCircleFilled(tip, fRad, kCols[i], 14);
        dl->AddCircle(tip, fRad, IM_COL32(255, 255, 255, 95), 14, 0.9f * u);
    }
    dl->AddCircleFilled(c, 3.0f * u, IM_COL32(245, 247, 250, 235), 12);
}

} // namespace sb_detail

// Centered flyout drawer for NBC Peacock (foul/sub/insight — clears joystick & right buttons)
inline void Scorebug_DrawCenteredSubDrawer(ImDrawList* dl, float sw, float sh, double now,
                                           float anchorTopY, const CachedTexture& awayLogo,
                                           const CachedTexture& homeLogo, float scale,
                                           ImFont* wideFont, ImFont* condFont) {
    if (g_sb.drawerMode == SB_DRAWER_NONE) return;
    const double dElapsed = now - g_sb.drawerStart;
    if (dElapsed < 0.0 || dElapsed >= g_sb.drawerDur) {
        if (g_sb.drawerMode == SB_DRAWER_SUB && g_sb.subQueueCount > 0) {
            const auto next = g_sb.subQueue[0];
            for (int qi = 1; qi < g_sb.subQueueCount; ++qi) g_sb.subQueue[qi - 1] = g_sb.subQueue[qi];
            g_sb.subQueueCount--;
            g_sb.drawerMode  = SB_DRAWER_SUB;
            g_sb.drawerAway  = next.isAway;
            g_sb.subIn       = next.inP;
            g_sb.subOut      = next.outP;
            g_sb.drawerStart = now;
            g_sb.drawerDur   = next.dur;
        } else {
            g_sb.drawerMode = SB_DRAWER_NONE;
        }
        return;
    }
    float slide = 1.0f;
    if (dElapsed < 0.28) slide = sb_detail::EaseOutCubic(static_cast<float>(dElapsed / 0.28));
    else if (dElapsed > g_sb.drawerDur - 0.26) slide = 1.0f - sb_detail::EaseInCubic(static_cast<float>((dElapsed - (g_sb.drawerDur - 0.26)) / 0.26));

    const SbTeamInfo& dt = g_sb.drawerAway ? g_sb.away : g_sb.home;
    const CachedTexture& dLogo = g_sb.drawerAway ? awayLogo : homeLogo;
    ImU32 pri = dt.primary, sec = dt.secondary;
    sb_detail::LookupBroadcastPalette(dt.abbrev, SB_STYLE_NBC, pri, sec);
    const ImU32 darkBg = sb_detail::ScaleRgb(pri, 0.38f);

    const float w = 490.0f * scale;
    const float h = (g_sb.drawerMode == SB_DRAWER_SUB) ? (96.0f * scale) : (78.0f * scale);
    const float x0 = std::floor((sw - w) * 0.5f);
    const float y1 = anchorTopY - 12.0f * scale + (1.0f - slide) * 20.0f * scale;
    const float y0 = y1 - h;
    const float rad = 7.0f * scale;

    dl->AddRectFilled(ImVec2(x0, y0 + 4.0f * scale), ImVec2(x0 + w, y1 + 4.0f * scale),
                      sb_detail::WithAlpha(IM_COL32(0, 0, 0, 145), slide), rad);
    dl->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x0 + w, y1),
                                sb_detail::WithAlpha(darkBg, 0.96f * slide),
                                sb_detail::WithAlpha(IM_COL32(18, 20, 26, 248), slide),
                                sb_detail::WithAlpha(IM_COL32(14, 16, 22, 250), slide),
                                sb_detail::WithAlpha(darkBg, 0.96f * slide));
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + w, y0 + 3.0f * scale),
                      sb_detail::WithAlpha(pri, slide), rad, ImDrawFlags_RoundCornersTop);
    dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + w, y1),
                sb_detail::WithAlpha(IM_COL32(255, 255, 255, 48), slide), rad, 0, 1.0f);

    if (dLogo.id != 0) {
        sb_detail::DrawZoomedLogo(dl, dLogo, ImVec2(x0, y0), ImVec2(x0 + w, y1), 1.55f, 0.5f, 0.14f * slide);
    }

    char ab[12]; sb_detail::UpperCopy(ab, sizeof(ab), dt.abbrev);
    if (g_sb.drawerMode == SB_DRAWER_SUB) {
        char hdr[48];
        std::snprintf(hdr, sizeof(hdr), "%s  •  SUBSTITUTION%s", ab, g_sb.drawerAway ? " (AWAY)" : " (HOME)");
        dl->AddText(condFont, 15.0f * scale, ImVec2(x0 + 14.0f * scale, y0 + 7.0f * scale),
                    sb_detail::WithAlpha(IM_COL32(245, 236, 89, 255), slide), hdr);
        const float colW = (w - 32.0f * scale) * 0.5f;
        for (int r = 0; r < 2; ++r) {
            const bool isIn = (r == 0);
            const SbPlayerSlot& p = isIn ? g_sb.subIn : g_sb.subOut;
            const float cx0 = x0 + 12.0f * scale + r * (colW + 8.0f * scale);
            const float ry = y0 + 32.0f * scale;
            const float pSz = 48.0f * scale;
            const ImU32 ring = isIn ? IM_COL32(34, 197, 94, 255) : IM_COL32(239, 68, 68, 255);
            sb_detail::DrawPortrait(dl, p, ImVec2(cx0, ry), ImVec2(cx0 + pSz, ry + pSz), 4.0f * scale, ring, false, slide);
            dl->AddRectFilled(ImVec2(cx0 + pSz + 8.0f * scale, ry + 2.0f * scale),
                              ImVec2(cx0 + pSz + 44.0f * scale, ry + 20.0f * scale),
                              sb_detail::WithAlpha(ring, slide), 3.0f * scale);
            sb_detail::DrawCenteredText(dl, condFont, 13.0f * scale,
                                        ImVec2(cx0 + pSz + 26.0f * scale, ry + 11.0f * scale),
                                        sb_detail::WithAlpha(isIn ? IM_COL32(5, 46, 22, 255) : IM_COL32(255, 255, 255, 255), slide),
                                        isIn ? "IN" : "OUT");
            char nm[40];
            if (p.lastName[0]) std::snprintf(nm, sizeof(nm), "#%d %s", p.jersey, p.lastName);
            else std::snprintf(nm, sizeof(nm), "PLAYER");
            const float nmFs = sb_detail::FitFontSize(wideFont, 17.5f * scale, 12.0f * scale, nm, colW - pSz - 12.0f * scale);
            dl->AddText(wideFont, nmFs, ImVec2(cx0 + pSz + 8.0f * scale, ry + 24.0f * scale),
                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), slide), nm);
        }
    } else {
        const char* hdr = (g_sb.drawerMode == SB_DRAWER_INSIGHT) ? g_sb.insHeader : g_sb.bioPlayer.lastName;
        const char* l1  = (g_sb.drawerMode == SB_DRAWER_INSIGHT) ? g_sb.insLine1  : "";
        dl->AddText(wideFont, 18.0f * scale, ImVec2(x0 + 16.0f * scale, y0 + 14.0f * scale),
                    sb_detail::WithAlpha(IM_COL32(245, 236, 89, 255), slide), hdr ? hdr : ab);
        if (l1 && l1[0]) {
            dl->AddText(condFont, 21.0f * scale, ImVec2(x0 + 16.0f * scale, y0 + 40.0f * scale),
                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), slide), l1);
        }
    }
}

// Polished NBC Peacock layout matching real broadcast ref 1000025639.png
inline void Scorebug_DrawNBC(ImDrawList* dl, float sw, float sh, double now,
                             const CachedTexture& awayLogo, const CachedTexture& homeLogo,
                             ImFont* wideFont, ImFont* condFont) {
    const float scale = std::clamp(sh / 1080.0f, 0.55f, 1.85f);
    const float u = scale * 0.72f; // 975*0.72 = 702px @ 1080p (~468px @ 720p)
    const float sbW = 975.0f * u;
    const float sbH = 196.0f * u;
    const float x0 = std::floor((sw - sbW) * 0.5f);
    const float y0 = std::floor(sh - 20.0f * scale - sbH);

    const float SB_TOP = y0 + 18.0f * u;
    const float SB_MID = y0 + 124.0f * u;
    const float SB_BOT = y0 + 178.0f * u;
    const float centerX = x0 + 487.5f * u;
    const float clkL = x0 + 382.0f * u;
    const float clkR = x0 + 593.0f * u;
    const float tagW = 54.0f * u;

    ImU32 awayPri = g_sb.away.primary, awaySec = g_sb.away.secondary;
    ImU32 homePri = g_sb.home.primary, homeSec = g_sb.home.secondary;
    sb_detail::LookupBroadcastPalette(g_sb.away.abbrev, SB_STYLE_NBC, awayPri, awaySec);
    sb_detail::LookupBroadcastPalette(g_sb.home.abbrev, SB_STYLE_NBC, homePri, homeSec);

    const double bElapsed = now - g_sb.burstStart;
    const bool  bLive  = bElapsed >= 0.0 && bElapsed < g_sb.burstDur;
    const float bEnd   = static_cast<float>(g_sb.burstDur * 30.0);
    const float aFrame = (bLive && g_sb.burstSide == 1) ? static_cast<float>(bElapsed * 30.0) : -1.0f;
    const float hFrame = (bLive && g_sb.burstSide == 2) ? static_cast<float>(bElapsed * 30.0) : -1.0f;

    // Grounded soft shadow
    dl->AddRectFilled(ImVec2(x0 + 2.0f * u, SB_TOP + 5.0f * u), ImVec2(x0 + sbW - 2.0f * u, SB_BOT + 5.0f * u),
                      IM_COL32(0, 0, 0, 128), 6.0f * u);

    // Away side: off-white flat score panel (team-colored number!) + solid team-color outer vertical strip
    dl->AddRectFilled(ImVec2(x0, SB_TOP), ImVec2(clkL, SB_MID), IM_COL32(246, 247, 250, 255), 5.0f * u, ImDrawFlags_RoundCornersTopLeft);
    dl->AddRectFilled(ImVec2(x0, SB_TOP), ImVec2(x0 + tagW, SB_MID), awayPri, 5.0f * u, ImDrawFlags_RoundCornersTopLeft);
    // Home side: deep charcoal flat score panel (accent/gold number!) + solid team-color outer vertical strip
    dl->AddRectFilled(ImVec2(clkR, SB_TOP), ImVec2(x0 + sbW, SB_MID), IM_COL32(34, 37, 42, 255), 5.0f * u, ImDrawFlags_RoundCornersTopRight);
    dl->AddRectFilled(ImVec2(x0 + sbW - tagW, SB_TOP), ImVec2(x0 + sbW, SB_MID), homePri, 5.0f * u, ImDrawFlags_RoundCornersTopRight);

    // Subtle pinched curly-brace divider ({ / }) between logo medallion and score cell (matches 1000025639.png)
    auto drawBrace = [&](float bx, float dir, ImU32 col) {
        const float midY = (SB_TOP + SB_MID) * 0.5f;
        const float topY = SB_TOP + 16.0f * u;
        const float botY = SB_MID - 16.0f * u;
        dl->AddLine(ImVec2(bx, topY), ImVec2(bx, midY - 7.0f * u), col, 1.8f * u);
        dl->AddLine(ImVec2(bx, midY + 7.0f * u), ImVec2(bx, botY), col, 1.8f * u);
        dl->AddLine(ImVec2(bx, midY - 7.0f * u), ImVec2(bx + dir * 7.0f * u, midY), col, 1.8f * u);
        dl->AddLine(ImVec2(bx + dir * 7.0f * u, midY), ImVec2(bx, midY + 7.0f * u), col, 1.8f * u);
    };
    drawBrace(x0 + 216.0f * u, -1.0f, IM_COL32(180, 186, 196, 210));
    drawBrace(x0 + 759.0f * u, +1.0f, IM_COL32(220, 224, 232, 160));

    // Score sweeps (V11 animations preserved)
    const float wingW = clkL - x0;
    if (aFrame >= 0.0f) sb_detail::DrawScoreSweep(dl, x0, clkL, SB_TOP, SB_MID, x0, wingW, awayPri, aFrame, bEnd);
    if (hFrame >= 0.0f) sb_detail::DrawScoreSweep(dl, clkR, x0 + sbW, SB_TOP, SB_MID, x0 + sbW, wingW, homePri, hFrame, bEnd);

    // Circular logo medallions inside thin metallic rims
    const ImVec2 aMed(x0 + 135.0f * u, (SB_TOP + SB_MID) * 0.5f);
    const ImVec2 hMed(x0 + 840.0f * u, (SB_TOP + SB_MID) * 0.5f);
    const float medR = 40.0f * u;
    dl->AddCircleFilled(aMed, medR, sb_detail::MixRgb(awayPri, IM_COL32(16, 20, 28, 255), 0.25f), 32);
    dl->AddCircle(aMed, medR, IM_COL32(204, 210, 220, 210), 32, 1.8f * u);
    dl->AddCircleFilled(hMed, medR, sb_detail::MixRgb(homePri, IM_COL32(16, 20, 28, 255), 0.25f), 32);
    dl->AddCircle(hMed, medR, IM_COL32(204, 210, 220, 210), 32, 1.8f * u);

    const float lHalf = 34.0f * u;
    if (awayLogo.id != 0)
        sb_detail::DrawTeamLogo(dl, awayLogo, ImVec2(aMed.x - lHalf, aMed.y - lHalf), ImVec2(aMed.x + lHalf, aMed.y + lHalf),
                                x0, wingW, false, awayPri, aFrame, bEnd, g_sb.away.logoKey);
    else
        sb_detail::DrawFallbackCrest(dl, aMed, 38.0f * u, g_sb.away.abbrev);

    if (homeLogo.id != 0)
        sb_detail::DrawTeamLogo(dl, homeLogo, ImVec2(hMed.x - lHalf, hMed.y - lHalf), ImVec2(hMed.x + lHalf, hMed.y + lHalf),
                                x0 + sbW, wingW, true, homePri, hFrame, bEnd, g_sb.home.logoKey);
    else
        sb_detail::DrawFallbackCrest(dl, hMed, 38.0f * u, g_sb.home.abbrev);

    // Sideways rotated 3-letter team tags flush on outer edge strips
    // Away: rotated -90 deg CCW (bottom-to-top) | Home: rotated +90 deg CW (top-to-bottom)
    char aAb[12], hAb[12];
    sb_detail::UpperCopy(aAb, sizeof(aAb), g_sb.away.abbrev);
    sb_detail::UpperCopy(hAb, sizeof(hAb), g_sb.home.abbrev);
    ImFont* tagFont = g_wipeNameFont ? g_wipeNameFont : wideFont;
    const ImU32 aTagCol = (sb_detail::Luminance(awaySec) > 0.35f) ? awaySec : IM_COL32(250, 252, 255, 255);
    const ImU32 hTagCol = (sb_detail::Luminance(homeSec) > 0.35f) ? homeSec : IM_COL32(250, 252, 255, 255);
    sb_detail::DrawRotatedText(dl, tagFont, 31.0f * u, ImVec2(x0 + tagW * 0.5f, (SB_TOP + SB_MID) * 0.5f), aTagCol, aAb, -1.5707963f);
    sb_detail::DrawRotatedText(dl, tagFont, 31.0f * u, ImVec2(x0 + sbW - tagW * 0.5f, (SB_TOP + SB_MID) * 0.5f), hTagCol, hAb, +1.5707963f);

    // High-contrast scores (orange/primary on white left panel, gold/secondary on dark right panel)
    const ImU32 aNumCol = (sb_detail::Luminance(awaySec) > 0.25f && sb_detail::Luminance(awaySec) < 0.85f) ? awaySec : awayPri;
    const ImU32 hNumCol = (sb_detail::Luminance(homeSec) > 0.35f) ? homeSec : IM_COL32(250, 252, 255, 255);
    const float scW = 152.0f * u;
    sb_detail::DrawScoreTransition(dl, wideFont, clkL - scW - 6.0f * u, SB_TOP + 2.0f * u, scW, SB_MID - SB_TOP,
                                   g_sb.away.score, aNumCol, g_sb.burstPts, g_sb.burstOldScore, aFrame, scale * 1.18f);
    sb_detail::DrawScoreTransition(dl, wideFont, clkR + 6.0f * u, SB_TOP + 2.0f * u, scW, SB_MID - SB_TOP,
                                   g_sb.home.score, hNumCol, g_sb.burstPts, g_sb.burstOldScore, hFrame, scale * 1.18f);
    if (g_sb.burstPts == 3) {
        sb_detail::DrawThreeHand(dl, wideFont, clkL - scW * 0.5f, SB_MID, SB_MID - SB_TOP, awayPri, awaySec, false, aFrame);
        sb_detail::DrawThreeHand(dl, wideFont, clkR + scW * 0.5f, SB_MID, SB_MID - SB_TOP, homePri, homeSec, true, hFrame);
    }

    // Center dark charcoal clock block with mini "peacock" + 6-dot mark INSIDE top (matches 1000025639.png)
    dl->AddRectFilledMultiColor(ImVec2(clkL, SB_TOP), ImVec2(clkR, SB_MID),
                                IM_COL32(46, 50, 58, 252), IM_COL32(46, 50, 58, 252),
                                IM_COL32(28, 31, 38, 254), IM_COL32(28, 31, 38, 254));
    dl->AddLine(ImVec2(clkL, SB_TOP), ImVec2(clkL, SB_MID), IM_COL32(255, 255, 255, 38), 1.0f);
    dl->AddLine(ImVec2(clkR, SB_TOP), ImVec2(clkR, SB_MID), IM_COL32(255, 255, 255, 38), 1.0f);

    // Compact "peacock" wordmark + 6-dot vertical micro-logo inside clock box header
    static const ImU32 kPDots[6] = {
        IM_COL32(246, 189, 35, 255), IM_COL32(240, 114, 34, 255), IM_COL32(218, 41, 56, 255),
        IM_COL32(138, 72, 168, 255), IM_COL32(36, 116, 198, 255), IM_COL32(46, 174, 92, 255)
    };
    sb_detail::DrawCenteredText(dl, condFont, 18.0f * u, ImVec2(centerX - 8.0f * u, SB_TOP + 15.0f * u),
                                IM_COL32(236, 240, 246, 240), "peacock");
    for (int di = 0; di < 6; ++di) {
        const float dx = centerX + 38.0f * u + (di % 2) * 5.2f * u;
        const float dy = SB_TOP + 9.0f * u + (di / 2) * 5.2f * u;
        dl->AddCircleFilled(ImVec2(dx, dy), 2.1f * u, kPDots[di], 10);
    }

    char clkBuf[16];
    if (g_sb.hasClock) sb_detail::FormatClock(g_sb.clockSec, clkBuf, sizeof(clkBuf));
    else std::snprintf(clkBuf, sizeof(clkBuf), "0:00");
    const float clkFs = sb_detail::FitFontSize(wideFont, 48.0f * u, 28.0f * u, clkBuf, (clkR - clkL) - 18.0f * u);
    sb_detail::DrawCenteredText(dl, wideFont, clkFs, ImVec2(centerX, SB_TOP + 54.0f * u),
                                IM_COL32(252, 253, 255, 255), clkBuf);

    // Plain clean "1ST   24" bottom row (red highlight only when shot clock <= 5)
    char qBuf[12], scBuf[12];
    sb_detail::FormatQuarter(g_sb.quarter, qBuf, sizeof(qBuf));
    if (g_sb.hasShotClock) std::snprintf(scBuf, sizeof(scBuf), "%d", std::clamp(g_sb.shotClock, 0, 24));
    else std::snprintf(scBuf, sizeof(scBuf), "24");
    const bool scLow = g_sb.hasShotClock && g_sb.shotClock <= 5;
    sb_detail::DrawCenteredText(dl, condFont, 27.0f * u, ImVec2(centerX - 46.0f * u, SB_TOP + 88.0f * u),
                                IM_COL32(236, 240, 246, 245), qBuf);
    if (scLow) {
        dl->AddRectFilled(ImVec2(centerX + 20.0f * u, SB_TOP + 76.0f * u), ImVec2(centerX + 74.0f * u, SB_TOP + 100.0f * u),
                          IM_COL32(220, 38, 38, 255), 3.0f * u);
    }
    sb_detail::DrawCenteredText(dl, wideFont, 25.0f * u, ImVec2(centerX + 47.0f * u, SB_TOP + 88.0f * u),
                                IM_COL32(252, 253, 255, 255), scBuf);

    // Smoky charcoal bottom strip + 7 timeout dashes + FOULS: X + centered tag
    dl->AddRectFilledMultiColor(ImVec2(x0, SB_MID), ImVec2(x0 + sbW, SB_BOT),
                                IM_COL32(54, 57, 62, 240), IM_COL32(54, 57, 62, 240),
                                IM_COL32(34, 36, 40, 246), IM_COL32(34, 36, 40, 246));
    dl->AddLine(ImVec2(x0, SB_MID), ImVec2(x0 + sbW, SB_MID), IM_COL32(200, 206, 214, 120), 1.2f * u);
    for (int i = 0; i < 7; ++i) {
        const float ax = x0 + 22.0f * u + i * 24.0f * u;
        dl->AddRectFilled(ImVec2(ax, SB_MID + 4.0f * u), ImVec2(ax + 19.0f * u, SB_MID + 8.5f * u),
                          (i < g_sb.away.timeoutsLeft) ? IM_COL32(246, 248, 252, 240) : IM_COL32(255, 255, 255, 42), 1.0f * u);
        const float hx = x0 + sbW - 22.0f * u - (i + 1) * 24.0f * u;
        dl->AddRectFilled(ImVec2(hx + 5.0f * u, SB_MID + 4.0f * u), ImVec2(hx + 24.0f * u, SB_MID + 8.5f * u),
                          (i < g_sb.home.timeoutsLeft) ? IM_COL32(246, 248, 252, 240) : IM_COL32(255, 255, 255, 42), 1.0f * u);
    }
    char aFoul[24], hFoul[24];
    std::snprintf(aFoul, sizeof(aFoul), "FOULS: %d", g_sb.away.fouls);
    std::snprintf(hFoul, sizeof(hFoul), "FOULS: %d", g_sb.home.fouls);
    dl->AddText(condFont, 21.0f * u, ImVec2(x0 + 36.0f * u, SB_MID + 17.0f * u), IM_COL32(240, 243, 248, 255), aFoul);
    const ImVec2 hfsz = condFont->CalcTextSizeA(21.0f * u, FLT_MAX, 0.0f, hFoul);
    dl->AddText(condFont, 21.0f * u, ImVec2(x0 + sbW - 36.0f * u - hfsz.x, SB_MID + 17.0f * u), IM_COL32(240, 243, 248, 255), hFoul);
    sb_detail::DrawCenteredText(dl, condFont, 21.0f * u, ImVec2(centerX, SB_MID + 28.0f * u),
                                IM_COL32(236, 240, 246, 238), "NBA ON NBC  •  TIP-OFF");

    // Centered NBC drawers & toast (clears left joystick & right buttons)
    Scorebug_DrawCenteredSubDrawer(dl, sw, sh, now, SB_TOP, awayLogo, homeLogo, scale, wideFont, condFont);
    Scorebug_DrawToast(dl, sw, sh, now);
}

// FanDuel Sports Network rounded capsule bar matching 1000025638.png
inline void Scorebug_DrawFanDuel(ImDrawList* dl, float sw, float sh, double now,
                                 const CachedTexture& awayLogo, const CachedTexture& homeLogo,
                                 ImFont* wideFont, ImFont* condFont) {
    const float scale = std::clamp(sh / 1080.0f, 0.55f, 1.85f);
    const float u = scale * 0.72f;
    const float sbW = 940.0f * u;
    const float barH = 92.0f * u;
    const float stripH = 26.0f * u;
    const float x0 = std::floor((sw - sbW) * 0.5f);
    const float y0 = std::floor(sh - 24.0f * scale - (barH + stripH));
    const float yMid = y0 + barH;
    const float yBot = yMid + stripH;
    const float centerX = x0 + sbW * 0.5f;
    const float clkW = 246.0f * u;
    const float clkL = centerX - clkW * 0.5f;
    const float clkR = centerX + clkW * 0.5f;
    const float rad = 11.0f * u;

    const ImU32 awayPri = g_sb.away.primary;
    const ImU32 homePri = g_sb.home.primary;
    const ImU32 homeDark = sb_detail::ScaleRgb(homePri, 0.52f);

    const double bElapsed = now - g_sb.burstStart;
    const bool  bLive  = bElapsed >= 0.0 && bElapsed < g_sb.burstDur;
    const float bEnd   = static_cast<float>(g_sb.burstDur * 30.0);
    const float aFrame = (bLive && g_sb.burstSide == 1) ? static_cast<float>(bElapsed * 30.0) : -1.0f;
    const float hFrame = (bLive && g_sb.burstSide == 2) ? static_cast<float>(bElapsed * 30.0) : -1.0f;

    // Optional thin promo/status header strip with diagonal /// hash ticks when a pill is active
    if (g_sb.pillMode != SB_PILL_NONE && g_sb.pillText[0]) {
        const float ph = 28.0f * u;
        const float px0 = x0 + 64.0f * u, px1 = x0 + sbW - 64.0f * u;
        const float py0 = y0 - ph + 2.0f * u;
        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px1, y0 + 2.0f * u), IM_COL32(28, 32, 38, 236), 6.0f * u, ImDrawFlags_RoundCornersTop);
        for (int s = 0; s < 3; ++s) {
            const float lx = px0 + 14.0f * u + s * 10.0f * u;
            dl->AddLine(ImVec2(lx, y0 - 5.0f * u), ImVec2(lx + 7.0f * u, py0 + 6.0f * u), IM_COL32(226, 232, 240, 210), 2.0f * u);
            const float rx = px1 - 14.0f * u - s * 10.0f * u;
            dl->AddLine(ImVec2(rx, y0 - 5.0f * u), ImVec2(rx - 7.0f * u, py0 + 6.0f * u), IM_COL32(226, 232, 240, 210), 2.0f * u);
        }
        sb_detail::DrawCenteredText(dl, condFont, 18.0f * u, ImVec2(centerX, (py0 + y0) * 0.5f),
                                    IM_COL32(250, 252, 255, 255), g_sb.pillText);
    }

    // Soft outer capsule shadow
    dl->AddRectFilled(ImVec2(x0 + 2.0f * u, y0 + 5.0f * u), ImVec2(x0 + sbW - 2.0f * u, yBot + 5.0f * u),
                      IM_COL32(0, 0, 0, 140), rad);

    // Away wing: sleek metallic silver/light-gray capsule gradient (matches MIN wing in 1000025638.png)
    dl->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(clkL, yMid),
                                IM_COL32(204, 208, 216, 255), IM_COL32(204, 208, 216, 255),
                                IM_COL32(142, 148, 158, 255), IM_COL32(142, 148, 158, 255));
    // Away raised score cell
    const float scW = 132.0f * u;
    dl->AddRectFilledMultiColor(ImVec2(clkL - scW, y0), ImVec2(clkL, yMid),
                                IM_COL32(240, 242, 246, 255), IM_COL32(224, 228, 234, 255),
                                IM_COL32(188, 194, 202, 255), IM_COL32(204, 208, 214, 255));

    // Home wing: deep team primary gradient (matches MIL wing in 1000025638.png)
    dl->AddRectFilledMultiColor(ImVec2(clkR, y0), ImVec2(x0 + sbW, yMid),
                                homePri, homePri, homeDark, homeDark);
    dl->AddRectFilled(ImVec2(clkR, y0), ImVec2(clkR + scW, yMid), sb_detail::ScaleRgb(homePri, 0.72f));

    // Score sweeps (V11)
    const float wingW = clkL - x0;
    if (aFrame >= 0.0f) sb_detail::DrawScoreSweep(dl, x0, clkL, y0, yMid, x0, wingW, awayPri, aFrame, bEnd);
    if (hFrame >= 0.0f) sb_detail::DrawScoreSweep(dl, clkR, x0 + sbW, y0, yMid, x0 + sbW, wingW, homePri, hFrame, bEnd);

    // Logos
    const float lBox = 72.0f * u;
    const float lY = y0 + (barH - lBox) * 0.5f;
    if (awayLogo.id != 0)
        sb_detail::DrawTeamLogo(dl, awayLogo, ImVec2(x0 + 18.0f * u, lY), ImVec2(x0 + 18.0f * u + lBox, lY + lBox),
                                x0, wingW, false, awayPri, aFrame, bEnd, g_sb.away.logoKey);
    else
        sb_detail::DrawFallbackCrest(dl, ImVec2(x0 + 54.0f * u, lY + lBox * 0.5f), 38.0f * u, g_sb.away.abbrev);
    if (homeLogo.id != 0)
        sb_detail::DrawTeamLogo(dl, homeLogo, ImVec2(x0 + sbW - 18.0f * u - lBox, lY), ImVec2(x0 + sbW - 18.0f * u, lY + lBox),
                                x0 + sbW, wingW, true, homePri, hFrame, bEnd, g_sb.home.logoKey);
    else
        sb_detail::DrawFallbackCrest(dl, ImVec2(x0 + sbW - 54.0f * u, lY + lBox * 0.5f), 38.0f * u, g_sb.home.abbrev);

    // Bold horizontal team tags
    char aAb[12], hAb[12];
    sb_detail::UpperCopy(aAb, sizeof(aAb), g_sb.away.abbrev);
    sb_detail::UpperCopy(hAb, sizeof(hAb), g_sb.home.abbrev);
    ImFont* abbrFont = g_wipeNameFont ? g_wipeNameFont : wideFont;
    sb_detail::DrawCenteredText(dl, abbrFont, 44.0f * u, ImVec2(x0 + 154.0f * u, y0 + barH * 0.50f),
                                IM_COL32(18, 22, 28, 255), aAb);
    sb_detail::DrawCenteredText(dl, abbrFont, 44.0f * u, ImVec2(x0 + sbW - 154.0f * u, y0 + barH * 0.50f),
                                IM_COL32(250, 252, 255, 255), hAb);

    // High-contrast scores
    const ImU32 hNumCol = (sb_detail::Luminance(homePri) > 0.62f) ? IM_COL32(18, 22, 30, 255) : IM_COL32(252, 253, 255, 255);
    sb_detail::DrawScoreTransition(dl, wideFont, clkL - scW, y0, scW, barH,
                                   g_sb.away.score, IM_COL32(14, 18, 24, 255), g_sb.burstPts, g_sb.burstOldScore, aFrame, scale * 1.15f);
    sb_detail::DrawScoreTransition(dl, wideFont, clkR, y0, scW, barH,
                                   g_sb.home.score, hNumCol, g_sb.burstPts, g_sb.burstOldScore, hFrame, scale * 1.15f);
    if (g_sb.burstPts == 3) {
        sb_detail::DrawThreeHand(dl, wideFont, clkL - scW * 0.5f, yMid, barH, awayPri, g_sb.away.secondary, false, aFrame);
        sb_detail::DrawThreeHand(dl, wideFont, clkR + scW * 0.5f, yMid, barH, homePri, g_sb.home.secondary, true, hFrame);
    }

    // Matte black center single-line clock hub ("1ST  10:54  10")
    dl->AddRectFilled(ImVec2(clkL, y0), ImVec2(clkR, yMid), IM_COL32(16, 18, 22, 255));
    char qBuf[12], clkBuf[16], scBuf[12];
    sb_detail::FormatQuarter(g_sb.quarter, qBuf, sizeof(qBuf));
    if (g_sb.hasClock) sb_detail::FormatClock(g_sb.clockSec, clkBuf, sizeof(clkBuf));
    else std::snprintf(clkBuf, sizeof(clkBuf), "0:00");
    if (g_sb.hasShotClock) std::snprintf(scBuf, sizeof(scBuf), "%d", std::clamp(g_sb.shotClock, 0, 24));
    else std::snprintf(scBuf, sizeof(scBuf), "24");
    const bool scLow = g_sb.hasShotClock && g_sb.shotClock <= 5;
    sb_detail::DrawCenteredText(dl, condFont, 25.0f * u, ImVec2(clkL + 38.0f * u, y0 + barH * 0.52f),
                                IM_COL32(226, 232, 242, 245), qBuf);
    const float clkFs = sb_detail::FitFontSize(wideFont, 40.0f * u, 24.0f * u, clkBuf, 118.0f * u);
    sb_detail::DrawCenteredText(dl, wideFont, clkFs, ImVec2(centerX + 4.0f * u, y0 + barH * 0.50f),
                                IM_COL32(252, 253, 255, 255), clkBuf);
    sb_detail::DrawCenteredText(dl, wideFont, 24.0f * u, ImVec2(clkR - 30.0f * u, y0 + barH * 0.52f),
                                scLow ? IM_COL32(248, 84, 84, 255) : IM_COL32(226, 232, 242, 245), scBuf);

    // Thin dark bottom strip with 7 crisp white timeout dashes + live FOULS: X
    dl->AddRectFilled(ImVec2(x0, yMid), ImVec2(x0 + sbW, yBot), IM_COL32(26, 29, 34, 246), rad, ImDrawFlags_RoundCornersBottom);
    dl->AddLine(ImVec2(x0, yMid), ImVec2(x0 + sbW, yMid), IM_COL32(255, 255, 255, 48), 1.0f);
    for (int i = 0; i < 7; ++i) {
        const float ax = x0 + 96.0f * u + i * 24.0f * u;
        dl->AddRectFilled(ImVec2(ax, yMid + 10.0f * u), ImVec2(ax + 18.0f * u, yMid + 15.0f * u),
                          (i < g_sb.away.timeoutsLeft) ? IM_COL32(248, 250, 252, 245) : IM_COL32(255, 255, 255, 44), 1.0f * u);
        const float hx = x0 + sbW - 96.0f * u - (i + 1) * 24.0f * u;
        dl->AddRectFilled(ImVec2(hx + 6.0f * u, yMid + 10.0f * u), ImVec2(hx + 24.0f * u, yMid + 15.0f * u),
                          (i < g_sb.home.timeoutsLeft) ? IM_COL32(248, 250, 252, 245) : IM_COL32(255, 255, 255, 44), 1.0f * u);
    }
    char aF[20], hF[20];
    std::snprintf(aF, sizeof(aF), "F:%d", g_sb.away.fouls);
    std::snprintf(hF, sizeof(hF), "F:%d", g_sb.home.fouls);
    dl->AddText(condFont, 18.0f * u, ImVec2(x0 + 24.0f * u, yMid + 4.0f * u), IM_COL32(236, 240, 246, 240), aF);
    const ImVec2 hfsz = condFont->CalcTextSizeA(18.0f * u, FLT_MAX, 0.0f, hF);
    dl->AddText(condFont, 18.0f * u, ImVec2(x0 + sbW - 24.0f * u - hfsz.x, yMid + 4.0f * u), IM_COL32(236, 240, 246, 240), hF);

    // Subtle FanDuel blue micro-border highlight
    dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + sbW, yBot), IM_COL32(255, 255, 255, 85), rad, 0, 1.4f * u);

    Scorebug_DrawCenteredSubDrawer(dl, sw, sh, now, y0, awayLogo, homeLogo, scale, wideFont, condFont);
    Scorebug_DrawToast(dl, sw, sh, now);
}

// Ultra-slim full-width NBA 2K25 Minimal Ribbon matching 1000025642.png
inline void Scorebug_Draw2K25(ImDrawList* dl, float sw, float sh, double now,
                              const CachedTexture& awayLogo, const CachedTexture& homeLogo,
                              ImFont* wideFont, ImFont* condFont) {
    const float scale = std::clamp(sh / 1080.0f, 0.55f, 1.85f);
    const float u = scale * 0.72f;
    const float barH = 44.0f * u;
    const float x0 = 22.0f * scale;
    const float x1 = sw - 22.0f * scale;
    const float y1 = sh - 18.0f * scale;
    const float y0 = y1 - barH;

    // Smoky full-width gradient ribbon fading gently toward right edge
    dl->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x1, y1),
                                IM_COL32(20, 22, 26, 240), IM_COL32(24, 26, 30, 200),
                                IM_COL32(14, 16, 20, 200), IM_COL32(14, 16, 20, 245));
    dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y0), IM_COL32(255, 255, 255, 72), 1.0f);

    const float bTop = y0 + 5.0f * u;
    const float bBot = y1 - 5.0f * u;
    const float scW = 86.0f * u;
    const float logoR = 30.0f * u;
    const float cy = (y0 + y1) * 0.5f;

    char aAb[12], hAb[12], qBuf[12], clkBuf[16], scBuf[12];
    sb_detail::UpperCopy(aAb, sizeof(aAb), g_sb.away.abbrev);
    sb_detail::UpperCopy(hAb, sizeof(hAb), g_sb.home.abbrev);
    sb_detail::FormatQuarter(g_sb.quarter, qBuf, sizeof(qBuf));
    if (g_sb.hasClock) sb_detail::FormatClock(g_sb.clockSec, clkBuf, sizeof(clkBuf));
    else std::snprintf(clkBuf, sizeof(clkBuf), "0:00");
    if (g_sb.hasShotClock) std::snprintf(scBuf, sizeof(scBuf), "%d", std::clamp(g_sb.shotClock, 0, 24));
    else std::snprintf(scBuf, sizeof(scBuf), "24");

    float curX = x0 + 38.0f * u;
    // Away circular logo (overhanging slightly above bar edge)
    dl->AddCircleFilled(ImVec2(curX, cy - 4.0f * u), logoR + 2.0f * u, IM_COL32(18, 22, 28, 240), 28);
    dl->AddCircle(ImVec2(curX, cy - 4.0f * u), logoR + 2.0f * u, IM_COL32(255, 255, 255, 160), 28, 1.3f * u);
    if (awayLogo.id != 0)
        dl->AddImageRounded((ImTextureID)(uintptr_t)awayLogo.id,
                            ImVec2(curX - logoR, cy - 4.0f * u - logoR), ImVec2(curX + logoR, cy - 4.0f * u + logoR),
                            ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 255), logoR);
    curX += logoR + 14.0f * u;

    // Away abbr + white rectangular score box [ 0 ]
    ImFont* abbrFont = g_wipeNameFont ? g_wipeNameFont : wideFont;
    dl->AddText(abbrFont, 26.0f * u, ImVec2(curX, cy - 13.0f * u), IM_COL32(248, 250, 255, 255), aAb);
    curX += 64.0f * u;
    dl->AddRectFilled(ImVec2(curX, bTop), ImVec2(curX + scW, bBot), IM_COL32(248, 250, 252, 255), 2.0f * u);
    dl->AddRect(ImVec2(curX, bTop), ImVec2(curX + scW, bBot), IM_COL32(20, 24, 30, 220), 2.0f * u, 0, 1.2f * u);
    char aSc[12], hSc[12];
    std::snprintf(aSc, sizeof(aSc), "%d", g_sb.away.score);
    std::snprintf(hSc, sizeof(hSc), "%d", g_sb.home.score);
    sb_detail::DrawCenteredText(dl, wideFont, 29.0f * u, ImVec2(curX + scW * 0.5f, cy), IM_COL32(15, 18, 24, 255), aSc);
    curX += scW + 10.0f * u;

    // Home white rectangular score box [ 0 ] + abbr + overhanging logo
    dl->AddRectFilled(ImVec2(curX, bTop), ImVec2(curX + scW, bBot), IM_COL32(248, 250, 252, 255), 2.0f * u);
    dl->AddRect(ImVec2(curX, bTop), ImVec2(curX + scW, bBot), IM_COL32(20, 24, 30, 220), 2.0f * u, 0, 1.2f * u);
    sb_detail::DrawCenteredText(dl, wideFont, 29.0f * u, ImVec2(curX + scW * 0.5f, cy), IM_COL32(15, 18, 24, 255), hSc);
    curX += scW + 14.0f * u;
    dl->AddText(abbrFont, 26.0f * u, ImVec2(curX, cy - 13.0f * u), IM_COL32(248, 250, 255, 255), hAb);
    curX += 64.0f * u + logoR;
    dl->AddCircleFilled(ImVec2(curX, cy - 4.0f * u), logoR + 2.0f * u, IM_COL32(18, 22, 28, 240), 28);
    dl->AddCircle(ImVec2(curX, cy - 4.0f * u), logoR + 2.0f * u, IM_COL32(255, 255, 255, 160), 28, 1.3f * u);
    if (homeLogo.id != 0)
        dl->AddImageRounded((ImTextureID)(uintptr_t)homeLogo.id,
                            ImVec2(curX - logoR, cy - 4.0f * u - logoR), ImVec2(curX + logoR, cy - 4.0f * u + logoR),
                            ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 255), logoR);
    curX += logoR + 26.0f * u;

    // Inline clock cluster: 1ST [8:00] 24
    sb_detail::DrawCenteredText(dl, condFont, 22.0f * u, ImVec2(curX + 20.0f * u, cy), IM_COL32(236, 240, 246, 245), qBuf);
    curX += 46.0f * u;
    dl->AddRectFilled(ImVec2(curX, bTop), ImVec2(curX + 94.0f * u, bBot), IM_COL32(248, 250, 252, 255), 2.0f * u);
    dl->AddRect(ImVec2(curX, bTop), ImVec2(curX + 94.0f * u, bBot), IM_COL32(20, 24, 30, 220), 2.0f * u, 0, 1.2f * u);
    sb_detail::DrawCenteredText(dl, wideFont, 26.0f * u, ImVec2(curX + 47.0f * u, cy), IM_COL32(15, 18, 24, 255), clkBuf);
    curX += 106.0f * u;
    const bool scLow = g_sb.hasShotClock && g_sb.shotClock <= 5;
    if (scLow) {
        dl->AddRectFilled(ImVec2(curX - 4.0f * u, bTop + 1.0f * u), ImVec2(curX + 40.0f * u, bBot - 1.0f * u),
                          IM_COL32(220, 38, 38, 255), 2.0f * u);
    }
    sb_detail::DrawCenteredText(dl, wideFont, 22.0f * u, ImVec2(curX + 18.0f * u, cy), IM_COL32(248, 250, 252, 255), scBuf);

    Scorebug_DrawCenteredSubDrawer(dl, sw, sh, now, y0, awayLogo, homeLogo, scale, wideFont, condFont);
    Scorebug_DrawToast(dl, sw, sh, now);
}

inline void Scorebug_Draw() {
    if (!g_sb.inGame || g_sb.suppressHud) return;

    const ImGuiIO& io = ImGui::GetIO();
    const float sw = io.DisplaySize.x;
    const float sh = io.DisplaySize.y;
    if (sw < 100.0f || sh < 100.0f) return;

    const double now = ImGui::GetTime();
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* wideFont = g_sbWideFont ? g_sbWideFont : ImGui::GetFont();
    ImFont* condFont = g_sbCondFont ? g_sbCondFont : ImGui::GetFont();

    // Scale relative to 1920x1080 reference (exact 1:1 540x78 proportions)
    const float scale = std::clamp(sh / 1080.0f, 0.55f, 1.85f);

    const float logoW   = 112.0f * scale;
    const float scoreW  = 166.0f * scale;
    const float clockW  = 134.0f * scale;
    const float topH    = 74.0f * scale;
    const float subH    = 30.0f * scale;
    const float coreW   = logoW + scoreW + clockW + scoreW + logoW; // 690
    const float coreH   = topH + subH;                              // 104
    const float rad     = 4.5f * scale;
    const float botMarg = 28.0f * scale;

    const float coreX = std::floor((sw - coreW) * 0.5f);
    const float coreY = std::floor(sh - botMarg - coreH);

    // Load team logos (cached once in player_wipe.h)
    const CachedTexture awayLogo = Wipe_LoadTeamLogo(g_sb.away.logoKey, g_sb.away.teamName);
    const CachedTexture homeLogo = Wipe_LoadTeamLogo(g_sb.home.logoKey, g_sb.home.teamName);

    // Dedicated broadcast renderers (2K27 default | NBC Peacock | FanDuel | 2K25 Ribbon)
    if (g_sb.style == SB_STYLE_NBC) {
        Scorebug_DrawNBC(dl, sw, sh, now, awayLogo, homeLogo, wideFont, condFont);
        return;
    }
    if (g_sb.style == SB_STYLE_FANDUEL) {
        Scorebug_DrawFanDuel(dl, sw, sh, now, awayLogo, homeLogo, wideFont, condFont);
        return;
    }
    if (g_sb.style == SB_STYLE_2K25) {
        Scorebug_Draw2K25(dl, sw, sh, now, awayLogo, homeLogo, wideFont, condFont);
        return;
    }

    // =========================================================================
    // 1. LEFT EXPANDABLE DRAWER (332px wide, 24px narrower header, 78px body)
    // =========================================================================
    if (g_sb.drawerMode != SB_DRAWER_NONE) {
        const double dElapsed = now - g_sb.drawerStart;
        if (dElapsed < 0.0 || dElapsed >= g_sb.drawerDur) {
            if (g_sb.drawerMode == SB_DRAWER_SUB && g_sb.subQueueCount > 0) {
                const auto next = g_sb.subQueue[0];
                for (int qi = 1; qi < g_sb.subQueueCount; ++qi) g_sb.subQueue[qi - 1] = g_sb.subQueue[qi];
                g_sb.subQueueCount--;
                g_sb.drawerMode  = SB_DRAWER_SUB;
                g_sb.drawerAway  = next.isAway;
                g_sb.subIn       = next.inP;
                g_sb.subOut      = next.outP;
                g_sb.drawerStart = now;
                g_sb.drawerDur   = next.dur;
            } else {
                g_sb.drawerMode = SB_DRAWER_NONE;
            }
        } else {
            float slide = 1.0f;
            if (dElapsed < 0.32) slide = sb_detail::EaseOutCubic(static_cast<float>(dElapsed / 0.32));
            else if (dElapsed > g_sb.drawerDur - 0.30) slide = 1.0f - sb_detail::EaseInCubic(static_cast<float>((dElapsed - (g_sb.drawerDur - 0.30)) / 0.30));

            const float fullW = std::min(404.0f * scale, std::max(220.0f * scale, coreX - 8.0f * scale));
            const float curW  = fullW * slide;
            const float hdrH  = 30.0f * scale;
            const float dX0   = coreX - curW;
            const float dX1   = coreX;
            const float dY1   = coreY + coreH;
            const float dY0   = dY1 - coreH; // 78px tall matching main bar

            const SbTeamInfo& dt = g_sb.drawerAway ? g_sb.away : g_sb.home;
            const CachedTexture& dLogo = g_sb.drawerAway ? awayLogo : homeLogo;

            // Team-tinted dark primary background + even darker header (exact 1:1 ref)
            const ImU32 teamBase = (sb_detail::Luminance(dt.primary) > 0.04f)
                ? dt.primary
                : IM_COL32(11, 71, 43, 255);
            const ImU32 bodyBgA  = sb_detail::ScaleRgb(teamBase, 0.52f);
            const ImU32 bodyBgB  = sb_detail::ScaleRgb(teamBase, 0.88f);
            const ImU32 hdrBg    = sb_detail::ScaleRgb(teamBase, 0.36f);
            const ImU32 goldCol  = IM_COL32(245, 236, 89, 255);
            const ImU32 lblCol   = IM_COL32(248, 250, 252, 255);

            dl->PushClipRect(ImVec2(std::max(0.0f, coreX - fullW - 2.0f), dY0 - hdrH - 4.0f),
                             ImVec2(coreX, dY1 + 2.0f), true);

            // Narrower floating header strip (96% width)
            const float hdrW = fullW * 0.96f;
            const float hdrX0 = dX0 + (fullW - hdrW) * 0.5f;
            const float hdrX1 = hdrX0 + hdrW;
            dl->AddRectFilled(ImVec2(hdrX0, dY0 - hdrH), ImVec2(hdrX1, dY0),
                              sb_detail::WithAlpha(hdrBg, slide), 5.0f * scale, ImDrawFlags_RoundCornersTop);
            dl->AddRect(ImVec2(hdrX0, dY0 - hdrH), ImVec2(hdrX1, dY0),
                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 42), slide), 5.0f * scale, ImDrawFlags_RoundCornersTop, 1.0f);

            char abbrBuf[12];
            sb_detail::UpperCopy(abbrBuf, sizeof(abbrBuf), dt.abbrev);
            const float aFs = 14.5f * scale;
            const float aW = wideFont->CalcTextSizeA(aFs, FLT_MAX, 0.0f, abbrBuf).x;
            dl->AddText(wideFont, aFs,
                        ImVec2(hdrX1 - 10.0f * scale - aW, dY0 - hdrH + (hdrH - aFs) * 0.5f),
                        sb_detail::WithAlpha(goldCol, slide), abbrBuf);

            char hdrName[64] = "";
            if (g_sb.drawerMode == SB_DRAWER_SUB) {
                std::snprintf(hdrName, sizeof(hdrName), "SUBSTITUTION");
            } else if (g_sb.drawerMode == SB_DRAWER_INSIGHT) {
                sb_detail::UpperCopy(hdrName, sizeof(hdrName), g_sb.insHeader);
            } else {
                const SbPlayerSlot& p = g_sb.bioPlayer;
                char rawName[64] = "";
                if (p.firstName[0] && p.lastName[0]) std::snprintf(rawName, sizeof(rawName), "%s %s", p.firstName, p.lastName);
                else if (p.lastName[0]) std::snprintf(rawName, sizeof(rawName), "%s", p.lastName);
                else std::snprintf(rawName, sizeof(rawName), "PLAYER");
                sb_detail::UpperCopy(hdrName, sizeof(hdrName), rawName);
            }
            const float hMaxW = std::max(40.0f, hdrW - aW - 28.0f * scale);
            const float hFs = sb_detail::FitFontSize(condFont, 22.0f * scale, 14.5f * scale, hdrName, hMaxW);
            char hdrDraw[64];
            sb_detail::TrimTextToWidth(condFont, hFs, hdrName, hMaxW, hdrDraw, sizeof(hdrDraw));
            dl->AddText(condFont, hFs, ImVec2(hdrX0 + 10.0f * scale, dY0 - hdrH + (hdrH - hFs) * 0.5f),
                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), slide), hdrDraw);

            // Team-tinted gradient body
            dl->AddRectFilledMultiColor(
                ImVec2(dX0, dY0), ImVec2(dX1, dY1),
                sb_detail::WithAlpha(bodyBgA, slide),
                sb_detail::WithAlpha(bodyBgB, slide),
                sb_detail::WithAlpha(bodyBgB, slide),
                sb_detail::WithAlpha(bodyBgA, slide));
            dl->AddRect(ImVec2(dX0, dY0), ImVec2(dX1, dY1),
                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 40), slide), rad, ImDrawFlags_RoundCornersLeft, 1.0f);

            // Low-opacity zoomed team logo watermark behind the text
            if (dLogo.id != 0) {
                sb_detail::DrawZoomedLogo(dl, dLogo, ImVec2(dX0, dY0), ImVec2(dX1, dY1),
                                          1.65f, 0.52f, 0.17f * slide);
            }

            if (g_sb.drawerMode == SB_DRAWER_SUB) {
                const float pSz  = 39.0f * scale;
                const float rowG = 3.5f * scale;
                const float rY0  = dY0 + (coreH - (pSz * 2.0f + rowG)) * 0.5f;
                for (int r = 0; r < 2; ++r) {
                    const bool isIn = (r == 0);
                    const SbPlayerSlot& p = isIn ? g_sb.subIn : g_sb.subOut;
                    const float ry = rY0 + r * (pSz + rowG);
                    const ImU32 ring = isIn ? IM_COL32(34, 197, 94, 255) : IM_COL32(239, 68, 68, 255);
                    sb_detail::DrawPortrait(dl, p, ImVec2(dX0 + 5.0f * scale, ry),
                                            ImVec2(dX0 + 5.0f * scale + pSz, ry + pSz),
                                            3.0f * scale, ring, false, slide);
                    const float bx0 = dX0 + 5.0f * scale + pSz + 6.0f * scale;
                    const float bw  = 38.0f * scale;
                    const float bh  = 21.0f * scale;
                    const float by0 = ry + (pSz - bh) * 0.5f;
                    dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + bw, by0 + bh),
                                      sb_detail::WithAlpha(ring, slide), 2.5f * scale);
                    const ImU32 bText = isIn ? IM_COL32(5, 46, 22, 255) : IM_COL32(255, 255, 255, 255);
                    sb_detail::DrawCenteredText(dl, condFont, 15.0f * scale,
                                                ImVec2(bx0 + bw * 0.5f, by0 + bh * 0.5f),
                                                sb_detail::WithAlpha(bText, slide), isIn ? "IN" : "OUT");

                    float tx = bx0 + bw + 6.0f * scale;
                    if (p.jersey >= 0) {
                        char numBuf[12];
                        std::snprintf(numBuf, sizeof(numBuf), "#%d", p.jersey);
                        const float nFs = 20.0f * scale;
                        dl->AddText(condFont, nFs, ImVec2(tx, ry + (pSz - nFs) * 0.5f),
                                    sb_detail::WithAlpha(goldCol, slide), numBuf);
                        tx += 34.0f * scale;
                    }
                    char nmBuf[48] = "";
                    if (p.firstName[0] && p.lastName[0]) std::snprintf(nmBuf, sizeof(nmBuf), "%c. %s", p.firstName[0], p.lastName);
                    else if (p.lastName[0]) std::snprintf(nmBuf, sizeof(nmBuf), "%s", p.lastName);
                    else std::snprintf(nmBuf, sizeof(nmBuf), "PLAYER");
                    char nmUp[48];
                    sb_detail::UpperCopy(nmUp, sizeof(nmUp), nmBuf);
                    const float statsW = 122.0f * scale;
                    const float divX   = dX1 - statsW - 6.0f * scale;
                    const float nameMaxW = std::max(36.0f, divX - 6.0f * scale - tx);
                    const float nmFs = sb_detail::FitFontSize(condFont, 21.5f * scale, 13.5f * scale, nmUp, nameMaxW);
                    char nmDraw[48];
                    sb_detail::TrimTextToWidth(condFont, nmFs, nmUp, nameMaxW, nmDraw, sizeof(nmDraw));
                    dl->AddText(condFont, nmFs, ImVec2(tx, ry + (pSz - nmFs) * 0.5f),
                                sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), slide), nmDraw);

                    // Subtle vertical divider + right-side quick stats (PTS / REB / AST)
                    dl->AddLine(ImVec2(divX, ry + 3.0f * scale), ImVec2(divX, ry + pSz - 3.0f * scale),
                                sb_detail::WithAlpha(IM_COL32(255, 255, 255, 42), slide), 1.0f);
                    const char* sLbl[3] = { "PTS", "REB", "AST" };
                    int sVal[3] = { p.pts, p.reb, p.ast };
                    const float colW = statsW / 3.0f;
                    const float lblFs = 10.0f * scale;
                    const float valFs = 20.0f * scale;
                    for (int c = 0; c < 3; ++c) {
                        const float ccx = divX + 3.0f * scale + colW * (c + 0.5f);
                        char vb[12];
                        std::snprintf(vb, sizeof(vb), "%d", sVal[c]);
                        sb_detail::DrawCenteredText(dl, condFont, lblFs,
                                                    ImVec2(ccx, ry + 9.0f * scale),
                                                    sb_detail::WithAlpha(lblCol, 0.88f * slide), sLbl[c]);
                        sb_detail::DrawCenteredText(dl, condFont, valFs,
                                                    ImVec2(ccx, ry + pSz - 12.0f * scale),
                                                    sb_detail::WithAlpha(goldCol, slide), vb);
                    }
                }
            } else if (g_sb.drawerMode == SB_DRAWER_INSIGHT) {
                // Broadcast Insight card (bigger phone-readable headline + supporting line)
                float tx0 = dX0 + 12.0f * scale;
                if (g_sb.insHasPort) {
                    const float pW = 78.0f * scale;
                    const float pH = 80.0f * scale;
                    const float px = dX0 + 6.0f * scale;
                    const float py = dY0 + (coreH - pH) * 0.5f;
                    sb_detail::DrawPortrait(dl, g_sb.insPlayer, ImVec2(px, py), ImVec2(px + pW, py + pH),
                                            3.0f * scale, IM_COL32(255, 255, 255, 80), true, slide);
                    tx0 = px + pW + 12.0f * scale;
                } else {
                    // Thin team-accent vertical bar when no portrait
                    dl->AddRectFilled(ImVec2(dX0 + 4.0f * scale, dY0 + 10.0f * scale),
                                      ImVec2(dX0 + 8.5f * scale, dY1 - 10.0f * scale),
                                      sb_detail::WithAlpha(g_sb.insAccent, slide), 2.0f * scale);
                    tx0 = dX0 + 16.0f * scale;
                }
                const float maxW = std::max(60.0f, dX1 - 10.0f * scale - tx0);
                ImFont* headFont = g_wipeNameFont ? g_wipeNameFont : condFont;
                const float l1Fs = sb_detail::FitFontSize(headFont, 34.0f * scale, 18.0f * scale, g_sb.insLine1, maxW);
                const float l2Fs = sb_detail::FitFontSize(condFont, 21.5f * scale, 13.5f * scale, g_sb.insLine2, maxW);
                char l1Draw[64], l2Draw[64];
                sb_detail::TrimTextToWidth(headFont, l1Fs, g_sb.insLine1, maxW, l1Draw, sizeof(l1Draw));
                sb_detail::TrimTextToWidth(condFont, l2Fs, g_sb.insLine2, maxW, l2Draw, sizeof(l2Draw));
                const float hasL2 = (l2Draw[0] != '\0') ? 1.0f : 0.0f;
                const float y1 = hasL2 ? (dY0 + coreH * 0.34f - l1Fs * 0.50f) : (dY0 + (coreH - l1Fs) * 0.50f);
                const float y2 = dY0 + coreH * 0.72f - l2Fs * 0.50f;
                dl->AddText(headFont, l1Fs, ImVec2(tx0 + 1.0f * scale, y1 + 1.2f * scale),
                            sb_detail::WithAlpha(IM_COL32(0, 0, 0, 195), slide), l1Draw);
                dl->AddText(headFont, l1Fs, ImVec2(tx0, y1),
                            sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), slide), l1Draw);
                if (l2Draw[0]) {
                    dl->AddText(condFont, l2Fs, ImVec2(tx0 + 0.8f * scale, y2 + 1.0f * scale),
                                sb_detail::WithAlpha(IM_COL32(0, 0, 0, 180), slide), l2Draw);
                    dl->AddText(condFont, l2Fs, ImVec2(tx0, y2),
                                sb_detail::WithAlpha(g_sb.insAccent, slide), l2Draw);
                }
            } else {
                // Player Stats / Bio card (60x64 portrait + white labels / yellow values)
                const SbPlayerSlot& p = g_sb.bioPlayer;
                const float pW = 78.0f * scale;
                const float pH = 80.0f * scale;
                const float px = dX0 + 5.0f * scale;
                const float py = dY0 + (coreH - pH) * 0.5f;
                sb_detail::DrawPortrait(dl, p, ImVec2(px, py), ImVec2(px + pW, py + pH),
                                        3.0f * scale, IM_COL32(255, 255, 255, 70), true, slide);

                const float tx0  = px + pW + 8.0f * scale;
                const float maxW = std::max(40.0f, dX1 - 6.0f * scale - tx0);
                char ptsStr[12], rebStr[12], astStr[12], fgStr[12], tpStr[12], ftStr[12], pmStr[12];
                std::snprintf(ptsStr, sizeof(ptsStr), "%d", p.pts);
                std::snprintf(rebStr, sizeof(rebStr), "%d", p.reb);
                std::snprintf(astStr, sizeof(astStr), "%d", p.ast);
                std::snprintf(fgStr,  sizeof(fgStr),  "%d", p.fgm);
                std::snprintf(tpStr,  sizeof(tpStr),  "%d", p.tpm);
                std::snprintf(ftStr,  sizeof(ftStr),  "%d", p.ftm);
                std::snprintf(pmStr,  sizeof(pmStr),  "%+d", p.plusMinus);
                const char* posStr = p.pos[0] ? p.pos : "--";

                const char* l1k[] = { "POS", "PTS", "REB", "AST" };
                const char* l1v[] = { posStr, ptsStr, rebStr, astStr };
                const char* l2k[] = { "FG", "3PT", "FT", "+/-" };
                const char* l2v[] = { fgStr, tpStr, ftStr, pmStr };

                const ImU32 lCol = sb_detail::WithAlpha(lblCol, 0.88f * slide);
                const ImU32 vCol = sb_detail::WithAlpha(goldCol, slide);
                const ImU32 pmCol = (p.plusMinus > 0)
                    ? sb_detail::WithAlpha(IM_COL32(74, 222, 128, 255), slide)
                    : (p.plusMinus < 0)
                        ? sb_detail::WithAlpha(IM_COL32(248, 113, 113, 255), slide)
                        : vCol;

                const float colW  = maxW / 4.0f;
                const float lblFs = 10.5f * scale;
                const float valFs = 23.5f * scale;
                const float row1Y = dY0 + coreH * 0.25f;
                const float row2Y = dY0 + coreH * 0.74f;
                dl->AddLine(ImVec2(tx0, dY0 + coreH * 0.50f), ImVec2(dX1 - 8.0f * scale, dY0 + coreH * 0.50f),
                            sb_detail::WithAlpha(IM_COL32(255, 255, 255, 26), slide), 1.0f);
                for (int i = 0; i < 4; ++i) {
                    const float ccx = tx0 + colW * (i + 0.5f);
                    sb_detail::DrawCenteredText(dl, condFont, lblFs, ImVec2(ccx, row1Y - 9.0f * scale), lCol, l1k[i]);
                    const float v1Fs = sb_detail::FitFontSize(condFont, valFs, 15.0f * scale, l1v[i], colW - 6.0f * scale);
                    sb_detail::DrawCenteredText(dl, condFont, v1Fs, ImVec2(ccx, row1Y + 7.5f * scale), vCol, l1v[i]);

                    sb_detail::DrawCenteredText(dl, condFont, lblFs, ImVec2(ccx, row2Y - 9.0f * scale), lCol, l2k[i]);
                    const float v2Fs = sb_detail::FitFontSize(condFont, valFs, 15.0f * scale, l2v[i], colW - 6.0f * scale);
                    sb_detail::DrawCenteredText(dl, condFont, v2Fs, ImVec2(ccx, row2Y + 7.5f * scale), (i == 3) ? pmCol : vCol, l2v[i]);
                }
            }

            dl->PopClipRect();
        }
    }

    // =========================================================================
    // 2. TOP PILL (height 30, text 17, min-width 180, color-coded accent bar)
    // =========================================================================
    if (g_sb.pillMode != SB_PILL_NONE && g_sb.pillText[0]) {
        const double pElapsed = now - g_sb.pillStart;
        if (pElapsed < 0.0 || pElapsed >= g_sb.pillDur) {
            g_sb.pillMode = SB_PILL_NONE;
        } else {
            float pSlide = 1.0f;
            if (pElapsed < 0.22) pSlide = sb_detail::EaseOutCubic(static_cast<float>(pElapsed / 0.22));
            else if (pElapsed > g_sb.pillDur - 0.22) pSlide = 1.0f - sb_detail::EaseInCubic(static_cast<float>((pElapsed - (g_sb.pillDur - 0.22)) / 0.22));

            ImU32 bgCol  = IM_COL32(127, 29, 29, 255);  // Violation (crimson)
            ImU32 barCol = IM_COL32(239, 68, 68, 255);
            if (g_sb.pillMode == SB_PILL_TIMEOUT) {
                bgCol  = IM_COL32(19, 24, 34, 255);
                barCol = IM_COL32(245, 158, 11, 255);
            } else if (g_sb.pillMode == SB_PILL_BONUS) {
                bgCol  = IM_COL32(120, 53, 15, 255);
                barCol = IM_COL32(250, 204, 21, 255);
            } else if (g_sb.pillMode == SB_PILL_FOUL) {
                bgCol  = IM_COL32(59, 34, 12, 255);
                barCol = IM_COL32(249, 115, 22, 255);
            } else if (g_sb.pillMode == SB_PILL_TECH) {
                bgCol  = IM_COL32(136, 19, 55, 255);
                barCol = IM_COL32(251, 113, 133, 255);
            }

            ImFont* pillFont = g_wipeNameFont ? g_wipeNameFont : condFont;
            const float pFs = 18.5f * scale;
            const ImVec2 tsz = pillFont->CalcTextSizeA(pFs, FLT_MAX, 0.0f, g_sb.pillText);
            const float pW = std::min(coreW - 8.0f * scale, std::max(200.0f * scale, tsz.x + 32.0f * scale));
            const float pH = 32.0f * scale;
            const float pX0 = coreX + (coreW - pW) * 0.5f;
            const float pY1 = coreY;
            const float pY0 = pY1 - pH * pSlide;

            dl->PushClipRect(ImVec2(pX0, pY1 - pH - 2.0f), ImVec2(pX0 + pW, pY1), true);
            dl->AddRectFilled(ImVec2(pX0, pY0), ImVec2(pX0 + pW, pY1),
                              sb_detail::WithAlpha(bgCol, 0.96f * pSlide), 4.0f * scale, ImDrawFlags_RoundCornersTop);
            dl->AddRectFilled(ImVec2(pX0, pY0), ImVec2(pX0 + 4.0f * scale, pY1),
                              sb_detail::WithAlpha(barCol, pSlide), 4.0f * scale, ImDrawFlags_RoundCornersTopLeft);
            dl->AddRect(ImVec2(pX0, pY0), ImVec2(pX0 + pW, pY1),
                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 40), pSlide), 4.0f * scale, ImDrawFlags_RoundCornersTop, 1.0f);
            const float drawFs = sb_detail::FitFontSize(pillFont, pFs, 12.5f * scale, g_sb.pillText, pW - 24.0f * scale);
            sb_detail::DrawCenteredText(dl, pillFont, drawFs,
                                        ImVec2(pX0 + pW * 0.5f + 2.0f * scale, pY0 + pH * 0.5f),
                                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), pSlide), g_sb.pillText);
            dl->PopClipRect();
        }
    }

    // =========================================================================
    // 3. MAIN SCOREBUG BAR (540 x 78: top 55 + bottom 23)
    // =========================================================================
    dl->AddRectFilled(ImVec2(coreX, coreY + 4.0f * scale), ImVec2(coreX + coreW, coreY + coreH + 5.0f * scale),
                      IM_COL32(0, 0, 0, 108), rad);

    const float xALogo  = coreX;
    const float xAScore = xALogo + logoW;
    const float xClock  = xAScore + scoreW;
    const float xHScore = xClock + clockW;
    const float xHLogo  = xHScore + scoreW;

    // Apply broadcast-specific 30-team palette when NBC Peacock or Prime Video V2 style is active
    ImU32 awayPri = g_sb.away.primary, awaySec = g_sb.away.secondary;
    ImU32 homePri = g_sb.home.primary, homeSec = g_sb.home.secondary;
    if (false) {
        sb_detail::LookupBroadcastPalette(g_sb.away.abbrev, g_sb.style, awayPri, awaySec);
        sb_detail::LookupBroadcastPalette(g_sb.home.abbrev, g_sb.style, homePri, homeSec);
    }
    const bool isNbc   = (g_sb.style == SB_STYLE_NBC);
    const bool isPrime = false;

    // -- Away Logo + Score Panel --
    const ImU32 awayDark = sb_detail::ScaleRgb(awayPri, isPrime ? 0.76f : 0.62f);
    dl->AddRectFilledMultiColor(ImVec2(xALogo, coreY), ImVec2(xAScore + scoreW, coreY + topH),
                                awayPri, awayPri, awayDark, awayDark);
    const ImU32 aNumCol = (sb_detail::Luminance(awayPri) > 0.62f)
        ? IM_COL32(12, 24, 42, 255) : IM_COL32(255, 255, 255, 255);
    const double bElapsed = now - g_sb.burstStart;
    const bool  bLive  = bElapsed >= 0.0 && bElapsed < g_sb.burstDur;
    const float bEnd   = static_cast<float>(g_sb.burstDur * 30.0);
    const float aFrame = (bLive && g_sb.burstSide == 1) ? static_cast<float>(bElapsed * 30.0) : -1.0f;
    const float hFrame = (bLive && g_sb.burstSide == 2) ? static_cast<float>(bElapsed * 30.0) : -1.0f;
    const float halfW  = logoW + scoreW;
    if (aFrame >= 0.0f)
        sb_detail::DrawScoreSweep(dl, xALogo, xClock, coreY, coreY + topH, xALogo, halfW,
                                  g_sb.away.primary, aFrame, bEnd);
    if (awayLogo.id != 0) {
        sb_detail::DrawTeamLogo(dl, awayLogo, ImVec2(xALogo, coreY), ImVec2(xAScore, coreY + topH),
                                xALogo, halfW, false, g_sb.away.primary, aFrame, bEnd, g_sb.away.logoKey);
    } else {
        sb_detail::DrawFallbackCrest(dl, ImVec2(xALogo + logoW * 0.5f, coreY + topH * 0.5f),
                                     48.0f * scale, g_sb.away.abbrev);
    }
    sb_detail::DrawScoreTransition(dl, wideFont, xAScore, coreY, scoreW, topH,
                                   g_sb.away.score, aNumCol,
                                   g_sb.burstPts, g_sb.burstOldScore, aFrame, scale);
    if (g_sb.burstPts == 3)
        sb_detail::DrawThreeHand(dl, wideFont, xAScore + scoreW * 0.5f, coreY + topH, topH,
                                 g_sb.away.primary, g_sb.away.secondary, false, aFrame);

    // NBC circular logo medallion rims (matches Messi2K NBC design)
    if (isNbc) {
        const float mRad = std::min(logoW, topH) * 0.45f;
        const ImVec2 aC(xALogo + logoW * 0.5f, coreY + topH * 0.5f);
        const ImVec2 hC(xHLogo + logoW * 0.5f, coreY + topH * 0.5f);
        dl->AddCircleFilled(aC, mRad, sb_detail::ScaleRgb(awayPri, 0.55f), 28);
        dl->AddCircle(aC, mRad, IM_COL32(224, 230, 235, 160), 28, 1.8f * scale);
        dl->AddCircleFilled(hC, mRad, sb_detail::ScaleRgb(homePri, 0.55f), 28);
        dl->AddCircle(hC, mRad, IM_COL32(224, 230, 235, 160), 28, 1.8f * scale);
    }

    // -- Center Clock Panel (style-aware: 2K27 off-white | NBC dark charcoal + Peacock | Prime floating pill) --
    if (isNbc) {
        dl->AddRectFilledMultiColor(ImVec2(xClock, coreY), ImVec2(xClock + clockW, coreY + topH),
                                    IM_COL32(41, 44, 51, 255), IM_COL32(41, 44, 51, 255),
                                    IM_COL32(20, 22, 28, 255), IM_COL32(20, 22, 28, 255));
        sb_detail::DrawPeacockFeathers(dl, ImVec2(xClock + clockW * 0.5f, coreY - 2.0f * scale), scale);
    } else if (isPrime) {
        const float py0 = coreY - 8.0f * scale;
        dl->AddRectFilled(ImVec2(xClock - 6.0f * scale, py0), ImVec2(xClock + clockW + 6.0f * scale, coreY + topH),
                          IM_COL32(18, 20, 25, 255), 6.0f * scale, ImDrawFlags_RoundCornersTop);
        dl->AddRectFilledMultiColor(ImVec2(xClock + 10.0f * scale, py0 + 2.0f * scale), ImVec2(xClock + clockW - 10.0f * scale, coreY + topH * 0.56f),
                                    IM_COL32(248, 250, 252, 255), IM_COL32(248, 250, 252, 255),
                                    IM_COL32(220, 224, 232, 255), IM_COL32(220, 224, 232, 255));
    } else {
        dl->AddRectFilledMultiColor(ImVec2(xClock, coreY), ImVec2(xClock + clockW, coreY + topH),
                                    IM_COL32(239, 242, 246, 255), IM_COL32(239, 242, 246, 255),
                                    IM_COL32(216, 221, 228, 255), IM_COL32(216, 221, 228, 255));
    }
    dl->AddLine(ImVec2(xClock, coreY), ImVec2(xClock, coreY + topH), IM_COL32(0, 0, 0, 42), 1.0f);
    dl->AddLine(ImVec2(xHScore, coreY), ImVec2(xHScore, coreY + topH), IM_COL32(0, 0, 0, 42), 1.0f);

    char clkBuf[16];
    if (g_sb.hasClock) sb_detail::FormatClock(g_sb.clockSec, clkBuf, sizeof(clkBuf));
    else std::snprintf(clkBuf, sizeof(clkBuf), "0:00");
    const float clkFs = sb_detail::FitFontSize(wideFont, 34.0f * scale, 22.0f * scale, clkBuf, clockW - 12.0f * scale);
    sb_detail::DrawCenteredText(dl, wideFont, clkFs,
                                ImVec2(xClock + clockW * 0.5f, coreY + topH * 0.34f),
                                isNbc ? IM_COL32(248, 250, 252, 255) : IM_COL32(13, 17, 23, 255), clkBuf);

    char qBuf[12];
    sb_detail::FormatQuarter(g_sb.quarter, qBuf, sizeof(qBuf));
    char scBuf[12];
    if (g_sb.hasShotClock) std::snprintf(scBuf, sizeof(scBuf), "%d", std::clamp(g_sb.shotClock, 0, 24));
    else std::snprintf(scBuf, sizeof(scBuf), "24");

    const float qFs    = 24.0f * scale;
    const float qTextW = condFont->CalcTextSizeA(qFs, FLT_MAX, 0.0f, qBuf).x;
    const float scBoxW = 42.0f * scale;
    const float scBoxH = 24.0f * scale;
    const float qGap   = 6.0f * scale;
    const float qRowW  = qTextW + qGap + scBoxW;
    const float qStart = xClock + (clockW - qRowW) * 0.5f;
    const float qRowY  = coreY + topH * 0.74f;
    sb_detail::DrawCenteredText(dl, condFont, qFs, ImVec2(qStart + qTextW * 0.5f, qRowY),
                                (isNbc || isPrime) ? IM_COL32(232, 238, 246, 255) : IM_COL32(17, 24, 39, 255), qBuf);

    const bool scLow = g_sb.hasShotClock && g_sb.shotClock <= 5;
    const float scX0 = qStart + qTextW + qGap;
    const float scY0 = qRowY - scBoxH * 0.5f;
    dl->AddRectFilled(ImVec2(scX0, scY0), ImVec2(scX0 + scBoxW, scY0 + scBoxH),
                      scLow ? IM_COL32(220, 38, 38, 255) : (isNbc ? IM_COL32(246, 248, 252, 255) : IM_COL32(28, 34, 43, 255)), isNbc ? 4.0f * scale : 2.0f * scale);
    dl->AddRect(ImVec2(scX0, scY0), ImVec2(scX0 + scBoxW, scY0 + scBoxH),
                scLow ? IM_COL32(252, 165, 165, 255) : IM_COL32(13, 17, 23, 255), 2.0f * scale, 0, 1.2f);
    const float scFs = sb_detail::FitFontSize(wideFont, 16.0f * scale, 11.0f * scale, scBuf, scBoxW - 6.0f * scale);
    sb_detail::DrawCenteredText(dl, wideFont, scFs, ImVec2(scX0 + scBoxW * 0.5f, qRowY),
                                (isNbc && !scLow) ? IM_COL32(20, 24, 32, 255) : IM_COL32(255, 255, 255, 255), scBuf);

    // -- Home Score Panel (134x55, team primary gradient + cream/white score) --
    const ImU32 homeDark = sb_detail::ScaleRgb(homePri, isPrime ? 0.76f : 0.62f);
    dl->AddRectFilledMultiColor(ImVec2(xHScore, coreY), ImVec2(xHScore + scoreW, coreY + topH),
                                homePri, homePri, homeDark, homeDark);
    const ImU32 hNumCol = (sb_detail::Luminance(homePri) > 0.62f)
        ? IM_COL32(18, 22, 30, 255)
        : ((isNbc && sb_detail::Luminance(homeSec) > 0.55f) ? homeSec : IM_COL32(255, 255, 255, 255));
    // -- Home Logo Panel (darker primary feathered smoothly from score panel + glass sheen) --
    const ImU32 homeLogoEdge = sb_detail::MixRgb(homePri, homeDark, 0.55f);
    const ImU32 homeLogoDeep = sb_detail::ScaleRgb(homePri, 0.42f);
    dl->AddRectFilledMultiColor(ImVec2(xHLogo, coreY), ImVec2(xHLogo + logoW, coreY + topH),
                                homeLogoEdge, homeLogoDeep, homeLogoDeep, homeLogoEdge);
    dl->AddRectFilledMultiColor(ImVec2(xHLogo, coreY), ImVec2(xHLogo + logoW, coreY + topH * 0.45f),
                                IM_COL32(255, 255, 255, 22), IM_COL32(255, 255, 255, 10),
                                IM_COL32(255, 255, 255, 0), IM_COL32(255, 255, 255, 0));
    dl->AddRectFilledMultiColor(ImVec2(xHLogo - 12.0f * scale, coreY), ImVec2(xHLogo + 1.0f, coreY + topH),
                                sb_detail::WithAlpha(homeLogoEdge, 0.0f), sb_detail::WithAlpha(homeLogoEdge, 0.32f),
                                sb_detail::WithAlpha(homeLogoEdge, 0.32f), sb_detail::WithAlpha(homeLogoEdge, 0.0f));
    if (hFrame >= 0.0f)
        sb_detail::DrawScoreSweep(dl, xHScore, xHLogo + logoW, coreY, coreY + topH, xHLogo + logoW, halfW,
                                  g_sb.home.primary, hFrame, bEnd);
    if (homeLogo.id != 0) {
        sb_detail::DrawTeamLogo(dl, homeLogo, ImVec2(xHLogo, coreY), ImVec2(xHLogo + logoW, coreY + topH),
                                xHLogo + logoW, halfW, true, g_sb.home.primary, hFrame, bEnd, g_sb.home.logoKey);
    } else {
        sb_detail::DrawFallbackCrest(dl, ImVec2(xHLogo + logoW * 0.5f, coreY + topH * 0.5f),
                                     48.0f * scale, g_sb.home.abbrev);
    }
    sb_detail::DrawScoreTransition(dl, wideFont, xHScore, coreY, scoreW, topH,
                                   g_sb.home.score, hNumCol,
                                   g_sb.burstPts, g_sb.burstOldScore, hFrame, scale);
    if (g_sb.burstPts == 3)
        sb_detail::DrawThreeHand(dl, wideFont, xHScore + scoreW * 0.5f, coreY + topH, topH,
                                 g_sb.home.primary, g_sb.home.secondary, true, hFrame);

    // -- Bottom Sub-Strip (540x23, unified dark charcoal-navy) --
    const float subY = coreY + topH;
    dl->AddRectFilled(ImVec2(coreX, subY), ImVec2(coreX + coreW, subY + subH),
                      IM_COL32(13, 17, 23, 255), rad, ImDrawFlags_RoundCornersBottom);
    dl->AddLine(ImVec2(coreX, subY), ImVec2(coreX + coreW, subY), IM_COL32(255, 255, 255, 30), 1.0f);
    dl->AddLine(ImVec2(xClock, subY), ImVec2(xClock, subY + subH), IM_COL32(255, 255, 255, 26), 1.0f);
    dl->AddLine(ImVec2(xHScore, subY), ImVec2(xHScore, subY + subH), IM_COL32(255, 255, 255, 26), 1.0f);

    char aAb[12], hAb[12];
    sb_detail::UpperCopy(aAb, sizeof(aAb), g_sb.away.abbrev);
    sb_detail::UpperCopy(hAb, sizeof(hAb), g_sb.home.abbrev);
    ImFont* abbrFont = g_wipeNameFont ? g_wipeNameFont : condFont;
    auto drawThickAbbrev = [&](float cx, float cy, const char* txt) {
        const float maxW = logoW - 4.0f * scale;
        const float fs = sb_detail::FitFontSize(abbrFont, 34.0f * scale, 24.0f * scale, txt, maxW);
        const ImVec2 sz = abbrFont->CalcTextSizeA(fs, FLT_MAX, 0.0f, txt);
        const float tx = std::floor(cx - sz.x * 0.5f + 0.5f);
        const float ty = std::floor(cy - sz.y * 0.52f + 0.5f);
        // Clean crisp outline shadow + single sharp white pass (same font & size, zero smeared counters)
        dl->AddText(abbrFont, fs, ImVec2(tx + 1.2f * scale, ty + 1.4f * scale), IM_COL32(0, 0, 0, 225), txt);
        dl->AddText(abbrFont, fs, ImVec2(tx - 0.6f * scale, ty),                IM_COL32(0, 0, 0, 145), txt);
        dl->AddText(abbrFont, fs, ImVec2(tx + 0.6f * scale, ty),                IM_COL32(0, 0, 0, 145), txt);
        dl->AddText(abbrFont, fs, ImVec2(tx, ty),                               IM_COL32(255, 255, 255, 255), txt);
    };
    drawThickAbbrev(xALogo + logoW * 0.5f, subY + subH * 0.50f, aAb);
    sb_detail::DrawTimeoutAndFouls(dl, xAScore, subY, scoreW, subH,
                                   g_sb.away.timeoutsLeft, g_sb.away.fouls, g_sb.away.inBonus, scale);
    if (isNbc) {
        const float nFs = sb_detail::FitFontSize(condFont, 14.5f * scale, 9.5f * scale, "TIP-OFF", clockW - 10.0f * scale);
        sb_detail::DrawCenteredText(dl, condFont, nFs, ImVec2(xClock + clockW * 0.5f, subY + subH * 0.50f),
                                    IM_COL32(236, 240, 246, 235), "TIP-OFF");
    } else {
        sb_detail::DrawPrimeSmile(dl, ImVec2(xClock + clockW * 0.5f, subY + subH * 0.50f),
                                  62.0f * scale, 16.0f * scale, IM_COL32(255, 255, 255, 255));
    }
    sb_detail::DrawTimeoutAndFouls(dl, xHScore, subY, scoreW, subH,
                                   g_sb.home.timeoutsLeft, g_sb.home.fouls, g_sb.home.inBonus, scale);
    drawThickAbbrev(xHLogo + logoW * 0.5f, subY + subH * 0.50f, hAb);

    // Subtle outer hairline border
    dl->AddRect(ImVec2(coreX, coreY), ImVec2(coreX + coreW, coreY + coreH),
                IM_COL32(255, 255, 255, 36), rad, 0, 1.0f);

    // Phase 3: Top-right Foul / Violation toast
    Scorebug_DrawToast(dl, sw, sh, now);
}
