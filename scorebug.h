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
inline ImFont* g_sbMontFont = nullptr;       // Montserrat ExtraBold (static wght=800) for NBC V2
inline ImFont* g_hudSmallFont    = nullptr;  // 26px crisp UI bake (mod_menu, sub_menu, small HUD)
inline ImFont* g_sbWideSmallFont = nullptr;  // 26px EurostileExtendedBlack UI bake (pause_menu)
inline ImFont* g_sbCondSmallFont = nullptr;  // 26px BarlowCondensed-Bold UI bake (NBC footer/clock)
inline ImFont* g_sbMontSmallFont = nullptr;  // 26px Montserrat ExtraBold UI bake (peacock/small tags)
inline ImFont* g_sbMontItalicFont = nullptr; // Montserrat BoldItalic (static wght=700) for NBC V2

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
    SB_STYLE_2K25    = 3,
    SB_STYLE_NBC_V2  = 4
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
    int      fga;
    int      tpm;
    int      tpa;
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

struct SbAssocTeam {
    bool  valid       = false;
    int   conf        = -1;     // 0=East, 1=West (best effort from engine)
    int   confRank    = 0;
    int   seed        = 0;
    float winPct      = -1.0f;
    float gamesBack   = 0.0f;
    int   winStreak   = 0;
    int   loseStreak  = 0;
    int   l10W        = -1;
    int   l10L        = -1;
    int   l5W         = 0;
    int   l5L         = 0;
    float l5Ppg       = 0.0f;
    float l5OppPpg    = 0.0f;
    int   h2hWins     = 0;
    int   h2hLosses   = 0;
    char  summaryLine[64] = {}; // e.g. "#3 WEST · .585 · W4"
    char  compactTag[24]  = {}; // e.g. "#3 · W4"
    char  lastGame[64]    = {}; // e.g. "W 112-104 vs GSW"
    char  watchName[48]   = {}; // e.g. "S. BARNES"
    char  watchStats[48]  = {}; // e.g. "28 PTS · 7 REB · 6 AST"
};

struct SbAssocState {
    bool        valid          = false;
    bool        isPlayoff      = false;
    int         playoffRound   = 0;
    int         seriesGameNum  = 0;
    int         seriesLength   = 0;
    uint32_t    currentDate    = 0;
    char        footerBanner[96] = {}; // e.g. "EAST R1 · GM 4 · TOR LEADS 2-1"
    SbAssocTeam away           = {};
    SbAssocTeam home           = {};
};

inline SbAssocState g_assoc = {};

struct ScorebugState {
    bool       inGame         = false;
    bool       isPaused       = false;
    bool       inQuarterBreak = false;
    bool       suppressHud    = false;
    int        quarter        = 1;
    int        clockSec       = 0;
    int        shotClock      = 24;
    float      shotClockF     = 24.0f;
    int        pos            = 0;   // 0=BotC, 1=TopC, 2=TopL, 3=TopR, 4=BotL, 5=BotR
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
    bool         insIsGrid      = false;
    char         insGridVal[3][20]{};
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
    int          toastSide       = 0; // 0=infer from color, 1=away(left), 2=home(right)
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
// Zoomed logo: visible art fills the panel height; texture padding is ignored, edges clip to the box
inline void DrawContainLogo(ImDrawList* dl, const CachedTexture& tex,
                            ImVec2 p0, ImVec2 p1, float zoom, float alpha) {
    if (tex.id == 0 || tex.w <= 0 || tex.h <= 0 || alpha <= 0.004f) return;
    const float bw = p1.x - p0.x;
    const float bh = p1.y - p0.y;
    if (bw <= 1.0f || bh <= 1.0f) return;
    const float vs = (tex.visScale > 0.25f) ? tex.visScale : 1.0f;
    float dh = bh * 1.10f / vs;
    float dw = dh * static_cast<float>(tex.w) / static_cast<float>(tex.h);
    const float k = std::min(1.0f, bw * 0.96f / (dw * vs)) * zoom; // keep wide art off the score
    dw *= k;
    dh *= k;
    const float cx = (p0.x + p1.x) * 0.5f - tex.visOx * dw;
    const float cy = (p0.y + p1.y) * 0.5f - tex.visOy * dh;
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
                         float outerX, float halfW, bool mirror, ImU32 top, float frame, float end) {
    if (frame < 0.0f) {
        DrawContainLogo(dl, tex, p0, p1, 1.0f, 1.0f);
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
        DrawContainLogo(dl, tex, p0, p1, 1.0f, 1.0f);
    } else {
        DrawContainLogo(dl, tex, q0, q1, 1.0f, mix(big, 1.0f));
    }
    dl->PopClipRect();
}

inline void DrawScoreTransition(ImDrawList* dl, ImFont* wideFont,
                                float x0, float y0, float w, float h,
                                int score, ImU32 numCol,
                                int burstPts, int oldScore, float frame,
                                float scale, bool tallBoost = false, float yFrac = 0.485f) {
    char sBuf[16];
    std::snprintf(sBuf, sizeof(sBuf), "%d", std::max(0, score));
    const float maxScoreFs = tallBoost ? std::min(96.0f * scale, h * 0.96f)
                                       : std::min(62.0f * scale, h * 0.80f);
    const float fs = FitFontSize(wideFont, maxScoreFs, 30.0f * scale, sBuf, w - 12.0f * scale);
    const ImVec2 center(x0 + w * 0.5f, y0 + h * yFrac);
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

// --- NBC-ONLY 1:1 +3 "OK" Sticker Hand (1000030327.mp4) ---
// layer 0 = white outer die-cut sticker halo, 1 = solid rounded palm fill, 2 = white inner contour & creases.
inline GLuint HandTextureNBC(int layer) {
    static GLuint ids[3] = {0, 0, 0};
    if (ids[layer]) return ids[layer];
    constexpr int W = 160, H = 160;
    auto seg = [](float x, float y, float ax, float ay, float bx, float by, float r) {
        const float dx = bx - ax, dy = by - ay;
        const float t = Clamp01(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy));
        return std::hypot(x - ax - t * dx, y - ay - t * dy) - r;
    };
    auto cov = [](float d) { return Clamp01(0.5f - d * 1.4f); };
    // Smooth-min for organic palm/finger blending
    auto smin = [](float a, float b, float k) {
        const float h = Clamp01(0.5f + 0.5f * (b - a) / k);
        return a * h + b * (1.0f - h) - k * h * (1.0f - h);
    };
    std::vector<uint8_t> px(W * H * 4, 255);
    for (int j = 0; j < H; ++j) {
        for (int i = 0; i < W; ++i) {
            // Virtual canvas 128x128 centered nicely with headroom for white sticker halo
            const float x = (i + 0.5f) * (128.0f / static_cast<float>(W));
            const float y = (j + 0.5f) * (128.0f / static_cast<float>(H));
            // Splayed 3 raised fingers (middle, ring, pinky)
            const float fMid   = seg(x, y, 56.0f, 66.0f, 47.0f, 16.0f, 7.6f);
            const float fRing  = seg(x, y, 71.0f, 64.0f, 73.0f, 13.0f, 7.4f);
            const float fPinky = seg(x, y, 83.0f, 70.0f, 97.0f, 25.0f, 6.6f);
            // Rounded U-shaped palm base (no chunky vertical wrist column)
            const float palmCore = seg(x, y, 60.0f, 79.0f, 74.0f, 79.0f, 23.0f);
            const float palmBot  = seg(x, y, 63.0f, 90.0f, 72.0f, 92.0f, 19.0f);
            // Thumb + index curving into crisp OK circle on left side
            const float okCenterX = 39.0f, okCenterY = 67.0f;
            const float okRing   = std::fabs(std::hypot(x - okCenterX, y - okCenterY) - 11.2f) - 5.2f;
            const float bridge   = seg(x, y, 47.0f, 76.0f, 60.0f, 82.0f, 11.0f);
            const float indexTop = seg(x, y, 45.0f, 56.0f, 56.0f, 67.0f, 7.2f);
            // Exact circular OK hole punched cleanly through fill & inner line
            const float okHole   = std::hypot(x - okCenterX, y - okCenterY) - 6.8f;

            float dBody = smin(smin(fMid, fRing, 2.2f), fPinky, 2.2f);
            dBody = smin(dBody, smin(palmCore, palmBot, 5.5f), 4.0f);
            dBody = smin(dBody, smin(smin(okRing, bridge, 3.0f), indexTop, 3.0f), 2.5f);
            const float dFill = std::max(dBody, -okHole);

            float a = 0.0f;
            if (layer == 0) {
                // Bold bright-white outer die-cut sticker halo (leaves crisp white hole rim too)
                const float dHalo = dBody - 3.0f;
                const float dHoleInner = std::hypot(x - okCenterX, y - okCenterY) - 4.2f;
                a = cov(std::max(dHalo, -dHoleInner));
            } else if (layer == 1) {
                a = cov(dFill);
            } else {
                // Inner contour outline + crisp finger-separation crease lines + OK ring accent
                const float outline = cov(std::fabs(dFill + 0.8f) - 1.05f);
                const float c1 = seg(x, y, 63.5f, 62.0f, 58.0f, 22.0f, 1.05f);
                const float c2 = seg(x, y, 77.5f, 64.0f, 84.0f, 28.0f, 1.05f);
                const float c3 = seg(x, y, 49.0f, 76.0f, 58.0f, 64.0f, 1.15f);
                const float okInner = std::fabs(std::hypot(x - okCenterX, y - okCenterY) - 8.0f) - 0.95f;
                const float creases = std::min({c1, c2, c3, okInner});
                a = std::max(outline, std::min(cov(creases), cov(dFill)));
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

// Rotated image helper for tilted +3 hand sticker
inline void DrawImageRotated(ImDrawList* dl, ImTextureID tex, ImVec2 center, float w, float h,
                             float angleRad, bool mirror, ImU32 tint) {
    const float c = std::cos(angleRad), s = std::sin(angleRad);
    const float hw = w * 0.5f, hh = h * 0.5f;
    auto rot = [&](float lx, float ly) {
        return ImVec2(center.x + lx * c - ly * s, center.y + lx * s + ly * c);
    };
    const ImVec2 p0 = rot(-hw, -hh), p1 = rot(hw, -hh), p2 = rot(hw, hh), p3 = rot(-hw, hh);
    const float u0 = mirror ? 1.0f : 0.0f, u1 = mirror ? 0.0f : 1.0f;
    dl->AddImageQuad(tex, p0, p1, p2, p3, ImVec2(u0, 0.0f), ImVec2(u1, 0.0f), ImVec2(u1, 1.0f), ImVec2(u0, 1.0f), tint);
}

// Outlined rotated text helper (crisp 8-way dark stroke + bright white fill, zero mud)
inline void DrawOutlinedRotatedTextNBC(ImDrawList* dl, ImFont* font, float fs, ImVec2 center,
                                       float angleRad, ImU32 fillCol, ImU32 outlineCol, float strokePx, const char* txt) {
    if (!font || !txt || !txt[0]) return;
    const ImVec2 sz = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, txt);
    const ImVec2 basePos(center.x - sz.x * 0.5f, center.y - sz.y * 0.5f);
    const int vtxStart = dl->VtxBuffer.Size;
    static const float dirs[4][2] = {
        {0.85f,0.85f},{-0.85f,0.85f},{0.85f,-0.85f},{-0.85f,-0.85f}
    };
    for (int i = 0; i < 4; ++i) {
        dl->AddText(font, fs, ImVec2(basePos.x + dirs[i][0] * strokePx, basePos.y + dirs[i][1] * strokePx), outlineCol, txt);
    }
    dl->AddText(font, fs, basePos, fillCol, txt);
    const int vtxEnd = dl->VtxBuffer.Size;
    const float c = std::cos(angleRad), s = std::sin(angleRad);
    for (int i = vtxStart; i < vtxEnd; ++i) {
        ImVec2& p = dl->VtxBuffer[i].pos;
        const float dx = p.x - center.x, dy = p.y - center.y;
        p.x = center.x + dx * c - dy * s;
        p.y = center.y + dx * s + dy * c;
    }
}

// NBC-only score transition synced to the ~2.65s (79.5f @ 30fps) +3 hand animation
inline void DrawScoreTransitionNBC(ImDrawList* dl, ImFont* scoreFont,
                                   float x0, float y0, float w, float h,
                                   int score, ImU32 numCol,
                                   int burstPts, int oldScore, float frame,
                                   float scale) {
    char sBuf[16];
    std::snprintf(sBuf, sizeof(sBuf), "%d", std::max(0, score));
    const float maxScoreFs = std::min(96.0f * scale, h * 0.96f);
    const float fs = FitFontSize(scoreFont, maxScoreFs, 30.0f * scale, sBuf, w - 12.0f * scale);
    const ImVec2 center(std::floor(x0 + w * 0.5f + 0.5f), std::floor(y0 + h * 0.485f + 0.5f));
    const float step = h * (34.0f / 120.0f);

    if (burstPts == 3 && frame >= 0.0f) {
        dl->PushClipRect(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h), true);
        if (frame < 10.0f) {
            // Old score slides downward & fades cleanly as the hand pops up
            const float k = Smooth(0.0f, 8.0f, frame);
            char oBuf[16];
            std::snprintf(oBuf, sizeof(oBuf), "%d", std::max(0, oldScore));
            const float oFs = FitFontSize(scoreFont, maxScoreFs, 30.0f * scale, oBuf, w - 12.0f * scale);
            DrawCenteredText(dl, scoreFont, oFs, ImVec2(center.x, center.y + step * k),
                             WithAlpha(numCol, 1.0f - k), oBuf);
        } else if (frame >= 62.0f) {
            // New score rolls up cleanly from below right as the hand exits (matches 1000030327.mp4 00:08.75)
            const float k = Smooth(62.0f, 76.0f, frame);
            const float ease = 1.0f - (1.0f - k) * (1.0f - k) * (1.0f - k);
            DrawCenteredText(dl, scoreFont, fs, ImVec2(center.x, center.y + step * (1.0f - ease)),
                             WithAlpha(numCol, k), sBuf);
        }
        dl->PopClipRect();
        return;
    }
    DrawScoreTransition(dl, scoreFont, x0, y0, w, h, score, numCol, burstPts, oldScore, frame, scale, true);
}

// 1:1 NBC +3 "OK" Sticker Hand animation (79.5f @ 30fps = 2.65s). mirror = home/right side.
inline void DrawThreeHandNBC(ImDrawList* dl, ImFont* font, float cx, float topEdgeY, float cellH,
                             ImU32 primary, bool mirror, float frame) {
    if (frame < 1.0f || frame >= 79.0f) return;
    // Fade in quickly (1..7f), hold crisp, fade out smoothly (64..78f)
    const float opIn  = Smooth(1.0f, 7.0f, frame);
    const float opOut = 1.0f - Smooth(64.0f, 78.0f, frame);
    const float op    = opIn * opOut;
    if (op < 0.01f) return;

    // Spring-overshoot pop (0.72 -> 1.09 -> 1.00) + gentle exit shrink
    const float popK  = Clamp01((frame - 1.0f) / 11.0f);
    const float back  = 1.0f + 2.15f * std::pow(popK - 1.0f, 3.0f) + 1.15f * std::pow(popK - 1.0f, 2.0f);
    const float pop   = (frame < 12.0f) ? (0.72f + 0.28f * back)
                                        : (1.0f - 0.14f * Smooth(65.0f, 79.0f, frame));
    // Gentle micro-float during hold
    const float holdBob = std::sin((frame - 12.0f) * 0.18f) * cellH * 0.024f * Smooth(10.0f, 20.0f, frame) * opOut;
    const float riseY   = (1.0f - Smooth(1.0f, 9.0f, frame)) * cellH * 0.42f + Smooth(64.0f, 79.0f, frame) * cellH * 0.28f;

    const float sz = cellH * 1.44f * pop;
    const float dir = mirror ? -1.0f : 1.0f;
    // Slight inward tilt matching reference (-11 deg on right/home, +11 deg on left/away)
    const float baseTilt = (mirror ? -0.19f : 0.19f) + std::sin(frame * 0.12f) * 0.018f * opOut;
    const ImVec2 hCenter(cx - dir * cellH * 0.02f, topEdgeY + cellH * 0.09f + riseY + holdBob);

    // Ensure hand body fill is rich & dark enough that crisp white inner lines and +3 pop over any court
    const ImU32 darkBase = IM_COL32(12, 18, 30, 255);
    const ImU32 bodyFill = (Luminance(primary) > 0.45f) ? MixRgb(primary, darkBase, 0.58f)
                                                        : MixRgb(primary, darkBase, 0.18f);
    const ImU32 white    = IM_COL32(250, 252, 255, 255);
    const ImU32 outline  = IM_COL32(10, 14, 22, 255);

    const ImTextureID texHalo = static_cast<ImTextureID>(static_cast<uintptr_t>(HandTextureNBC(0)));
    const ImTextureID texFill = static_cast<ImTextureID>(static_cast<uintptr_t>(HandTextureNBC(1)));
    const ImTextureID texLine = static_cast<ImTextureID>(static_cast<uintptr_t>(HandTextureNBC(2)));

    // 1) Grounded soft shadow
    DrawImageRotated(dl, texHalo, ImVec2(hCenter.x + 2.5f, hCenter.y + 4.0f), sz, sz, baseTilt, mirror,
                     WithAlpha(IM_COL32(0, 0, 0, 255), 0.48f * op));
    // 2) Bright white outer die-cut sticker halo
    DrawImageRotated(dl, texHalo, hCenter, sz, sz, baseTilt, mirror, WithAlpha(white, op));
    // 3) Dark team-primary hand fill
    DrawImageRotated(dl, texFill, hCenter, sz, sz, baseTilt, mirror, WithAlpha(bodyFill, op));
    // 4) Crisp white inner contour, OK ring & finger creases
    DrawImageRotated(dl, texLine, hCenter, sz, sz, baseTilt, mirror, WithAlpha(white, 0.96f * op));

    // 5) Three staggered bold white "+3" callouts with crisp dark outer stroke
    const float sStroke = std::max(1.6f, sz * 0.022f);
    // Palm "+3" (largest, punches in with the hand)
    const float palmOp = Smooth(3.0f, 9.0f, frame) * opOut;
    const float palmSc = (frame < 13.0f) ? (0.78f + 0.22f * Smooth(3.0f, 11.0f, frame)) : 1.0f;
    const ImVec2 palmPos(hCenter.x + dir * sz * 0.13f, hCenter.y + sz * 0.14f);
    DrawOutlinedRotatedTextNBC(dl, font, sz * 0.26f * palmSc, palmPos, baseTilt * 0.35f,
                               WithAlpha(white, palmOp), WithAlpha(outline, 0.95f * palmOp), sStroke, "+3");

    // Left floating "+3" (angled slightly CCW beside OK loop)
    const float fLeftT  = Smooth(5.0f, 14.0f, frame);
    const float fLeftOp = fLeftT * opOut;
    const float fLeftUp = Smooth(5.0f, 56.0f, frame) * sz * 0.09f;
    if (fLeftOp > 0.01f) {
        const ImVec2 lPos(hCenter.x - dir * sz * 0.56f, hCenter.y + sz * 0.10f - fLeftUp);
        DrawOutlinedRotatedTextNBC(dl, font, sz * 0.21f * (0.75f + 0.25f * fLeftT), lPos,
                                   mirror ? -0.24f : 0.24f,
                                   WithAlpha(white, fLeftOp), WithAlpha(outline, 0.95f * fLeftOp), sStroke * 0.9f, "+3");
    }

    // Right floating "+3" (angled slightly CW above pinky)
    const float fRightT  = Smooth(8.0f, 17.0f, frame);
    const float fRightOp = fRightT * opOut;
    const float fRightUp = Smooth(8.0f, 58.0f, frame) * sz * 0.11f;
    if (fRightOp > 0.01f) {
        const ImVec2 rPos(hCenter.x + dir * sz * 0.48f, hCenter.y - sz * 0.22f - fRightUp);
        DrawOutlinedRotatedTextNBC(dl, font, sz * 0.20f * (0.75f + 0.25f * fRightT), rPos,
                                   mirror ? 0.22f : -0.22f,
                                   WithAlpha(white, fRightOp), WithAlpha(outline, 0.95f * fRightOp), sStroke * 0.9f, "+3");
    }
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
    g_sb.burstDur      = (pts == 3 ? ((g_sb.style == SB_STYLE_NBC) ? 79.5 : 52.0) : 42.0) / 30.0;
}

inline void Scorebug_TriggerPill(SbPillMode mode, const char* text, double dur = 3.0) {
    if (mode == SB_PILL_NONE || !text || !text[0]) return;
    g_sb.pillMode  = mode;
    sb_detail::UpperCopy(g_sb.pillText, sizeof(g_sb.pillText), text);
    g_sb.pillStart = ImGui::GetTime();
    g_sb.pillDur   = dur;
}

inline void Scorebug_ComputeAnchor(float sw, float sh, float boxW, float boxH,
                                   float marginX, float marginY,
                                   float& outX, float& outY,
                                   bool& outIsTop, bool& outIsLeft, bool& outIsRight) {
    const int p = std::clamp(g_sb.pos, 0, 5);
    outIsTop   = (p == 1 || p == 2 || p == 3);
    outIsLeft  = (p == 2 || p == 4);
    outIsRight = (p == 3 || p == 5);
    if (outIsLeft)       outX = std::floor(marginX);
    else if (outIsRight) outX = std::floor(sw - marginX - boxW);
    else                 outX = std::floor((sw - boxW) * 0.5f);
    if (outIsTop)        outY = std::floor(marginY);
    else                 outY = std::floor(sh - marginY - boxH);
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
    ImU32 accentCol, const SbPlayerSlot* optPlayer = nullptr, double dur = 4.0
) {
    g_sb.drawerMode   = SB_DRAWER_INSIGHT;
    g_sb.drawerAway   = isAway;
    g_sb.drawerStart  = ImGui::GetTime();
    g_sb.drawerDur    = std::max(1.8, dur);
    std::snprintf(g_sb.insHeader, sizeof(g_sb.insHeader), "%s", (header && header[0]) ? header : "INSIGHT");
    std::snprintf(g_sb.insTag,    sizeof(g_sb.insTag),    "%s", (tag && tag[0])       ? tag    : "");
    std::snprintf(g_sb.insLine1,  sizeof(g_sb.insLine1),  "%s", (line1 && line1[0])   ? line1  : "");
    std::snprintf(g_sb.insLine2,  sizeof(g_sb.insLine2),  "%s", (line2 && line2[0])   ? line2  : "");
    g_sb.insAccent  = accentCol ? accentCol : IM_COL32(245, 197, 24, 255);
    g_sb.insIsGrid  = false;
    g_sb.insHasPort = (optPlayer && optPlayer->valid);
    if (g_sb.insHasPort) g_sb.insPlayer = *optPlayer;
    else                 g_sb.insPlayer = {};
}

inline void Scorebug_TriggerTeamTotals(bool isAway, const char* abbrev, int pts,
                                       int fgm, int fga, int tpm, int tpa, double dur = 4.2) {
    g_sb.drawerMode   = SB_DRAWER_INSIGHT;
    g_sb.drawerAway   = isAway;
    g_sb.drawerStart  = ImGui::GetTime();
    g_sb.drawerDur    = std::max(1.8, dur);
    g_sb.insIsGrid    = true;
    g_sb.insHasPort   = false;
    g_sb.insPlayer    = {};
    g_sb.insAccent    = IM_COL32(245, 197, 24, 255);
    const char* ab    = (abbrev && abbrev[0]) ? abbrev : "TEAM";
    std::snprintf(g_sb.insHeader, sizeof(g_sb.insHeader), "%s / TEAM TOTALS", ab);
    for (int i = 0; g_sb.insHeader[i]; ++i)
        g_sb.insHeader[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(g_sb.insHeader[i])));
    std::snprintf(g_sb.insTag, sizeof(g_sb.insTag), "%s", ab);
    std::snprintf(g_sb.insGridVal[0], sizeof(g_sb.insGridVal[0]), "%d", std::max(0, pts));
    if (fga > 0 || fgm == 0) std::snprintf(g_sb.insGridVal[1], sizeof(g_sb.insGridVal[1]), "%d/%d", std::max(0, fgm), std::max(fgm, fga));
    else                     std::snprintf(g_sb.insGridVal[1], sizeof(g_sb.insGridVal[1]), "%d", std::max(0, fgm));
    if (tpa > 0 || tpm == 0) std::snprintf(g_sb.insGridVal[2], sizeof(g_sb.insGridVal[2]), "%d/%d", std::max(0, tpm), std::max(tpm, tpa));
    else                     std::snprintf(g_sb.insGridVal[2], sizeof(g_sb.insGridVal[2]), "%d", std::max(0, tpm));
    std::snprintf(g_sb.insLine1, sizeof(g_sb.insLine1), "PTS %s  |  FG %s  |  3PT %s", g_sb.insGridVal[0], g_sb.insGridVal[1], g_sb.insGridVal[2]);
    g_sb.insLine2[0] = '\0';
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

inline void Scorebug_TriggerBio(bool isAway, const SbPlayerSlot& p, double dur = 4.0) {
    g_sb.drawerMode  = SB_DRAWER_BIO;
    g_sb.drawerAway  = isAway;
    g_sb.bioPlayer   = p;
    g_sb.drawerStart = ImGui::GetTime();
    g_sb.drawerDur   = dur;
}

inline void Scorebug_TriggerViolToast(const char* callName, double dur = 3.0, int side = 0) {
    if (!callName || !callName[0]) return;
    g_sb.toastActive  = true;
    g_sb.toastIsFoul  = false;
    g_sb.toastInBonus = false;
    g_sb.toastSide    = side;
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
                                      bool inBonus, ImU32 teamPrimaryCol, double dur = 3.4, int side = 0) {
    if (!callName || !callName[0]) return;
    g_sb.toastActive  = true;
    g_sb.toastIsFoul  = true;
    g_sb.toastInBonus = inBonus;
    g_sb.toastSide    = side;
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
    if (!wideFont || !condFont || !nameFont) return;

    // Keep violations & fouls at original upper-right corner below SUBS across all styles
    const bool nbcCenterToast = false;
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
inline void DrawDotSep(ImDrawList* dl, ImVec2 c, float r, ImU32 col) {
    dl->AddCircleFilled(c, r, col, 12);
}

// Compact crisp flat NBA vertical icon badge (blue/red split + white NBA)
inline void DrawMiniNbaBadge(ImDrawList* dl, ImVec2 p0, ImVec2 p1, ImFont* condFont, float alpha) {
    const float w = p1.x - p0.x;
    const float h = p1.y - p0.y;
    const float rad = std::max(2.0f, w * 0.22f);
    const float midX = p0.x + w * 0.50f;
    dl->AddRectFilled(p0, ImVec2(midX, p1.y), WithAlpha(IM_COL32(29, 66, 138, 255), alpha), rad, ImDrawFlags_RoundCornersLeft);
    dl->AddRectFilled(ImVec2(midX, p0.y), p1, WithAlpha(IM_COL32(200, 16, 46, 255), alpha), rad, ImDrawFlags_RoundCornersRight);
    // Stylized white silhouette bar inside badge
    const float cx = p0.x + w * 0.52f;
    dl->AddCircleFilled(ImVec2(cx, p0.y + h * 0.24f), w * 0.14f, WithAlpha(IM_COL32(250, 252, 255, 255), alpha), 10);
    dl->AddLine(ImVec2(cx, p0.y + h * 0.36f), ImVec2(cx - w * 0.08f, p0.y + h * 0.68f),
                WithAlpha(IM_COL32(250, 252, 255, 255), alpha), std::max(1.5f, w * 0.16f));
    dl->AddLine(ImVec2(cx - w * 0.08f, p0.y + h * 0.68f), ImVec2(cx + w * 0.10f, p0.y + h * 0.88f),
                WithAlpha(IM_COL32(250, 252, 255, 255), alpha), std::max(1.2f, w * 0.11f));
    dl->AddRect(p0, p1, WithAlpha(IM_COL32(255, 255, 255, 220), alpha), rad, 0, 1.0f);
    if (condFont) {
        const float fs = std::max(7.0f, w * 0.42f);
        DrawCenteredText(dl, condFont, fs, ImVec2(p0.x + w * 0.50f, p1.y - fs * 0.55f),
                         WithAlpha(IM_COL32(255, 255, 255, 240), alpha), "NBA");
    }
}

// Helper to dequeue next pending sub when current sub drawer expires
inline bool AdvanceSubQueueIfNeeded(double now) {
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
        return true;
    }
    g_sb.drawerMode = SB_DRAWER_NONE;
    return false;
}

} // namespace sb_detail

// Centered flyout drawer styled 1:1 to NBC Peacock edit (1000025699.jpg)
inline void Scorebug_DrawNbcDrawer(ImDrawList* dl, float sw, double now,
                                   float anchorTopY, float sbW, const CachedTexture& awayLogo,
                                   const CachedTexture& homeLogo, float u, float scale,
                                   ImFont* condFont) {
    if (g_sb.drawerMode == SB_DRAWER_NONE) return;
    const double dElapsed = now - g_sb.drawerStart;
    if (dElapsed < 0.0 || dElapsed >= g_sb.drawerDur) {
        sb_detail::AdvanceSubQueueIfNeeded(now);
        return;
    }
    float slide = 1.0f;
    if (dElapsed < 0.24) slide = sb_detail::EaseOutCubic(static_cast<float>(dElapsed / 0.24));
    else if (dElapsed > g_sb.drawerDur - 0.24) slide = 1.0f - sb_detail::EaseInCubic(static_cast<float>((dElapsed - (g_sb.drawerDur - 0.24)) / 0.24));

    const SbTeamInfo& dt = g_sb.drawerAway ? g_sb.away : g_sb.home;
    const CachedTexture& dLogo = g_sb.drawerAway ? awayLogo : homeLogo;
    ImU32 pri = dt.primary, sec = dt.secondary;
    sb_detail::LookupBroadcastPalette(dt.abbrev, SB_STYLE_NBC, pri, sec);
    const ImU32 accentCol = (sb_detail::Luminance(sec) > 0.35f) ? sec : pri;

    const float w = sbW;
    const float hdrH = 29.0f * u;
    const float bodyH = (g_sb.drawerMode == SB_DRAWER_SUB) ? (78.0f * u) : (64.0f * u);
    const float h = hdrH + bodyH;
    const float x0 = std::floor((sw - w) * 0.5f);
    const float y1 = anchorTopY + (1.0f - slide) * 14.0f * u;
    const float y0 = y1 - h;
    const float rad = 7.0f * u;

    // Grounded soft shadow
    dl->AddRectFilled(ImVec2(x0 + 1.0f * u, y0 + 3.0f * u), ImVec2(x0 + w - 1.0f * u, y1),
                      sb_detail::WithAlpha(IM_COL32(0, 0, 0, 130), slide), rad, ImDrawFlags_RoundCornersTop);

    // Header bar (dark slate matching bottom strip)
    dl->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x0 + w, y0 + hdrH),
                                sb_detail::WithAlpha(IM_COL32(52, 56, 64, 250), slide),
                                sb_detail::WithAlpha(IM_COL32(52, 56, 64, 250), slide),
                                sb_detail::WithAlpha(IM_COL32(38, 41, 48, 252), slide),
                                sb_detail::WithAlpha(IM_COL32(38, 41, 48, 252), slide));
    // Body background (deep charcoal gradient)
    dl->AddRectFilledMultiColor(ImVec2(x0, y0 + hdrH), ImVec2(x0 + w, y1),
                                sb_detail::WithAlpha(IM_COL32(30, 34, 40, 252), slide),
                                sb_detail::WithAlpha(IM_COL32(24, 27, 33, 252), slide),
                                sb_detail::WithAlpha(IM_COL32(18, 20, 26, 254), slide),
                                sb_detail::WithAlpha(IM_COL32(22, 25, 30, 254), slide));
    // Subtle translucent logo watermark behind body
    if (dLogo.id != 0) {
        sb_detail::DrawZoomedLogo(dl, dLogo, ImVec2(x0, y0 + hdrH), ImVec2(x0 + w, y1), 1.45f, 0.5f, 0.08f * slide);
    }

    // Sleek team-color top accent bar + left edge accent strip
    dl->AddRectFilled(ImVec2(x0 + 2.0f * u, y0), ImVec2(x0 + w - 2.0f * u, y0 + 3.5f * u),
                      sb_detail::WithAlpha(accentCol, slide), rad, ImDrawFlags_RoundCornersTop);
    dl->AddRectFilled(ImVec2(x0, y0 + 2.0f * u), ImVec2(x0 + 5.0f * u, y1),
                      sb_detail::WithAlpha(accentCol, slide));
    dl->AddLine(ImVec2(x0, y0 + hdrH), ImVec2(x0 + w, y0 + hdrH),
                sb_detail::WithAlpha(IM_COL32(255, 255, 255, 58), slide), 1.0f);
    dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + w, y1),
                sb_detail::WithAlpha(IM_COL32(190, 196, 208, 175), slide), rad, ImDrawFlags_RoundCornersTop, 1.2f * u);

    char teamUp[32];
    if (dt.teamName[0]) sb_detail::UpperCopy(teamUp, sizeof(teamUp), dt.teamName);
    else sb_detail::UpperCopy(teamUp, sizeof(teamUp), dt.abbrev);

    if (g_sb.drawerMode == SB_DRAWER_SUB) {
        // Centered header: TEAM  •  SUBSTITUTION (with drawn dot)
        const char* rightTxt = "SUBSTITUTION";
        const float hFs = 19.0f * u;
        const float lw = condFont->CalcTextSizeA(hFs, FLT_MAX, 0.0f, teamUp).x;
        const float rw = condFont->CalcTextSizeA(hFs, FLT_MAX, 0.0f, rightTxt).x;
        const float dotGap = 16.0f * u;
        const float totalW = lw + dotGap * 2.0f + rw;
        const float hx = x0 + (w - totalW) * 0.5f;
        const float hy = y0 + hdrH * 0.5f;
        dl->AddText(condFont, hFs, ImVec2(hx, hy - hFs * 0.50f),
                    sb_detail::WithAlpha(IM_COL32(248, 250, 254, 255), slide), teamUp);
        sb_detail::DrawDotSep(dl, ImVec2(hx + lw + dotGap, hy), 2.6f * u,
                              sb_detail::WithAlpha(IM_COL32(240, 243, 248, 235), slide));
        dl->AddText(condFont, hFs, ImVec2(hx + lw + dotGap * 2.0f, hy - hFs * 0.50f),
                    sb_detail::WithAlpha(IM_COL32(248, 250, 254, 255), slide), rightTxt);

        // Center vertical divider
        const float midX = x0 + w * 0.5f;
        dl->AddLine(ImVec2(midX, y0 + hdrH + 10.0f * u), ImVec2(midX, y1 - 10.0f * u),
                    sb_detail::WithAlpha(IM_COL32(255, 255, 255, 58), slide), 1.0f);

        const float colW = w * 0.5f;
        for (int r = 0; r < 2; ++r) {
            const bool isIn = (r == 0);
            const SbPlayerSlot& p = isIn ? g_sb.subIn : g_sb.subOut;
            const float cx0 = x0 + r * colW + 18.0f * u;
            const float pSz = 66.0f * u;
            const float py0 = y1 - pSz;
            const ImU32 badgeCol = isIn ? IM_COL32(46, 174, 82, 255) : IM_COL32(218, 46, 56, 255);
            sb_detail::DrawPortrait(dl, p, ImVec2(cx0, py0), ImVec2(cx0 + pSz, y1), 0.0f,
                                    IM_COL32(255, 255, 255, 0), false, slide);

            // Pill badge above player name
            const float bx0 = cx0 + pSz + 14.0f * u;
            const float bW  = isIn ? 54.0f * u : 62.0f * u;
            const float bH  = 21.0f * u;
            const float by0 = y0 + hdrH + 12.0f * u;
            dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + bW, by0 + bH),
                              sb_detail::WithAlpha(badgeCol, slide), bH * 0.5f);
            sb_detail::DrawCenteredText(dl, condFont, 15.0f * u,
                                        ImVec2(bx0 + bW * 0.5f, by0 + bH * 0.5f),
                                        sb_detail::WithAlpha(IM_COL32(252, 253, 255, 255), slide),
                                        isIn ? "IN" : "OUT");

            char nm[40];
            if (p.lastName[0]) std::snprintf(nm, sizeof(nm), "#%d %s", p.jersey, p.lastName);
            else std::snprintf(nm, sizeof(nm), "PLAYER");
            char nmUp[40]; sb_detail::UpperCopy(nmUp, sizeof(nmUp), nm);
            const float maxNmW = colW - (pSz + 40.0f * u);
            const float nmFs = sb_detail::FitFontSize(condFont, 27.0f * u, 16.0f * u, nmUp, maxNmW);
            dl->AddText(condFont, nmFs, ImVec2(bx0, by0 + bH + 5.0f * u),
                        sb_detail::WithAlpha(IM_COL32(250, 252, 255, 255), slide), nmUp);
        }
    } else if (g_sb.drawerMode == SB_DRAWER_BIO && g_sb.bioPlayer.valid) {
        // NBC basket-made drawer: [Portrait] FULL NAME · POS (+18% readable scale)
        sb_detail::DrawCenteredText(dl, condFont, 26.0f * u, ImVec2(x0 + w * 0.5f, y0 + hdrH * 0.5f),
                                    sb_detail::WithAlpha(IM_COL32(252, 253, 255, 255), slide), teamUp);
        const float pSz = bodyH - 4.0f * u;
        const float px0 = x0 + 18.0f * u;
        const float py0 = y1 - pSz;
        sb_detail::DrawPortrait(dl, g_sb.bioPlayer, ImVec2(px0, py0), ImVec2(px0 + pSz, y1), 0.0f,
                                IM_COL32(255, 255, 255, 0), false, slide);

        char fullNm[80];
        if (g_sb.bioPlayer.firstName[0] && g_sb.bioPlayer.lastName[0])
            std::snprintf(fullNm, sizeof(fullNm), "%s %s", g_sb.bioPlayer.firstName, g_sb.bioPlayer.lastName);
        else
            std::snprintf(fullNm, sizeof(fullNm), "%s", g_sb.bioPlayer.lastName[0] ? g_sb.bioPlayer.lastName : "PLAYER");
        char fullUp[80]; sb_detail::UpperCopy(fullUp, sizeof(fullUp), fullNm);

        char metaBuf[48];
        if (g_sb.bioPlayer.pos[0])
            std::snprintf(metaBuf, sizeof(metaBuf), "#%d  |  %s", g_sb.bioPlayer.jersey, g_sb.bioPlayer.pos);
        else
            std::snprintf(metaBuf, sizeof(metaBuf), "#%d", g_sb.bioPlayer.jersey);

        const float tx0 = px0 + pSz + 18.0f * u;
        const float tx1 = x0 + w - 22.0f * u;
        const float rowCy = y0 + hdrH + bodyH * 0.50f;
        const float mFs = 34.0f * u;
        const float mW  = condFont->CalcTextSizeA(mFs, FLT_MAX, 0.0f, metaBuf).x;
        const float maxNameW = std::max(120.0f * u, (tx1 - mW - 22.0f * u) - tx0);
        const float nFs = sb_detail::FitFontSize(condFont, 36.0f * u, 20.0f * u, fullUp, maxNameW);
        dl->AddText(condFont, nFs, ImVec2(tx0, rowCy - nFs * 0.50f),
                    sb_detail::WithAlpha(IM_COL32(252, 253, 255, 255), slide), fullUp);
        dl->AddText(condFont, mFs, ImVec2(tx1 - mW, rowCy - mFs * 0.50f),
                    sb_detail::WithAlpha(IM_COL32(226, 232, 244, 255), slide), metaBuf);
    } else {
        const char* hdr = (g_sb.drawerMode == SB_DRAWER_INSIGHT && g_sb.insHeader[0]) ? g_sb.insHeader : teamUp;
        const char* l1  = (g_sb.drawerMode == SB_DRAWER_INSIGHT) ? g_sb.insLine1 : g_sb.bioPlayer.lastName;
        const char* l2  = (g_sb.drawerMode == SB_DRAWER_INSIGHT) ? g_sb.insLine2 : "";
        sb_detail::DrawCenteredText(dl, condFont, 27.0f * u, ImVec2(x0 + w * 0.5f, y0 + hdrH * 0.5f),
                                    sb_detail::WithAlpha(IM_COL32(252, 253, 255, 255), slide), hdr);
        auto drawStatRow = [&](const char* line, float ry, float cellH, float maxFs, ImU32 txtCol) {
            if (!line || !line[0]) return;
            // Split pipe-delimited stat strings into clean boxed broadcast cells
            const char* parts[8];
            int lens[8], count = 0;
            const char* p = line;
            while (*p && count < 8) {
                while (*p == ' ' || *p == '|') ++p;
                if (!*p) break;
                const char* st = p;
                while (*p && *p != '|') ++p;
                const char* en = p;
                while (en > st && *(en - 1) == ' ') --en;
                if (en > st) { parts[count] = st; lens[count] = static_cast<int>(en - st); ++count; }
            }
            if (count <= 1) {
                const float fs = sb_detail::FitFontSize(condFont, maxFs, 15.0f * u, line, w - 42.0f * u);
                sb_detail::DrawCenteredText(dl, condFont, fs, ImVec2(x0 + w * 0.5f, ry),
                                            sb_detail::WithAlpha(txtCol, slide), line);
                return;
            }
            const float padX = 18.0f * u;
            const float gapX = 8.0f * u;
            const float availW = w - padX * 2.0f - gapX * (count - 1);
            const float cellW = availW / static_cast<float>(count);
            for (int i = 0; i < count; ++i) {
                char cell[48];
                const int n = std::min(lens[i], 47);
                std::memcpy(cell, parts[i], static_cast<size_t>(n));
                cell[n] = '\0';
                const float cx0 = x0 + padX + i * (cellW + gapX);
                dl->AddRectFilled(ImVec2(cx0, ry - cellH * 0.5f), ImVec2(cx0 + cellW, ry + cellH * 0.5f),
                                  sb_detail::WithAlpha(IM_COL32(255, 255, 255, 16), slide), 4.0f * u);
                dl->AddRect(ImVec2(cx0, ry - cellH * 0.5f), ImVec2(cx0 + cellW, ry + cellH * 0.5f),
                            sb_detail::WithAlpha(IM_COL32(255, 255, 255, 34), slide), 4.0f * u, 0, 1.0f);
                const float fs = sb_detail::FitFontSize(condFont, maxFs, 14.0f * u, cell, cellW - 8.0f * u);
                sb_detail::DrawCenteredText(dl, condFont, fs, ImVec2(cx0 + cellW * 0.5f, ry),
                                            sb_detail::WithAlpha(txtCol, slide), cell);
            }
        };
        const bool hasL2 = (l2 && l2[0]);
        if (l1 && l1[0]) drawStatRow(l1, y0 + hdrH + (hasL2 ? 17.5f : 32.0f) * u, 26.0f * u, 23.0f * u, IM_COL32(252, 253, 255, 255));
        if (hasL2)       drawStatRow(l2, y0 + hdrH + 46.5f * u, 24.0f * u, 20.5f * u, IM_COL32(226, 232, 244, 250));
    }
    (void)scale;
}

// Docked silver-beveled drawer styled 1:1 to FanDuel edits (1000025698.jpg + 1000025700.jpg)
inline void Scorebug_DrawFanDuelDrawer(ImDrawList* dl, float sw, double now,
                                       float anchorTopY, const CachedTexture& awayLogo,
                                       const CachedTexture& homeLogo, float u, ImFont* condFont) {
    if (g_sb.drawerMode == SB_DRAWER_NONE) return;
    const double dElapsed = now - g_sb.drawerStart;
    if (dElapsed < 0.0 || dElapsed >= g_sb.drawerDur) {
        sb_detail::AdvanceSubQueueIfNeeded(now);
        return;
    }
    float slide = 1.0f;
    if (dElapsed < 0.24) slide = sb_detail::EaseOutCubic(static_cast<float>(dElapsed / 0.24));
    else if (dElapsed > g_sb.drawerDur - 0.24) slide = 1.0f - sb_detail::EaseInCubic(static_cast<float>((dElapsed - (g_sb.drawerDur - 0.24)) / 0.24));

    const SbTeamInfo& dt = g_sb.drawerAway ? g_sb.away : g_sb.home;
    const CachedTexture& dLogo = g_sb.drawerAway ? awayLogo : homeLogo;
    char ab[12]; sb_detail::UpperCopy(ab, sizeof(ab), dt.abbrev);

    const float centerX = sw * 0.5f;
    const float bodyW = (g_sb.drawerMode == SB_DRAWER_SUB) ? (470.0f * u) : (486.0f * u);
    const float bodyH = (g_sb.drawerMode == SB_DRAWER_SUB) ? (76.0f * u) : (68.0f * u);
    const float capW  = (g_sb.drawerMode == SB_DRAWER_SUB) ? (228.0f * u) : (264.0f * u);
    const float capH  = 25.0f * u;
    const float bx0 = std::floor(centerX - bodyW * 0.5f);
    const float bx1 = bx0 + bodyW;
    const float by1 = anchorTopY + 1.0f * u + (1.0f - slide) * 14.0f * u;
    const float by0 = by1 - bodyH;
    const float rad = 6.0f * u;

    // Outer dark shadow
    dl->AddRectFilled(ImVec2(bx0 + 1.0f * u, by0 + 2.0f * u), ImVec2(bx1 - 1.0f * u, by1),
                      sb_detail::WithAlpha(IM_COL32(0, 0, 0, 145), slide), rad, ImDrawFlags_RoundCornersTop);
    // Body charcoal gradient
    dl->AddRectFilledMultiColor(ImVec2(bx0, by0), ImVec2(bx1, by1),
                                sb_detail::WithAlpha(IM_COL32(58, 61, 68, 250), slide),
                                sb_detail::WithAlpha(IM_COL32(58, 61, 68, 250), slide),
                                sb_detail::WithAlpha(IM_COL32(34, 37, 42, 254), slide),
                                sb_detail::WithAlpha(IM_COL32(34, 37, 42, 254), slide));
    // 2-pass metallic chrome bevel matching main capsule-pill
    dl->AddRect(ImVec2(bx0, by0), ImVec2(bx1, by1),
                sb_detail::WithAlpha(IM_COL32(226, 232, 240, 230), slide), rad, ImDrawFlags_RoundCornersTop, 2.0f * u);
    dl->AddRect(ImVec2(bx0 - 1.0f * u, by0 - 1.0f * u), ImVec2(bx1 + 1.0f * u, by1),
                sb_detail::WithAlpha(IM_COL32(18, 20, 24, 210), slide), rad + 1.0f * u, ImDrawFlags_RoundCornersTop, 1.0f * u);

    // Centered top cap tab overlapping top border
    const float cx0 = std::floor(centerX - capW * 0.5f);
    const float cx1 = cx0 + capW;
    const float cy0 = by0 - capH + 1.0f * u;
    const float cy1 = by0 + 1.0f * u;
    dl->AddRectFilledMultiColor(ImVec2(cx0, cy0), ImVec2(cx1, cy1),
                                sb_detail::WithAlpha(IM_COL32(72, 76, 84, 252), slide),
                                sb_detail::WithAlpha(IM_COL32(72, 76, 84, 252), slide),
                                sb_detail::WithAlpha(IM_COL32(46, 50, 56, 254), slide),
                                sb_detail::WithAlpha(IM_COL32(46, 50, 56, 254), slide));
    dl->AddRect(ImVec2(cx0, cy0), ImVec2(cx1, cy1),
                sb_detail::WithAlpha(IM_COL32(218, 224, 234, 220), slide), 4.0f * u, ImDrawFlags_RoundCornersTop, 1.5f * u);

    if (g_sb.drawerMode == SB_DRAWER_SUB) {
        // Cap: "IND [logo] SUBSTITUTION"
        const float midY = (cy0 + cy1) * 0.5f;
        const float lFs = 16.5f * u;
        const float abW = condFont->CalcTextSizeA(lFs, FLT_MAX, 0.0f, ab).x;
        const float subW = condFont->CalcTextSizeA(lFs, FLT_MAX, 0.0f, "SUBSTITUTION").x;
        const float iconSz = 19.0f * u;
        const float tot = abW + 8.0f * u + iconSz + 8.0f * u + subW;
        float tx = centerX - tot * 0.5f;
        dl->AddText(condFont, lFs, ImVec2(tx, midY - lFs * 0.5f),
                    sb_detail::WithAlpha(IM_COL32(248, 250, 254, 255), slide), ab);
        tx += abW + 8.0f * u;
        if (dLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, dLogo, tx + iconSz * 0.5f, midY, iconSz, slide);
        tx += iconSz + 8.0f * u;
        dl->AddText(condFont, lFs, ImVec2(tx, midY - lFs * 0.5f),
                    sb_detail::WithAlpha(IM_COL32(248, 250, 254, 255), slide), "SUBSTITUTION");

        // Center vertical silver divider
        dl->AddLine(ImVec2(centerX, by0 + 10.0f * u), ImVec2(centerX, by1 - 8.0f * u),
                    sb_detail::WithAlpha(IM_COL32(220, 226, 236, 110), slide), 1.0f);

        const float colW = bodyW * 0.5f;
        for (int r = 0; r < 2; ++r) {
            const bool isIn = (r == 0);
            const SbPlayerSlot& p = isIn ? g_sb.subIn : g_sb.subOut;
            const float px0 = bx0 + r * colW + 10.0f * u;
            const float pSz = 68.0f * u;
            const float py0 = by1 - pSz;
            const ImU32 badgeCol = isIn ? IM_COL32(46, 174, 82, 255) : IM_COL32(218, 46, 56, 255);
            sb_detail::DrawPortrait(dl, p, ImVec2(px0, py0), ImVec2(px0 + pSz, by1), 0.0f,
                                    IM_COL32(255, 255, 255, 0), false, slide);

            const float infoX = px0 + pSz + 10.0f * u;
            const float infoY = by0 + 14.0f * u;
            if (isIn) {
                char jBuf[16]; std::snprintf(jBuf, sizeof(jBuf), "#%d", p.jersey);
                const float jFs = 21.0f * u;
                dl->AddText(condFont, jFs, ImVec2(infoX, infoY),
                            sb_detail::WithAlpha(IM_COL32(248, 250, 254, 255), slide), jBuf);
                const float jW = condFont->CalcTextSizeA(jFs, FLT_MAX, 0.0f, jBuf).x;
                const float bw = 42.0f * u, bh = 18.0f * u;
                const float bxx = infoX + jW + 8.0f * u;
                dl->AddRectFilled(ImVec2(bxx, infoY + 2.0f * u), ImVec2(bxx + bw, infoY + 2.0f * u + bh),
                                  sb_detail::WithAlpha(badgeCol, slide), bh * 0.5f);
                sb_detail::DrawCenteredText(dl, condFont, 13.5f * u,
                                            ImVec2(bxx + bw * 0.5f, infoY + 2.0f * u + bh * 0.5f),
                                            sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), slide), "IN");
            } else {
                const float bw = 50.0f * u, bh = 18.0f * u;
                dl->AddRectFilled(ImVec2(infoX, infoY + 2.0f * u), ImVec2(infoX + bw, infoY + 2.0f * u + bh),
                                  sb_detail::WithAlpha(badgeCol, slide), bh * 0.5f);
                sb_detail::DrawCenteredText(dl, condFont, 13.5f * u,
                                            ImVec2(infoX + bw * 0.5f, infoY + 2.0f * u + bh * 0.5f),
                                            sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), slide), "OUT");
            }
            char nmUp[32];
            if (p.lastName[0]) sb_detail::UpperCopy(nmUp, sizeof(nmUp), p.lastName);
            else std::snprintf(nmUp, sizeof(nmUp), "PLAYER");
            const float maxW = colW - (pSz + 26.0f * u);
            const float nmFs = sb_detail::FitFontSize(condFont, 26.0f * u, 16.0f * u, nmUp, maxW);
            dl->AddText(condFont, nmFs, ImVec2(infoX, infoY + 25.0f * u),
                        sb_detail::WithAlpha(IM_COL32(252, 253, 255, 255), slide), nmUp);
        }
    } else {
        // Leader / Stat / Insight card matching 1000025698.jpg: [NBA] HEADER + logos flanking 2 lines
        const char* hdr = (g_sb.drawerMode == SB_DRAWER_INSIGHT && g_sb.insHeader[0]) ? g_sb.insHeader : ab;
        const float hFs = sb_detail::FitFontSize(condFont, 16.0f * u, 11.5f * u, hdr, capW - 34.0f * u);
        const float hW = condFont->CalcTextSizeA(hFs, FLT_MAX, 0.0f, hdr).x;
        const float nbW = 11.0f * u, nbH = 18.0f * u;
        const float tot = nbW + 7.0f * u + hW;
        const float hx = centerX - tot * 0.5f;
        const float midY = (cy0 + cy1) * 0.5f;
        sb_detail::DrawMiniNbaBadge(dl, ImVec2(hx, midY - nbH * 0.5f), ImVec2(hx + nbW, midY + nbH * 0.5f), condFont, slide);
        dl->AddText(condFont, hFs, ImVec2(hx + nbW + 7.0f * u, midY - hFs * 0.5f),
                    sb_detail::WithAlpha(IM_COL32(248, 250, 254, 255), slide), hdr);

        // Flanking team logos inside body
        const float lSz = 48.0f * u;
        if (awayLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, awayLogo, bx0 + 36.0f * u, (by0 + by1) * 0.5f, lSz, slide);
        if (homeLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, homeLogo, bx1 - 36.0f * u, (by0 + by1) * 0.5f, lSz, slide);

        const char* l1 = (g_sb.drawerMode == SB_DRAWER_INSIGHT) ? g_sb.insLine1 : g_sb.bioPlayer.lastName;
        const char* l2 = (g_sb.drawerMode == SB_DRAWER_INSIGHT) ? g_sb.insLine2 : "";
        const float maxTextW = bodyW - 140.0f * u;
        if (l1 && l1[0]) {
            const float f1 = sb_detail::FitFontSize(condFont, 21.5f * u, 13.5f * u, l1, maxTextW);
            sb_detail::DrawCenteredText(dl, condFont, f1, ImVec2(centerX, by0 + (l2 && l2[0] ? 22.0f : 34.0f) * u),
                                        sb_detail::WithAlpha(IM_COL32(252, 253, 255, 255), slide), l1);
        }
        if (l2 && l2[0]) {
            const float f2 = sb_detail::FitFontSize(condFont, 21.5f * u, 13.5f * u, l2, maxTextW);
            sb_detail::DrawCenteredText(dl, condFont, f2, ImVec2(centerX, by0 + 46.0f * u),
                                        sb_detail::WithAlpha(IM_COL32(236, 240, 246, 245), slide), l2);
        }
    }
}

// Compact merged-color NBC/Peacock bar (15% shorter, semicircle-end shape kept, zero white corner gaps)
inline void Scorebug_DrawNBC(ImDrawList* dl, float sw, float sh, double now,
                             const CachedTexture& awayLogo, const CachedTexture& homeLogo,
                             ImFont* wideFont, ImFont* condFont) {
    const float scale  = std::clamp(sh / 1080.0f, 0.55f, 1.85f) * 0.85f;
    const float sbW    = 802.0f * scale; // -12% tighter width (removes empty gap between braces & scores)
    const float topH   = 110.0f * scale;
    const float botH   = 50.0f * scale;
    const float sbH    = topH + botH;
    float x0 = 0.0f, y0 = 0.0f;
    bool nbcIsTop = false, nbcIsLeft = false, nbcIsRight = false;
    Scorebug_ComputeAnchor(sw, sh, sbW, sbH, 24.0f * scale, 18.0f * scale, x0, y0, nbcIsTop, nbcIsLeft, nbcIsRight);
    const float yMid   = y0 + topH;
    const float yBot   = yMid + botH;
    const float cx     = x0 + sbW * 0.5f;
    const float clkW   = 172.0f * scale;
    const float clkL   = cx - clkW * 0.5f;
    const float clkR   = cx + clkW * 0.5f;
    const float tagW   = 58.0f * scale; // +40% thicker/stretchier sideways team tags
    const float outerR = 3.0f * scale;

    ImU32 awayPri = g_sb.away.primary, awaySec = g_sb.away.secondary;
    ImU32 homePri = g_sb.home.primary, homeSec = g_sb.home.secondary;
    sb_detail::LookupBroadcastPalette(g_sb.away.abbrev, SB_STYLE_NBC, awayPri, awaySec);
    sb_detail::LookupBroadcastPalette(g_sb.home.abbrev, SB_STYLE_NBC, homePri, homeSec);

    // Reference split: away = color wing + white panel, home = white wing + color panel
    const ImU32 white = IM_COL32(248, 250, 254, 255);
    const ImU32 ink   = IM_COL32(16, 20, 28, 255);
    const ImU32 aCol  = (sb_detail::Luminance(awayPri) > 0.58f) ? sb_detail::MixRgb(awayPri, ink, 0.6f) : awayPri;
    const ImU32 hCol  = (sb_detail::Luminance(homePri) > 0.58f) ? sb_detail::MixRgb(homePri, ink, 0.6f) : homePri;
    const ImU32 awayWing = aCol, awayInner = white;
    const ImU32 homeWing = white, homeInner = hCol;
    const ImU32 aTagCol = white, hTagCol = hCol;
    const ImU32 awayNum = aCol, homeNum = white;

    const double bElapsed = now - g_sb.burstStart;
    const bool   bLive    = bElapsed >= 0.0 && bElapsed < g_sb.burstDur;
    const float  bEnd     = static_cast<float>(g_sb.burstDur * 30.0);
    const float  aFrame   = (bLive && g_sb.burstSide == 1) ? static_cast<float>(bElapsed * 30.0) : -1.0f;
    const float  hFrame   = (bLive && g_sb.burstSide == 2) ? static_cast<float>(bElapsed * 30.0) : -1.0f;

    // Grounded outer shadow
    dl->AddRectFilled(ImVec2(x0 + 2.0f * scale, y0 + 5.0f * scale),
                      ImVec2(x0 + sbW - 2.0f * scale, yBot + 5.0f * scale),
                      IM_COL32(0, 0, 0, 150), outerR);

    // Full solid wing fills extending cleanly behind the outer edges (eliminates blue-arrow corner gaps!)
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(clkL + 1.0f * scale, yMid), awayWing, outerR, ImDrawFlags_RoundCornersTopLeft);
    dl->AddRectFilled(ImVec2(clkR - 1.0f * scale, y0), ImVec2(x0 + sbW, yMid), homeWing, outerR, ImDrawFlags_RoundCornersTopRight);

    // Semicircle-ended inner pill (1000025715.png arch kept!) filled with contrasting inner team color
    const float inY0  = y0 + 4.0f * scale;
    const float inY1  = yMid - 4.0f * scale;
    const float inH   = inY1 - inY0;
    const float inCy  = (inY0 + inY1) * 0.5f;
    const float archR = inH * 0.5f;
    dl->AddRectFilled(ImVec2(x0 + tagW, inY0), ImVec2(clkL + 1.0f * scale, inY1), awayInner, archR, ImDrawFlags_RoundCornersLeft);
    dl->AddRectFilled(ImVec2(clkR - 1.0f * scale, inY0), ImVec2(x0 + sbW - tagW, inY1), homeInner, archR, ImDrawFlags_RoundCornersRight);
    dl->AddRect(ImVec2(x0 + tagW, inY0), ImVec2(clkL + 1.0f * scale, inY1), IM_COL32(255, 255, 255, 52), archR, ImDrawFlags_RoundCornersLeft, 1.1f * scale);
    dl->AddRect(ImVec2(clkR - 1.0f * scale, inY0), ImVec2(x0 + sbW - tagW, inY1), IM_COL32(255, 255, 255, 52), archR, ImDrawFlags_RoundCornersRight, 1.1f * scale);

    // Score sweeps preserved
    const float wingW = clkL - x0;
    if (aFrame >= 0.0f) sb_detail::DrawScoreSweep(dl, x0, clkL, y0, yMid, x0, wingW, awayPri, aFrame, bEnd);
    if (hFrame >= 0.0f) sb_detail::DrawScoreSweep(dl, clkR, x0 + sbW, y0, yMid, x0 + sbW, wingW, homePri, hFrame, bEnd);

    // Logos in ringed team-color discs at the round ends
    const float discR = archR - 2.0f * scale;
    const float lSz = discR * 1.55f;
    const ImVec2 aLC(x0 + tagW + archR, inCy);
    const ImVec2 hLC(x0 + sbW - tagW - archR, inCy);
    dl->AddCircleFilled(aLC, discR, aCol, 48);
    dl->AddCircle(aLC, discR - 4.0f * scale, IM_COL32(255, 255, 255, 150), 48, 1.5f * scale);
    dl->AddCircleFilled(hLC, discR, sb_detail::ScaleRgb(hCol, 0.75f), 48);
    dl->AddCircle(hLC, discR - 2.0f * scale, IM_COL32(205, 235, 225, 210), 48, 3.0f * scale);
    if (awayLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, awayLogo, aLC.x, aLC.y, lSz, 1.0f);
    else sb_detail::DrawFallbackCrest(dl, aLC, lSz * 0.6f, g_sb.away.abbrev);
    if (homeLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, homeLogo, hLC.x, hLC.y, lSz, 1.0f);
    else sb_detail::DrawFallbackCrest(dl, hLC, lSz * 0.6f, g_sb.home.abbrev);

    // Sideways rotated 3-letter team tags on outer edges
    char aAb[12], hAb[12];
    sb_detail::UpperCopy(aAb, sizeof(aAb), g_sb.away.abbrev);
    sb_detail::UpperCopy(hAb, sizeof(hAb), g_sb.home.abbrev);
    // +40% thicker/stretchier sideways 3-letter team tags (3-pass faux-bold)
    const float tagFs = sb_detail::FitFontSize(condFont, 74.0f * scale, 40.0f * scale, aAb, topH - 14.0f * scale);
    const float hTagFs = sb_detail::FitFontSize(condFont, 74.0f * scale, 40.0f * scale, hAb, topH - 14.0f * scale);
    const float tagBold = 0.75f * scale;
    sb_detail::DrawRotatedText(dl, condFont, tagFs, ImVec2(x0 + tagW * 0.5f - tagBold, inCy), aTagCol, aAb, -1.5707963f);
    sb_detail::DrawRotatedText(dl, condFont, tagFs, ImVec2(x0 + tagW * 0.5f,           inCy), aTagCol, aAb, -1.5707963f);
    sb_detail::DrawRotatedText(dl, condFont, tagFs, ImVec2(x0 + tagW * 0.5f + tagBold, inCy), aTagCol, aAb, -1.5707963f);
    sb_detail::DrawRotatedText(dl, condFont, hTagFs, ImVec2(x0 + sbW - tagW * 0.5f - tagBold, inCy), hTagCol, hAb, +1.5707963f);
    sb_detail::DrawRotatedText(dl, condFont, hTagFs, ImVec2(x0 + sbW - tagW * 0.5f,           inCy), hTagCol, hAb, +1.5707963f);
    sb_detail::DrawRotatedText(dl, condFont, hTagFs, ImVec2(x0 + sbW - tagW * 0.5f + tagBold, inCy), hTagCol, hAb, +1.5707963f);

    // Mirrored curly { / } divider braces between logos and scores (1000016588.jpg NBC look)
    auto drawCurlyBrace = [&](float bx, float yTop, float yBottom, bool flipRight, ImU32 col) {
        const float midY = (yTop + yBottom) * 0.5f;
        const float dir  = flipRight ? 1.0f : -1.0f;
        const float amp  = 7.5f * scale;
        const float th   = 2.2f * scale;
        const float padY = 6.0f * scale;
        ImVec2 pts[7] = {
            ImVec2(bx + dir * 2.0f * scale, yTop + padY),
            ImVec2(bx, yTop + padY + 9.0f * scale),
            ImVec2(bx, midY - 7.0f * scale),
            ImVec2(bx + dir * amp, midY),
            ImVec2(bx, midY + 7.0f * scale),
            ImVec2(bx, yBottom - padY - 9.0f * scale),
            ImVec2(bx + dir * 2.0f * scale, yBottom - padY)
        };
        dl->AddPolyline(pts, 7, col, 0, th);
    };
    drawCurlyBrace(x0 + 182.0f * scale, inY0 + 6.0f * scale, inY1 - 6.0f * scale, false, aCol);
    drawCurlyBrace(x0 + sbW - 182.0f * scale, inY0 + 6.0f * scale, inY1 - 6.0f * scale, true, white);

    // +50% bigger rounded chunky NBC scores inside +40% wider score pods
    ImFont* nbcScoreFont = condFont;
    const float aScX0 = x0 + 188.0f * scale;
    const float aScW  = clkL - aScX0;
    const float hScX0 = clkR;
    const float hScW  = (x0 + sbW - 188.0f * scale) - clkR;
    sb_detail::DrawScoreTransitionNBC(dl, nbcScoreFont, aScX0, inY0 - 0.12f * inH, aScW, inH * 1.24f,
                                      g_sb.away.score, awayNum, g_sb.burstPts, g_sb.burstOldScore, aFrame, scale * 1.48f);
    sb_detail::DrawScoreTransitionNBC(dl, nbcScoreFont, hScX0, inY0 - 0.12f * inH, hScW, inH * 1.24f,
                                      g_sb.home.score, homeNum, g_sb.burstPts, g_sb.burstOldScore, hFrame, scale * 1.48f);
    // (+3 sticker hand drawn after Scorebug_DrawNbcDrawer below so it never clips under GAME FLOW!)

    // Center glossy dark clock hub + frosted peacock fan + SOFTER condFont clock
    dl->AddRectFilledMultiColor(ImVec2(clkL, y0), ImVec2(clkR, yMid),
                                IM_COL32(26, 29, 34, 255), IM_COL32(26, 29, 34, 255),
                                IM_COL32(12, 14, 18, 255), IM_COL32(12, 14, 18, 255));
    // Gray watermark behind the clock: user-supplied peacock_bg.png, else a soft gray plate
    static bool s_bgLoaded = false;
    static CachedTexture s_bgTex{};
    if (!s_bgLoaded) {
        s_bgLoaded = true;
        s_bgTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "peacock_bg", "peacock_bg");
    }
    if (s_bgTex.id != 0)
        wipe_detail::DrawLogoNormalized(dl, s_bgTex, cx, y0 + topH * 0.48f, topH * 1.10f, 0.28f);
    else
        dl->AddRectFilled(ImVec2(clkL + 12.0f * scale, y0 + 12.0f * scale),
                          ImVec2(clkR - 12.0f * scale, y0 + 78.0f * scale), IM_COL32(255, 255, 255, 30), 26.0f * scale);
    // Home-color tint rising from the bottom-right corner
    const ImU32 tint0 = hCol & ~IM_COL32_A_MASK;
    dl->AddRectFilledMultiColor(ImVec2(cx, y0 + topH * 0.55f), ImVec2(clkR, yMid),
                                tint0, tint0, tint0 | (150u << IM_COL32_A_SHIFT), tint0);

    ImFont* brandFont = (g_sbMontSmallFont ? g_sbMontSmallFont : (g_sbMontFont ? g_sbMontFont : condFont));
    const char* brand = "peacock";
    const float brFs = 25.0f * scale;
    const float brW = brandFont->CalcTextSizeA(brFs, FLT_MAX, 0.0f, brand).x;
    const float brCx = std::floor(cx - 3.0f * scale + 0.5f);
    const float brCy = std::floor(y0 + 17.0f * scale + 0.5f);
    sb_detail::DrawCenteredText(dl, brandFont, brFs, ImVec2(brCx, brCy), white, brand);
    const float divX = std::floor(cx + brW * 0.5f + 2.0f * scale + 0.5f);
    dl->AddLine(ImVec2(divX, std::floor(y0 + 7.0f * scale + 0.5f)),
                ImVec2(divX, std::floor(y0 + 28.0f * scale + 0.5f)), white, 1.5f * scale);


    char clkBuf[16];
    if (g_sb.hasClock) sb_detail::FormatClock(g_sb.clockSec, clkBuf, sizeof(clkBuf));
    else std::snprintf(clkBuf, sizeof(clkBuf), "0:00");
    const float clkFs = sb_detail::FitFontSize(condFont, 56.0f * scale, 28.0f * scale, clkBuf, clkW - 14.0f * scale);
    sb_detail::DrawCenteredText(dl, condFont, clkFs, ImVec2(cx, y0 + 57.0f * scale),
                                IM_COL32(252, 253, 255, 255), clkBuf);

    char qBuf[12], scBuf[12];
    sb_detail::FormatQuarter(g_sb.quarter, qBuf, sizeof(qBuf));
    for (char* c = qBuf; *c; ++c) *c = static_cast<char>(std::toupper(static_cast<unsigned char>(*c)));
    const bool scLow = g_sb.hasShotClock && g_sb.shotClock <= 5;
    if (g_sb.hasShotClock && g_sb.shotClockF > 0.0f && g_sb.shotClockF < 5.0f)
        std::snprintf(scBuf, sizeof(scBuf), "%.1f", g_sb.shotClockF);
    else
        std::snprintf(scBuf, sizeof(scBuf), "%d", g_sb.hasShotClock ? std::clamp(g_sb.shotClock, 0, 24) : 24);

    // Quarter as big number + small raised suffix ("1" + "ST"); OT stays one size
    const float qBig = 46.0f * scale, qSmall = 30.0f * scale;
    const float qY = y0 + 90.0f * scale;
    const bool  split = g_sb.quarter >= 1 && g_sb.quarter <= 4;
    const char  qNum[2] = { split ? qBuf[0] : '\0', '\0' };
    const char* qSuf = split ? qBuf + 1 : qBuf;
    const float numW = split ? condFont->CalcTextSizeA(qBig, FLT_MAX, 0.0f, qNum).x : 0.0f;
    const float qx = clkL + 22.0f * scale;
    if (split) dl->AddText(condFont, qBig, ImVec2(qx, qY - qBig * 0.5f), white, qNum);
    dl->AddText(condFont, qSmall, ImVec2(qx + numW + 1.0f * scale, qY - qBig * 0.5f + 5.0f * scale), white, qSuf);

    const ImVec2 scC(std::floor(cx + 48.0f * scale + 0.5f), std::floor(y0 + 92.0f * scale + 0.5f));
    if (scLow) dl->AddRectFilled(ImVec2(scC.x - 27.0f * scale, scC.y - 14.0f * scale),
                                 ImVec2(scC.x + 27.0f * scale, scC.y + 14.0f * scale),
                                 IM_COL32(220, 38, 38, 150), 8.0f * scale);
    sb_detail::DrawCenteredText(dl, (31.0f * scale <= 32.0f && g_sbCondSmallFont) ? g_sbCondSmallFont : condFont, 31.0f * scale, scC, white, scBuf);

    // Flat charcoal footer
    dl->AddRectFilled(ImVec2(x0, yMid), ImVec2(x0 + sbW, yBot), IM_COL32(48, 48, 50, 255), outerR, ImDrawFlags_RoundCornersBottom);
    const float dashW = 23.0f * scale;
    const float dashG = 5.5f * scale;
    const float dashH = 5.0f * scale;
    const float dashY = yMid + 8.0f * scale;
    for (int i = 0; i < 7; ++i) {
        const float ax = x0 + 8.0f * scale + i * (dashW + dashG);
        if (i < g_sb.away.timeoutsLeft)
            dl->AddRectFilled(ImVec2(ax, dashY), ImVec2(ax + dashW, dashY + dashH), IM_COL32(248, 250, 254, 248));
        else
            dl->AddRectFilled(ImVec2(ax, dashY), ImVec2(ax + dashW, dashY + dashH), IM_COL32(248, 250, 254, 60));

        const float hx = x0 + sbW - 8.0f * scale - (i + 1) * dashW - i * dashG;
        if (i < g_sb.home.timeoutsLeft)
            dl->AddRectFilled(ImVec2(hx, dashY), ImVec2(hx + dashW, dashY + dashH), IM_COL32(248, 250, 254, 248));
        else
            dl->AddRectFilled(ImVec2(hx, dashY), ImVec2(hx + dashW, dashY + dashH), IM_COL32(248, 250, 254, 60));
    }

    const float remCy = std::floor(yMid + 27.0f * scale + 0.5f);
    const float foulCy = std::floor(yMid + 31.5f * scale + 0.5f);
    const float bFs   = std::max(13.0f, 31.5f * scale);
    const float cFs   = 50.0f * scale;

    // Single crisp pass with subtle drop shadow (prevents condensed glyph counters from closing up at phone res)
    auto drawBold = [&](float x, float yCenter, float fs, ImU32 col, const char* txt) {
        const float px = std::floor(x + 0.5f);
        const float py = std::floor(yCenter - fs * 0.50f + 0.5f);
        dl->AddText(condFont, fs, ImVec2(px, py + 1.0f), IM_COL32(0, 0, 0, 155), txt);
        dl->AddText(condFont, fs, ImVec2(px, py), col, txt);
    };

    // High-legibility FOULS label + bright digit (+ amber BONUS badge at >= 5 fouls)
    ImFont* footerFont = (bFs <= 32.0f && g_sbCondSmallFont) ? g_sbCondSmallFont : condFont;
    auto drawFoulReadout = [&](float centerX, int fouls) {
        const bool bonus = (fouls >= 5);
        char lbl[16];
        char num[16];
        std::snprintf(lbl, sizeof(lbl), "FOULS ");
        std::snprintf(num, sizeof(num), bonus ? "%d BONUS" : "%d", fouls);
        const float lw = footerFont->CalcTextSizeA(bFs, FLT_MAX, 0.0f, lbl).x;
        const float nw = footerFont->CalcTextSizeA(bFs, FLT_MAX, 0.0f, num).x;
        const float startX = std::floor(centerX - (lw + nw) * 0.5f + 0.5f);
        const float py = std::floor(foulCy - bFs * 0.50f + 0.5f);
        const ImU32 lblCol = IM_COL32(236, 240, 246, 212);
        const ImU32 numCol = bonus ? IM_COL32(251, 191, 36, 255) : IM_COL32(255, 255, 255, 255);
        dl->AddText(footerFont, bFs, ImVec2(startX, py + 1.0f), IM_COL32(0, 0, 0, 165), lbl);
        dl->AddText(footerFont, bFs, ImVec2(startX, py), lblCol, lbl);
        const float numX = std::floor(startX + lw + 0.5f);
        dl->AddText(footerFont, bFs, ImVec2(numX, py + 1.0f), IM_COL32(0, 0, 0, 165), num);
        dl->AddText(footerFont, bFs, ImVec2(numX, py), numCol, num);
    };

    const float foulMid = 8.0f * scale + (7.0f * dashW + 6.0f * dashG) * 0.5f; // centered under the dashes
    drawFoulReadout(x0 + foulMid, g_sb.away.fouls);
    drawFoulReadout(x0 + sbW - foulMid, g_sb.home.fouls);

    // Center: [nba.png] live Association/Playoff banner OR NBA ON NBC • TIP-OFF
    static bool s_nbcNbaLoaded = false;
    static CachedTexture s_nbcNbaTex{};
    if (!s_nbcNbaLoaded) {
        s_nbcNbaLoaded = true;
        s_nbcNbaTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "nba_logo");
        if (s_nbcNbaTex.id == 0) s_nbcNbaTex = Wipe_GetTexture(kPortraitDir, kPortraitDirAlt, "nba", "nba_root");
    }
    const CachedTexture nbaTex = s_nbcNbaTex;
    const float nbH = 38.0f * scale;
    const float nbW = (nbaTex.id != 0 && nbaTex.h > 0) ? (nbH * (static_cast<float>(nbaTex.w) / static_cast<float>(nbaTex.h))) : 0.0f;
    const float nbGap = (nbW > 0.0f) ? (nbW + 8.0f * scale) : 0.0f;

    if (g_assoc.valid && g_assoc.footerBanner[0]) {
        const float maxMidW = (sbW - 260.0f * scale) - nbGap;
        const float fFs = sb_detail::FitFontSize(condFont, cFs, 20.0f * scale, g_assoc.footerBanner, std::max(80.0f * scale, maxMidW));
        const float fw = condFont->CalcTextSizeA(fFs, FLT_MAX, 0.0f, g_assoc.footerBanner).x;
        float mx = cx - (nbGap + fw) * 0.5f;
        if (nbW > 0.0f && nbaTex.id != 0) {
            const float ih = fFs * 0.88f;
            const float iw = ih * (static_cast<float>(nbaTex.w) / static_cast<float>(nbaTex.h));
            dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(nbaTex.id)),
                         ImVec2(mx, remCy - ih * 0.5f), ImVec2(mx + iw, remCy + ih * 0.5f),
                         ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 255));
            mx += iw + 8.0f * scale;
        }
        drawBold(mx, remCy, fFs, IM_COL32(252, 253, 255, 255), g_assoc.footerBanner);
    } else {
        const char* mid = "NBA THURSDAY";
        const float midW = condFont->CalcTextSizeA(cFs, FLT_MAX, 0.0f, mid).x;
        float mx = cx - (nbGap + midW) * 0.5f;
        if (nbW > 0.0f) {
            dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(nbaTex.id)),
                         ImVec2(mx, remCy - nbH * 0.5f), ImVec2(mx + nbW, remCy + nbH * 0.5f),
                         ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 255));
            mx += nbGap;
        }
        drawBold(mx, remCy, cFs, white, mid);
    }

    // Subtle 1px silver outer hairline so dark teams pop off dark seats
    dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + sbW, yBot), IM_COL32(226, 232, 240, 100), outerR, 0, 1.2f * scale);

    const float nbcDrawerY = nbcIsTop ? std::floor(sh - 18.0f * scale) : y0;
    Scorebug_DrawNbcDrawer(dl, sw, now, nbcDrawerY, sbW, awayLogo, homeLogo, scale * 0.90f, scale, condFont);
    if (g_sb.burstPts == 3) {
        // Draw over BOTH the scorebug AND the GAME FLOW drawer so the hand & +3 badges are never clipped
        sb_detail::DrawThreeHandNBC(dl, condFont, aScX0 + aScW * 0.5f, y0, topH, awayPri, false, aFrame);
        sb_detail::DrawThreeHandNBC(dl, condFont, hScX0 + hScW * 0.5f, y0, topH, homePri, true, hFrame);
    }
    Scorebug_DrawToast(dl, sw, sh, now);
}

// 1:1 FanDuel Sports Network rounded capsule-pill matching edits 1000025698.jpg & 1000025700.jpg
inline void Scorebug_DrawFanDuel(ImDrawList* dl, float sw, float sh, double now,
                                 const CachedTexture& awayLogo, const CachedTexture& homeLogo,
                                 ImFont* /*wideFont*/, ImFont* condFont) {
    const float scale = std::clamp(sh / 1080.0f, 0.55f, 1.85f);
    const float u = std::min(scale * 0.869f, (sw * 0.92f) / 1040.0f); // +10% balanced Sportsnet size
    const float sbW = 1040.0f * u;
    const float barH = 80.0f * u;
    const float stripH = 26.0f * u;
    const float totalH = barH + stripH;
    float x0 = 0.0f, y0 = 0.0f;
    bool fdIsTop = false, fdIsLeft = false, fdIsRight = false;
    Scorebug_ComputeAnchor(sw, sh, sbW, totalH, 24.0f * scale, 24.0f * scale, x0, y0, fdIsTop, fdIsLeft, fdIsRight);
    const float yMid = y0 + barH;
    const float yBot = yMid + stripH;
    const float centerX = x0 + sbW * 0.5f;
    const float clkW = 270.0f * u;
    const float clkL = centerX - clkW * 0.5f;
    const float clkR = centerX + clkW * 0.5f;
    const float scW  = 121.0f * u;
    const float bonW = 23.0f * u;
    const float pillR = 14.0f * u; // shallow rounded ends, logos sit inside

    // Sportsnet rule: ONE unified color per side — away ALWAYS brushed silver/gray, home ALWAYS team primary
    const ImU32 awaySilverTop = IM_COL32(214, 220, 228, 255);
    const ImU32 awaySilverBot = IM_COL32(174, 182, 194, 255);
    const ImU32 awayPri = awaySilverTop;
    const ImU32 homePri = g_sb.home.primary;
    const ImU32 homeShade = sb_detail::ScaleRgb(homePri, 0.84f);

    const double bElapsed = now - g_sb.burstStart;
    const bool   bLive  = bElapsed >= 0.0 && bElapsed < g_sb.burstDur;
    const float  bEnd   = static_cast<float>(g_sb.burstDur * 30.0);
    const float  aFrame = (bLive && g_sb.burstSide == 1) ? static_cast<float>(bElapsed * 30.0) : -1.0f;
    const float  hFrame = (bLive && g_sb.burstSide == 2) ? static_cast<float>(bElapsed * 30.0) : -1.0f;

    // Outer grounded capsule shadow
    dl->AddRectFilled(ImVec2(x0 + 2.0f * u, y0 + 5.0f * u), ImVec2(x0 + sbW - 2.0f * u, yBot + 5.0f * u),
                      IM_COL32(0, 0, 0, 155), pillR);

    // Base capsule fill clipped cleanly inside rounded corners
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + sbW, yBot), IM_COL32(18, 22, 28, 255), pillR);

    // Left away side: unified single silver/gray metallic fill across wing + score cell
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(clkL, yMid), awaySilverTop, pillR, ImDrawFlags_RoundCornersTopLeft);
    dl->AddRectFilledMultiColor(ImVec2(x0 + pillR * 0.40f, y0), ImVec2(clkL, yMid),
                                awaySilverTop, awaySilverTop, awaySilverBot, awaySilverBot);
    dl->AddLine(ImVec2(clkL - scW, y0 + 4.0f * u), ImVec2(clkL - scW, yMid - 4.0f * u), IM_COL32(255, 255, 255, 165), 1.2f * u);

    // Matte black center clock hub
    dl->AddRectFilled(ImVec2(clkL, y0), ImVec2(clkR, yMid), IM_COL32(12, 15, 20, 255));

    // Right home side: unified single team color fill across score cell + wing
    dl->AddRectFilled(ImVec2(clkR, y0), ImVec2(x0 + sbW, yMid), homePri, pillR, ImDrawFlags_RoundCornersTopRight);
    dl->AddRectFilledMultiColor(ImVec2(clkR, y0), ImVec2(x0 + sbW - pillR * 0.40f, yMid),
                                homePri, homePri, homeShade, homeShade);
    dl->AddLine(ImVec2(clkR + scW, y0 + 4.0f * u), ImVec2(clkR + scW, yMid - 4.0f * u), IM_COL32(255, 255, 255, 120), 1.2f * u);

    // Score sweeps preserved
    const float wingW = clkL - x0;
    if (aFrame >= 0.0f) sb_detail::DrawScoreSweep(dl, x0, clkL, y0, yMid, x0, wingW, awayPri, aFrame, bEnd);
    if (hFrame >= 0.0f) sb_detail::DrawScoreSweep(dl, clkR, x0 + sbW, y0, yMid, x0 + sbW, wingW, homePri, hFrame, bEnd);

    // Perforated texture on the silver away wing
    for (float py = y0 + 8.0f * u; py < yMid - 4.0f * u; py += 9.0f * u)
        for (float px = x0 + 14.0f * u; px < clkL - scW - bonW - 3.0f * u; px += 9.0f * u)
            dl->AddRectFilled(ImVec2(px, py), ImVec2(px + 2.2f * u, py + 3.2f * u), IM_COL32(120, 128, 142, 80));
    dl->AddRect(ImVec2(clkR + 2.0f * u, y0 + 2.0f * u), ImVec2(clkR + scW - 2.0f * u, yMid - 2.0f * u),
                IM_COL32(255, 255, 255, 110), 0.0f, 0, 1.4f * u);

    // Bottom silver rail with dark slant-ended timeout inset
    dl->AddRectFilled(ImVec2(x0, yMid), ImVec2(x0 + sbW, yBot), IM_COL32(196, 203, 214, 255), pillR, ImDrawFlags_RoundCornersBottom);
    dl->AddQuadFilled(ImVec2(x0 + 104.0f * u, yMid), ImVec2(x0 + sbW - 104.0f * u, yMid),
                      ImVec2(x0 + sbW - 90.0f * u, yBot - 3.0f * u), ImVec2(x0 + 90.0f * u, yBot - 3.0f * u),
                      IM_COL32(24, 28, 35, 255));

    // Records in white tabs at both bottom corners
    const float stripCy = yMid + (stripH - 3.0f * u) * 0.5f;
    auto fmtShortRec = [](const SbAssocTeam& t, char* out, size_t n) {
        if (!g_assoc.valid || !t.valid) { out[0] = '\0'; return; }
        if (t.l10W >= 0 && t.l10L >= 0) std::snprintf(out, n, "%d-%d", t.l10W, t.l10L);
        else if (t.winPct >= 0.0f)      std::snprintf(out, n, ".%03d", static_cast<int>(t.winPct * 1000.0f + 0.5f));
        else out[0] = '\0';
    };
    char aRec[20] = {}, hRec[20] = {};
    fmtShortRec(g_assoc.away, aRec, sizeof(aRec));
    fmtShortRec(g_assoc.home, hRec, sizeof(hRec));
    const ImU32 ink = IM_COL32(14, 16, 22, 255);
    const ImU32 white = IM_COL32(252, 253, 255, 255);
    dl->AddRectFilled(ImVec2(x0, yMid), ImVec2(x0 + 96.0f * u, yBot), white, pillR, ImDrawFlags_RoundCornersBottomLeft);
    dl->AddRectFilled(ImVec2(x0 + sbW - 96.0f * u, yMid), ImVec2(x0 + sbW, yBot), white, pillR, ImDrawFlags_RoundCornersBottomRight);
    if (aRec[0]) sb_detail::DrawCenteredText(dl, condFont, 27.0f * u, ImVec2(x0 + 48.0f * u, yMid + stripH * 0.48f), ink, aRec);
    if (hRec[0]) sb_detail::DrawCenteredText(dl, condFont, 27.0f * u, ImVec2(x0 + sbW - 48.0f * u, yMid + stripH * 0.48f), ink, hRec);

    // 7 timeout dashes per side; remaining ones light up nearest the center
    const float toW = 27.0f * u, toGap = 9.0f * u, toH = 6.0f * u;
    for (int i = 0; i < 7; ++i) { // i = 0 is the dash nearest the center
        const float ax = centerX - 163.0f * u - (i + 1) * toW - i * toGap;
        const float hx = centerX + 163.0f * u + i * (toW + toGap);
        dl->AddRectFilled(ImVec2(ax, stripCy - toH * 0.5f), ImVec2(ax + toW, stripCy + toH * 0.5f),
                          (i < g_sb.away.timeoutsLeft) ? white : IM_COL32(255, 255, 255, 50), toH * 0.5f);
        dl->AddRectFilled(ImVec2(hx, stripCy - toH * 0.5f), ImVec2(hx + toW, stripCy + toH * 0.5f),
                          (i < g_sb.home.timeoutsLeft) ? white : IM_COL32(255, 255, 255, 50), toH * 0.5f);
    }

    // Vertical BONUS tabs between abbreviation and score
    auto bonusTab = [&](float bx, float angle) {
        dl->AddRectFilled(ImVec2(bx, y0 + 3.0f * u), ImVec2(bx + bonW, yMid - 2.0f * u), white);
        sb_detail::DrawRotatedText(dl, condFont, 22.0f * u, ImVec2(bx + bonW * 0.5f, y0 + barH * 0.50f),
                                   ink, "BONUS", angle);
    };
    if (g_sb.away.inBonus) bonusTab(clkL - scW - bonW, -1.570796f);
    if (g_sb.home.inBonus) bonusTab(clkR + scW, 1.570796f);

    // Chrome bevel ring
    dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + sbW, yBot), IM_COL32(218, 224, 234, 245), pillR, 0, 4.0f * u);
    dl->AddRect(ImVec2(x0 - 2.0f * u, y0 - 2.0f * u), ImVec2(x0 + sbW + 2.0f * u, yBot + 2.0f * u),
                IM_COL32(60, 66, 76, 230), pillR + 2.0f * u, 0, 1.5f * u);

    // Bold condensed HOU / IND pulled tightly next to overhanging circular logos
    char aAb[12], hAb[12];
    sb_detail::UpperCopy(aAb, sizeof(aAb), g_sb.away.abbrev);
    sb_detail::UpperCopy(hAb, sizeof(hAb), g_sb.home.abbrev);
    const float fdAbbrMaxW = 140.0f * u;
    const float aAbFs = sb_detail::FitFontSize(condFont, 84.0f * u, 42.0f * u, aAb, fdAbbrMaxW);
    const float hAbFs = sb_detail::FitFontSize(condFont, 84.0f * u, 42.0f * u, hAb, fdAbbrMaxW);
    // Dark crisp ink on always-silver away wing; luminance-checked on home wing
    const ImU32 hAbCol = (sb_detail::Luminance(homePri) > 0.62f) ? IM_COL32(18, 22, 30, 255) : IM_COL32(252, 253, 255, 255);
    sb_detail::DrawCenteredText(dl, condFont, aAbFs, ImVec2(x0 + 169.0f * u, y0 + barH * 0.50f),
                                IM_COL32(18, 22, 30, 255), aAb);
    sb_detail::DrawCenteredText(dl, condFont, hAbFs, ImVec2(x0 + sbW - 171.0f * u, y0 + barH * 0.50f),
                                hAbCol, hAb);

    // Scores (Barlow Condensed Bold — dark on silver left cell, white on navy right cell)
    const ImU32 hNumCol = (sb_detail::Luminance(homePri) > 0.62f) ? IM_COL32(18, 22, 30, 255) : IM_COL32(252, 253, 255, 255);
    sb_detail::DrawScoreTransition(dl, condFont, clkL - scW, y0 - 0.07f * barH, scW, barH * 1.14f,
                                   g_sb.away.score, IM_COL32(18, 20, 26, 255), g_sb.burstPts, g_sb.burstOldScore, aFrame, scale * 1.70f, true, 0.50f);
    sb_detail::DrawScoreTransition(dl, condFont, clkR, y0 - 0.07f * barH, scW, barH * 1.14f,
                                   g_sb.home.score, hNumCol, g_sb.burstPts, g_sb.burstOldScore, hFrame, scale * 1.70f, true, 0.50f);
    if (g_sb.burstPts == 3) {
        sb_detail::DrawThreeHand(dl, condFont, clkL - scW * 0.5f, yMid, barH, awayPri, g_sb.away.secondary, false, aFrame);
        sb_detail::DrawThreeHand(dl, condFont, clkR + scW * 0.5f, yMid, barH, homePri, g_sb.home.secondary, true, hFrame);
    }

    // Center clock hub ("4TH  :49  24")
    char qBuf[12], clkBuf[16], scBuf[12];
    sb_detail::FormatQuarter(g_sb.quarter, qBuf, sizeof(qBuf));
    for (char* c = qBuf; *c; ++c) *c = static_cast<char>(std::toupper(static_cast<unsigned char>(*c)));
    if (!g_sb.hasClock) std::snprintf(clkBuf, sizeof(clkBuf), "0:00");
    else if (g_sb.clockSec < 60) std::snprintf(clkBuf, sizeof(clkBuf), ":%02d", std::max(0, g_sb.clockSec));
    else sb_detail::FormatClock(g_sb.clockSec, clkBuf, sizeof(clkBuf));
    if (g_sb.hasShotClock) std::snprintf(scBuf, sizeof(scBuf), "%d", std::clamp(g_sb.shotClock, 0, 24));
    else std::snprintf(scBuf, sizeof(scBuf), "24");
    const bool scLow = g_sb.hasShotClock && g_sb.shotClock <= 5;
    // +15% larger Sportsnet center clock fonts
    sb_detail::DrawCenteredText(dl, condFont, 33.0f * u, ImVec2(clkL + 47.0f * u, y0 + barH * 0.54f),
                                IM_COL32(236, 240, 246, 248), qBuf);
    const float clkFs = sb_detail::FitFontSize(condFont, 60.0f * u, 30.0f * u, clkBuf, 124.0f * u);
    sb_detail::DrawCenteredText(dl, condFont, clkFs, ImVec2(centerX + 2.0f * u, y0 + barH * 0.50f),
                                IM_COL32(252, 253, 255, 255), clkBuf);
    sb_detail::DrawCenteredText(dl, condFont, 35.0f * u, ImVec2(clkR - 42.0f * u, y0 + barH * 0.54f),
                                scLow ? IM_COL32(248, 84, 84, 255) : IM_COL32(236, 240, 246, 248), scBuf);

    // Team logos inside the frame ends
    const float lSz = barH * 0.92f;
    const ImVec2 aC(x0 + 52.0f * u, y0 + barH * 0.50f);
    const ImVec2 hC(x0 + sbW - 54.0f * u, y0 + barH * 0.50f);
    if (awayLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, awayLogo, aC.x, aC.y, lSz, 1.0f);
    else sb_detail::DrawFallbackCrest(dl, aC, 38.0f * u, g_sb.away.abbrev);
    if (homeLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, homeLogo, hC.x, hC.y, lSz, 1.0f);
    else sb_detail::DrawFallbackCrest(dl, hC, 38.0f * u, g_sb.home.abbrev);

    // Integrate NBC made-basket shot drawer across Sportsnet for consistent broadcast polish
    const float fdDrawerY = fdIsTop ? std::floor(sh - 18.0f * scale) : y0;
    Scorebug_DrawNbcDrawer(dl, sw, now, fdDrawerY, sbW, awayLogo, homeLogo, scale * 0.92f, scale, condFont);
    Scorebug_DrawToast(dl, sw, sh, now);
}

// Broadcast-grade NBA 2K25 Ribbon: symmetric outward-slanted parallelograms, sheen, bevel, 2k27.png & framed ticker
inline void Scorebug_Draw2K25(ImDrawList* dl, float sw, float sh, double now,
                              const CachedTexture& awayLogo, const CachedTexture& homeLogo,
                              ImFont* wideFont, ImFont* condFont) {
    const float scale = std::clamp(sh / 1080.0f, 0.55f, 1.85f);
    const float barH  = 92.0f * scale; // ~61px @ 720p
    const float x0    = 14.0f * scale;
    const float x1    = sw - 14.0f * scale;
    const bool sb25Top = (g_sb.pos == 1 || g_sb.pos == 2 || g_sb.pos == 3);
    const float y0    = sb25Top ? (10.0f * scale) : (sh - 10.0f * scale - barH);
    const float y1    = y0 + barH;
    const float cy    = (y0 + y1) * 0.5f;
    const float slant = 16.0f * scale; // symmetric slant magnitude

    // Dark charcoal full-width ribbon + subtle top metallic sheen gradient
    dl->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x1, y1),
                                IM_COL32(30, 33, 40, 250), IM_COL32(22, 24, 30, 246),
                                IM_COL32(12, 14, 18, 252), IM_COL32(18, 20, 24, 252));
    dl->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x1, y0 + 22.0f * scale),
                                IM_COL32(255, 255, 255, 32), IM_COL32(255, 255, 255, 22),
                                IM_COL32(255, 255, 255, 0), IM_COL32(255, 255, 255, 0));
    dl->AddLine(ImVec2(x0, y0), ImVec2(x1, y0), IM_COL32(226, 232, 240, 128), 1.4f * scale);

    const float bTop   = y0 + 5.0f * scale;
    const float bBot   = y1 - 5.0f * scale;
    const float scW    = 114.0f * scale;
    const float logoSz = barH * 1.24f;

    const ImU32 awayPri  = g_sb.away.primary;
    const ImU32 awayDark = sb_detail::ScaleRgb(awayPri, 0.55f);
    const ImU32 homePri  = g_sb.home.primary;
    const ImU32 homeDark = sb_detail::ScaleRgb(homePri, 0.55f);
    const ImU32 homeSec  = (sb_detail::Luminance(g_sb.home.secondary) > 0.35f) ? g_sb.home.secondary : homePri;
    const ImU32 leadCol  = (g_sb.away.score > g_sb.home.score) ? awayPri
                         : (g_sb.home.score > g_sb.away.score) ? homePri
                                                               : IM_COL32(148, 163, 184, 220);

    const double bElapsed = now - g_sb.burstStart;
    const bool   bLive    = bElapsed >= 0.0 && bElapsed < g_sb.burstDur;
    const float  bEnd     = static_cast<float>(g_sb.burstDur * 30.0);
    const float  aFrame   = (bLive && g_sb.burstSide == 1) ? static_cast<float>(bElapsed * 30.0) : -1.0f;
    const float  hFrame   = (bLive && g_sb.burstSide == 2) ? static_cast<float>(bElapsed * 30.0) : -1.0f;

    char aAb[12], hAb[12], qBuf[12], clkBuf[16], scBuf[12];
    sb_detail::UpperCopy(aAb, sizeof(aAb), g_sb.away.abbrev);
    sb_detail::UpperCopy(hAb, sizeof(hAb), g_sb.home.abbrev);
    sb_detail::FormatQuarter(g_sb.quarter, qBuf, sizeof(qBuf));
    if (g_sb.hasClock) sb_detail::FormatClock(g_sb.clockSec, clkBuf, sizeof(clkBuf));
    else std::snprintf(clkBuf, sizeof(clkBuf), "0:00");
    if (g_sb.hasShotClock) std::snprintf(scBuf, sizeof(scBuf), "%d", std::clamp(g_sb.shotClock, 0, 24));
    else std::snprintf(scBuf, sizeof(scBuf), "24");

    float curX = x0;
    // Away symmetric slanted parallelogram (\ slant on outer & inner cut)
    const float aW = 200.0f * scale;
    const ImVec2 aQ0(curX + slant * 0.5f, y0);
    const ImVec2 aQ1(curX + aW, y0);
    const ImVec2 aQ2(curX + aW - slant, y1);
    const ImVec2 aQ3(curX, y1);
    dl->AddQuadFilled(aQ0, aQ1, aQ2, aQ3, awayDark);
    dl->AddRectFilledMultiColor(ImVec2(curX + slant * 0.5f, y0), ImVec2(curX + aW - slant, y1),
                                awayPri, sb_detail::ScaleRgb(awayPri, 0.85f), awayDark, awayDark);
    if (aFrame >= 0.0f) sb_detail::DrawScoreSweep(dl, curX, curX + aW, y0, y1, curX, aW, awayPri, aFrame, bEnd);
    dl->AddLine(aQ1, aQ2, IM_COL32(255, 255, 255, 165), 1.4f * scale);
    // 7 timeout micro-ticks along bottom edge of away slash
    for (int i = 0; i < 7; ++i) {
        const float tx = curX + 16.0f * scale + i * 22.0f * scale;
        dl->AddRectFilled(ImVec2(tx, y1 - 6.0f * scale), ImVec2(tx + 17.0f * scale, y1 - 2.0f * scale),
                          (i < g_sb.away.timeoutsLeft) ? IM_COL32(250, 252, 255, 245) : IM_COL32(255, 255, 255, 50));
    }
    if (awayLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, awayLogo, curX + 58.0f * scale, cy - 5.0f * scale, logoSz, 1.0f);
    else sb_detail::DrawFallbackCrest(dl, ImVec2(curX + 58.0f * scale, cy - 5.0f * scale), 38.0f * scale, g_sb.away.abbrev);
    sb_detail::DrawCenteredText(dl, condFont, 48.0f * scale, ImVec2(curX + 146.0f * scale, cy - 3.0f * scale), IM_COL32(252, 253, 255, 255), aAb);
    if (g_sb.away.fouls >= 5) {
        dl->AddRectFilled(ImVec2(curX + 116.0f * scale, y1 - 22.0f * scale), ImVec2(curX + 176.0f * scale, y1 - 8.0f * scale), IM_COL32(234, 179, 8, 255), 3.0f * scale);
        sb_detail::DrawCenteredText(dl, condFont, 12.0f * scale, ImVec2(curX + 146.0f * scale, y1 - 15.0f * scale), IM_COL32(16, 18, 24, 255), "BONUS");
    }
    curX += aW + 4.0f * scale;

    // Away bevelled tall crisp white score box + rolling digit transition
    const float aBoxX = curX;
    dl->AddRectFilledMultiColor(ImVec2(aBoxX, bTop), ImVec2(aBoxX + scW, bBot),
                                IM_COL32(252, 253, 255, 255), IM_COL32(252, 253, 255, 255),
                                IM_COL32(220, 224, 232, 255), IM_COL32(220, 224, 232, 255));
    dl->AddRect(ImVec2(aBoxX, bTop), ImVec2(aBoxX + scW, bBot), IM_COL32(18, 22, 28, 225), 3.0f * scale, 0, 1.4f * scale);
    sb_detail::DrawScoreTransition(dl, condFont, aBoxX, bTop, scW, bBot - bTop,
                                   g_sb.away.score, IM_COL32(14, 16, 22, 255), g_sb.burstPts, g_sb.burstOldScore, aFrame, scale * 1.46f);
    curX += scW + 8.0f * scale;

    // Home bevelled tall crisp white score box + rolling digit transition
    const float hBoxX = curX;
    dl->AddRectFilledMultiColor(ImVec2(hBoxX, bTop), ImVec2(hBoxX + scW, bBot),
                                IM_COL32(252, 253, 255, 255), IM_COL32(252, 253, 255, 255),
                                IM_COL32(220, 224, 232, 255), IM_COL32(220, 224, 232, 255));
    dl->AddRect(ImVec2(hBoxX, bTop), ImVec2(hBoxX + scW, bBot), IM_COL32(18, 22, 28, 225), 3.0f * scale, 0, 1.4f * scale);
    sb_detail::DrawScoreTransition(dl, condFont, hBoxX, bTop, scW, bBot - bTop,
                                   g_sb.home.score, IM_COL32(14, 16, 22, 255), g_sb.burstPts, g_sb.burstOldScore, hFrame, scale * 1.46f);
    if (g_sb.burstPts == 3) {
        sb_detail::DrawThreeHand(dl, condFont, aBoxX + scW * 0.5f, y1, barH, awayPri, g_sb.away.secondary, false, aFrame);
        sb_detail::DrawThreeHand(dl, condFont, hBoxX + scW * 0.5f, y1, barH, homePri, g_sb.home.secondary, true, hFrame);
    }
    curX += scW + 4.0f * scale;

    // Home symmetric outward-slanted parallelogram (/ slant mirroring left wing!)
    const float hW = 200.0f * scale;
    const ImVec2 hQ0(curX, y0);
    const ImVec2 hQ1(curX + hW - slant * 0.5f, y0);
    const ImVec2 hQ2(curX + hW, y1);
    const ImVec2 hQ3(curX + slant, y1);
    dl->AddQuadFilled(hQ0, hQ1, hQ2, hQ3, homeDark);
    dl->AddRectFilledMultiColor(ImVec2(curX + slant, y0), ImVec2(curX + hW - slant * 0.5f, y1),
                                sb_detail::ScaleRgb(homePri, 0.85f), homePri, homeDark, homeDark);
    if (hFrame >= 0.0f) sb_detail::DrawScoreSweep(dl, curX, curX + hW, y0, y1, curX + hW, hW, homePri, hFrame, bEnd);
    dl->AddLine(hQ0, hQ3, IM_COL32(255, 255, 255, 165), 1.4f * scale);
    for (int i = 0; i < 7; ++i) {
        const float tx = curX + 26.0f * scale + i * 22.0f * scale;
        dl->AddRectFilled(ImVec2(tx, y1 - 6.0f * scale), ImVec2(tx + 17.0f * scale, y1 - 2.0f * scale),
                          (i < g_sb.home.timeoutsLeft) ? IM_COL32(250, 252, 255, 245) : IM_COL32(255, 255, 255, 50));
    }
    sb_detail::DrawCenteredText(dl, condFont, 48.0f * scale, ImVec2(curX + 54.0f * scale, cy - 3.0f * scale), IM_COL32(252, 253, 255, 255), hAb);
    if (g_sb.home.fouls >= 5) {
        dl->AddRectFilled(ImVec2(curX + 24.0f * scale, y1 - 22.0f * scale), ImVec2(curX + 84.0f * scale, y1 - 8.0f * scale), IM_COL32(234, 179, 8, 255), 3.0f * scale);
        sb_detail::DrawCenteredText(dl, condFont, 12.0f * scale, ImVec2(curX + 54.0f * scale, y1 - 15.0f * scale), IM_COL32(16, 18, 24, 255), "BONUS");
    }
    if (homeLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, homeLogo, curX + 146.0f * scale, cy - 5.0f * scale, logoSz, 1.0f);
    else sb_detail::DrawFallbackCrest(dl, ImVec2(curX + 146.0f * scale, cy - 5.0f * scale), 38.0f * scale, g_sb.home.abbrev);
    curX += hW + 14.0f * scale;

    // Clock cluster: 1ST  [0:28]  19 (2-stage amber/red shot clock warning!)
    sb_detail::DrawCenteredText(dl, condFont, 38.0f * scale, ImVec2(curX + 30.0f * scale, cy), IM_COL32(244, 247, 252, 255), qBuf);
    curX += 68.0f * scale;
    const float cBoxW = 126.0f * scale;
    dl->AddRectFilledMultiColor(ImVec2(curX, bTop + 2.0f * scale), ImVec2(curX + cBoxW, bBot - 2.0f * scale),
                                IM_COL32(252, 253, 255, 255), IM_COL32(252, 253, 255, 255),
                                IM_COL32(220, 224, 232, 255), IM_COL32(220, 224, 232, 255));
    dl->AddRect(ImVec2(curX, bTop + 2.0f * scale), ImVec2(curX + cBoxW, bBot - 2.0f * scale), IM_COL32(18, 22, 28, 225), 3.0f * scale, 0, 1.4f * scale);
    sb_detail::DrawCenteredText(dl, condFont, 48.0f * scale, ImVec2(curX + cBoxW * 0.5f, cy), IM_COL32(14, 16, 22, 255), clkBuf);
    curX += cBoxW + 12.0f * scale;
    const bool scCrit = g_sb.hasShotClock && g_sb.shotClock <= 5;
    const bool scWarn = g_sb.hasShotClock && g_sb.shotClock <= 7 && !scCrit;
    const float scBoxW = 64.0f * scale;
    const ImU32 scBg = scCrit ? IM_COL32(220, 38, 38, 255)
                     : scWarn ? IM_COL32(217, 119, 6, 255)
                              : IM_COL32(52, 56, 66, 235);
    dl->AddRectFilled(ImVec2(curX, bTop + 4.0f * scale), ImVec2(curX + scBoxW, bBot - 4.0f * scale), scBg, 3.0f * scale);
    sb_detail::DrawCenteredText(dl, condFont, 40.0f * scale, ImVec2(curX + scBoxW * 0.5f, cy),
                                (scCrit || scWarn) ? IM_COL32(255, 255, 255, 255) : IM_COL32(246, 200, 42, 255), scBuf);
    curX += scBoxW + 16.0f * scale;

    // 2px angled chrome divider slash before ticker card
    dl->AddLine(ImVec2(curX + 10.0f * scale, y0 + 6.0f * scale), ImVec2(curX, y1 - 6.0f * scale),
                IM_COL32(226, 232, 240, 210), 2.2f * scale);
    curX += 20.0f * scale;

    // Far-right anchor: [nba.png] NBA TIP-OFF in tall Barlow Condensed (exact NBC footer font & tallness)
    static bool s_2k25NbaLoaded = false;
    static CachedTexture s_2k25NbaTex{};
    if (!s_2k25NbaLoaded) {
        s_2k25NbaLoaded = true;
        s_2k25NbaTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "nba_logo");
        if (s_2k25NbaTex.id == 0) s_2k25NbaTex = Wipe_GetTexture(kPortraitDir, kPortraitDirAlt, "nba", "nba_root");
    }
    const char* tipLbl = "NBA TIP-OFF";
    const float tipFs = sb_detail::FitFontSize(condFont, barH * 0.66f, 28.0f * scale, tipLbl, 240.0f * scale);
    const ImVec2 tipSz = condFont->CalcTextSizeA(tipFs, FLT_MAX, 0.0f, tipLbl);
    const float nbaH = barH * 0.68f;
    const float nbaW = (s_2k25NbaTex.id != 0 && s_2k25NbaTex.h > 0)
                       ? nbaH * (static_cast<float>(s_2k25NbaTex.w) / static_cast<float>(s_2k25NbaTex.h))
                       : 0.0f;
    const float nbaGap = (nbaW > 0.0f) ? 8.0f * scale : 0.0f;
    const float lockW = nbaW + nbaGap + tipSz.x + 12.0f * scale;
    const float lockX0 = x1 - lockW - 10.0f * scale;
    dl->AddLine(ImVec2(lockX0 - 8.0f * scale, y0 + 8.0f * scale), ImVec2(lockX0 - 18.0f * scale, y1 - 8.0f * scale),
                IM_COL32(226, 232, 240, 140), 1.6f * scale);

    float tx = lockX0 + 4.0f * scale;
    if (s_2k25NbaTex.id != 0 && nbaW > 0.0f) {
        dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(s_2k25NbaTex.id)),
                     ImVec2(tx, cy - nbaH * 0.5f), ImVec2(tx + nbaW, cy + nbaH * 0.5f),
                     ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 255));
        tx += nbaW + nbaGap;
    }
    const float tipY = cy - tipSz.y * 0.50f;
    dl->AddText(condFont, tipFs, ImVec2(tx + 1.0f * scale, tipY), IM_COL32(246, 248, 252, 255), tipLbl);
    dl->AddText(condFont, tipFs, ImVec2(tx, tipY), IM_COL32(246, 248, 252, 255), tipLbl);

    // Framed dark inset inline ticker pill (clears SET PICK button cleanly!)
    const float tkX0 = curX;
    const float tkX1 = lockX0 - 28.0f * scale;
    if (tkX1 > tkX0 + 110.0f * scale) {
        dl->AddRectFilled(ImVec2(tkX0, bTop + 4.0f * scale), ImVec2(tkX1, bBot - 4.0f * scale), IM_COL32(12, 15, 20, 220), 5.0f * scale);
        dl->AddRectFilled(ImVec2(tkX0, bTop + 4.0f * scale), ImVec2(tkX0 + 4.0f * scale, bBot - 4.0f * scale), leadCol, 2.0f * scale, ImDrawFlags_RoundCornersLeft);
        // Leading-team 2px bottom accent bar under ticker
        dl->AddRectFilled(ImVec2(tkX0 + 2.0f * scale, bBot - 6.0f * scale), ImVec2(tkX1 - 2.0f * scale, bBot - 4.0f * scale), leadCol);

        dl->PushClipRect(ImVec2(tkX0 + 8.0f * scale, y0 - 8.0f * scale), ImVec2(tkX1 - 8.0f * scale, y1), true);
        bool drewInline = false;

        if (g_sb.drawerMode != SB_DRAWER_NONE) {
            const double dElapsed = now - g_sb.drawerStart;
            if (dElapsed < 0.0 || dElapsed >= g_sb.drawerDur) {
                sb_detail::AdvanceSubQueueIfNeeded(now);
            } else {
                drewInline = true;
                float alpha = 1.0f;
                if (dElapsed < 0.22) alpha = sb_detail::EaseOutCubic(static_cast<float>(dElapsed / 0.22));
                else if (dElapsed > g_sb.drawerDur - 0.22) alpha = 1.0f - sb_detail::EaseInCubic(static_cast<float>((dElapsed - (g_sb.drawerDur - 0.22)) / 0.22));

                if (g_sb.drawerMode == SB_DRAWER_SUB) {
                    float tx = tkX0 + 12.0f * scale;
                    const float pSz = barH - 22.0f * scale;
                    const float py0 = cy - pSz * 0.5f;
                    for (int r = 0; r < 2; ++r) {
                        const bool isIn = (r == 0);
                        const SbPlayerSlot& p = isIn ? g_sb.subIn : g_sb.subOut;
                        const ImU32 bCol = isIn ? IM_COL32(46, 174, 82, 255) : IM_COL32(218, 46, 56, 255);
                        const float bw = isIn ? 40.0f * scale : 52.0f * scale;
                        const float bh = 26.0f * scale;
                        dl->AddRectFilled(ImVec2(tx, cy - bh * 0.5f), ImVec2(tx + bw, cy + bh * 0.5f),
                                          sb_detail::WithAlpha(bCol, alpha), 4.0f * scale);
                        sb_detail::DrawCenteredText(dl, condFont, 19.0f * scale, ImVec2(tx + bw * 0.5f, cy),
                                                    sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), alpha), isIn ? "IN" : "OUT");
                        tx += bw + 8.0f * scale;
                        sb_detail::DrawPortrait(dl, p, ImVec2(tx, py0), ImVec2(tx + pSz, py0 + pSz), 4.0f * scale,
                                                IM_COL32(255, 255, 255, 0), false, alpha);
                        tx += pSz + 8.0f * scale;
                        char nm[40], nmUp[40];
                        if (p.lastName[0]) std::snprintf(nm, sizeof(nm), "#%d %s", p.jersey, p.lastName);
                        else std::snprintf(nm, sizeof(nm), "PLAYER");
                        sb_detail::UpperCopy(nmUp, sizeof(nmUp), nm);
                        const float nFs = 29.0f * scale;
                        dl->AddText(condFont, nFs, ImVec2(tx, cy - nFs * 0.5f),
                                    sb_detail::WithAlpha(IM_COL32(252, 253, 255, 255), alpha), nmUp);
                        tx += condFont->CalcTextSizeA(nFs, FLT_MAX, 0.0f, nmUp).x;
                        if (isIn) {
                            sb_detail::DrawDotSep(dl, ImVec2(tx + 12.0f * scale, cy), 3.2f * scale,
                                                  sb_detail::WithAlpha(IM_COL32(244, 247, 252, 245), alpha));
                            tx += 24.0f * scale;
                        }
                    }
                } else {
                    const char* tag = (g_sb.drawerMode == SB_DRAWER_INSIGHT) ? (g_sb.insTag[0] ? g_sb.insTag : "INFO") : "STAT";
                    const float tx = tkX0 + 12.0f * scale;
                    const float bw = 62.0f * scale, bh = 28.0f * scale;
                    dl->AddRectFilled(ImVec2(tx, cy - bh * 0.5f), ImVec2(tx + bw, cy + bh * 0.5f),
                                      sb_detail::WithAlpha(g_sb.insAccent, alpha), 4.0f * scale);
                    sb_detail::DrawCenteredText(dl, condFont, 20.0f * scale, ImVec2(tx + bw * 0.5f, cy),
                                                sb_detail::WithAlpha(IM_COL32(16, 18, 24, 255), alpha), tag);
                    char msg[140];
                    if (g_sb.drawerMode == SB_DRAWER_INSIGHT && g_sb.insLine1[0]) {
                        if (g_sb.insLine2[0]) std::snprintf(msg, sizeof(msg), "%s  -  %s", g_sb.insLine1, g_sb.insLine2);
                        else std::snprintf(msg, sizeof(msg), "%s", g_sb.insLine1);
                    } else {
                        std::snprintf(msg, sizeof(msg), "%s", g_sb.bioPlayer.lastName);
                    }
                    const float mFs = sb_detail::FitFontSize(condFont, 28.0f * scale, 16.0f * scale, msg, (tkX1 - 14.0f * scale) - (tx + bw + 12.0f * scale));
                    dl->AddText(condFont, mFs, ImVec2(tx + bw + 12.0f * scale, cy - mFs * 0.5f),
                                sb_detail::WithAlpha(IM_COL32(252, 253, 255, 255), alpha), msg);
                }
            }
        }

        if (!drewInline && g_sb.toastActive) {
            const double tElapsed = now - g_sb.toastStart;
            if (tElapsed >= 0.0 && tElapsed < g_sb.toastDur) {
                drewInline = true;
                const float tx = tkX0 + 12.0f * scale;
                const float bw = 58.0f * scale, bh = 28.0f * scale;
                dl->AddRectFilled(ImVec2(tx, cy - bh * 0.5f), ImVec2(tx + bw, cy + bh * 0.5f),
                                  g_sb.toastIsFoul ? IM_COL32(218, 46, 56, 255) : IM_COL32(245, 197, 24, 255), 4.0f * scale);
                sb_detail::DrawCenteredText(dl, condFont, 20.0f * scale, ImVec2(tx + bw * 0.5f, cy),
                                            g_sb.toastIsFoul ? IM_COL32(255, 255, 255, 255) : IM_COL32(16, 18, 24, 255),
                                            g_sb.toastBadge[0] ? g_sb.toastBadge : "INFO");
                const float mFs = sb_detail::FitFontSize(condFont, 28.0f * scale, 16.0f * scale, g_sb.toastLabel, (tkX1 - 14.0f * scale) - (tx + bw + 12.0f * scale));
                dl->AddText(condFont, mFs, ImVec2(tx + bw + 12.0f * scale, cy - mFs * 0.5f), IM_COL32(252, 253, 255, 255), g_sb.toastLabel);
            }
        }
        if (!drewInline && g_assoc.valid && g_assoc.footerBanner[0]) {
            char aRec[20] = {}, hRec[20] = {};
            if (g_assoc.away.l10W >= 0 && g_assoc.away.l10L >= 0) std::snprintf(aRec, sizeof(aRec), "%d-%d", g_assoc.away.l10W, g_assoc.away.l10L);
            if (g_assoc.home.l10W >= 0 && g_assoc.home.l10L >= 0) std::snprintf(hRec, sizeof(hRec), "%d-%d", g_assoc.home.l10W, g_assoc.home.l10L);
            const float recFs = 26.0f * scale;
            const float sideW = (aRec[0] || hRec[0]) ? 78.0f * scale : 0.0f;
            if (aRec[0]) {
                sb_detail::DrawCenteredText(dl, condFont, recFs, ImVec2(tkX0 + sideW * 0.5f + 6.0f * scale, cy),
                                            IM_COL32(250, 204, 21, 255), aRec);
            }
            if (hRec[0]) {
                sb_detail::DrawCenteredText(dl, condFont, recFs, ImVec2(tkX1 - sideW * 0.5f - 6.0f * scale, cy),
                                            IM_COL32(250, 204, 21, 255), hRec);
            }
            const float midAvail = (tkX1 - tkX0) - sideW * 2.0f - 24.0f * scale;
            const float aFs = sb_detail::FitFontSize(condFont, 28.0f * scale, 16.0f * scale, g_assoc.footerBanner, std::max(80.0f * scale, midAvail));
            sb_detail::DrawCenteredText(dl, condFont, aFs, ImVec2((tkX0 + tkX1) * 0.5f, cy),
                                        IM_COL32(246, 248, 252, 255), g_assoc.footerBanner);
        }
        dl->PopClipRect();
    }
    (void)homeSec;
}


// =============================================================================
// NBC V2 (SB_STYLE_NBC_V2 = 4) — Flat 2D ImGui, zero blur, zero FBOs
// 4-row stacked broadcast scorebug + team-side flyouts (Away=Left, Home=Right)
// =============================================================================
inline ImU32 NbcV2_ScaleColor(ImU32 col, float k, int alpha = -1) {
    const int r = std::clamp(static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * k), 0, 255);
    const int g = std::clamp(static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * k), 0, 255);
    const int b = std::clamp(static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * k), 0, 255);
    const int a = (alpha >= 0) ? alpha : static_cast<int>((col >> IM_COL32_A_SHIFT) & 0xFF);
    return IM_COL32(r, g, b, a);
}

inline ImU32 NbcV2_PickTextAccent(const char* abbr, ImU32 pri) {
    char a[8]{};
    if (abbr) {
        for (int i = 0; i < 4 && abbr[i]; ++i) {
            a[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(abbr[i])));
        }
    }
    if (std::strcmp(a, "LAL") == 0 || std::strcmp(a, "GSW") == 0 || std::strcmp(a, "GS") == 0 ||
        std::strcmp(a, "DEN") == 0 || std::strcmp(a, "IND") == 0 || std::strcmp(a, "UTA") == 0 ||
        std::strcmp(a, "ATL") == 0 || std::strcmp(a, "NYK") == 0 || std::strcmp(a, "NY") == 0 ||
        std::strcmp(a, "CLE") == 0 || std::strcmp(a, "PHX") == 0) {
        return IM_COL32(252, 211, 77, 255);
    }
    if (std::strcmp(a, "MIN") == 0) return IM_COL32(163, 230, 53, 255);
    const int r = (pri >> IM_COL32_R_SHIFT) & 0xFF;
    const int g = (pri >> IM_COL32_G_SHIFT) & 0xFF;
    const int b = (pri >> IM_COL32_B_SHIFT) & 0xFF;
    const float luma = 0.299f * r + 0.587f * g + 0.114f * b;
    return (luma > 168.0f) ? IM_COL32(18, 22, 30, 255) : IM_COL32(248, 250, 252, 255);
}

inline int NbcV2_ColorDistSq(ImU32 a, ImU32 b) {
    const int dr = static_cast<int>((a >> IM_COL32_R_SHIFT) & 0xFF) - static_cast<int>((b >> IM_COL32_R_SHIFT) & 0xFF);
    const int dg = static_cast<int>((a >> IM_COL32_G_SHIFT) & 0xFF) - static_cast<int>((b >> IM_COL32_G_SHIFT) & 0xFF);
    const int db = static_cast<int>((a >> IM_COL32_B_SHIFT) & 0xFF) - static_cast<int>((b >> IM_COL32_B_SHIFT) & 0xFF);
    return dr * dr + dg * dg + db * db;
}

inline void NbcV2_QuarterOrdinal(int q, char* out, size_t outSz) {
    if (q <= 1) std::snprintf(out, outSz, "1ST");
    else if (q == 2) std::snprintf(out, outSz, "2ND");
    else if (q == 3) std::snprintf(out, outSz, "3RD");
    else if (q == 4) std::snprintf(out, outSz, "4TH");
    else if (q == 5) std::snprintf(out, outSz, "OT");
    else std::snprintf(out, outSz, "%dOT", q - 4);
}

inline void NbcV2_DrawCenteredText(ImDrawList* dl, ImFont* f, float cx, float cy,
                                   float size, ImU32 col, const char* txt) {
    if (!txt || !txt[0]) return;
    ImFont* font = f ? f : ImGui::GetFont();
    const ImVec2 ts = font->CalcTextSizeA(size, 10000.0f, 0.0f, txt);
    dl->AddText(font, size, ImVec2(cx - ts.x * 0.5f, cy - ts.y * 0.5f), col, txt);
}

inline void NbcV2_DrawFit(ImDrawList* dl, ImFont* f, float cx, float cy, float size,
                          float maxW, ImU32 col, const char* txt) {
    ImFont* font = f ? f : ImGui::GetFont();
    NbcV2_DrawCenteredText(dl, font, cx, cy, sb_detail::FitFontSize(font, size, size * 0.5f, txt, maxW), col, txt);
}

inline void NbcV2_DrawTeamPanel(ImDrawList* dl, float x0, float y0, float w, float teamH, float foulH,
                                const SbTeamInfo& tm, ImU32 pri, ImU32 accent, float scale,
                                ImFont* wideF, ImFont* condF, bool isLeft,
                                int burstPts = 0, int burstOldScore = 0, float burstFrame = -1.0f) {
    const float x1 = x0 + w;
    const float yTeamBot = y0 + teamH;
    const float yFoulBot = yTeamBot + foulH;

    // One continuous team block: gloss on top, darkens into the fouls area (no hard band)
    const float yMid = y0 + teamH * 0.72f;
    dl->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x1, yMid),
                                NbcV2_ScaleColor(pri, 1.20f), NbcV2_ScaleColor(pri, 1.20f),
                                NbcV2_ScaleColor(pri, 0.95f), NbcV2_ScaleColor(pri, 0.95f));
    dl->AddRectFilledMultiColor(ImVec2(x0, yMid), ImVec2(x1, yFoulBot),
                                NbcV2_ScaleColor(pri, 0.95f), NbcV2_ScaleColor(pri, 0.95f),
                                NbcV2_ScaleColor(pri, 0.48f), NbcV2_ScaleColor(pri, 0.48f));
    dl->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x1, y0 + 24.0f * scale),
                                IM_COL32(255, 255, 255, 40), IM_COL32(255, 255, 255, 40),
                                IM_COL32(255, 255, 255, 0), IM_COL32(255, 255, 255, 0));

    char ab[12]{};
    std::snprintf(ab, sizeof(ab), "%s", tm.abbrev[0] ? tm.abbrev : (isLeft ? "AWY" : "HME"));
    for (int i = 0; ab[i]; ++i) ab[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(ab[i])));
    const float cx = x0 + w * 0.5f;
    const float maxW = w - 12.0f * scale;
    const ImU32 shade = IM_COL32(0, 0, 0, 90);
    NbcV2_DrawFit(dl, wideF ? wideF : condF, cx, y0 + 18.0f * scale, 31.0f * scale, maxW, accent, ab);

    // Scoring flash sheen + clipped vertical score roll (0..22f at 30 fps)
    if (burstFrame >= 0.0f && burstFrame < 20.0f) {
        const float ft = 1.0f - (burstFrame / 20.0f);
        const int fa = static_cast<int>((burstPts == 3 ? 110.0f : 82.0f) * ft * ft);
        const ImU32 flashCol = (burstPts == 3)
            ? IM_COL32(255, 222, 105, fa)
            : IM_COL32(255, 255, 255, fa);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, yFoulBot), flashCol);
    }

    char sc[16];
    const float scBaseY = y0 + 58.0f * scale;
    const float scClipTop = y0 + 30.0f * scale;
    const float scClipBot = y0 + 83.0f * scale;
    ImFont* scFont = wideF ? wideF : condF;
    if (burstFrame >= 0.0f && burstFrame < 22.0f) {
        dl->PushClipRect(ImVec2(x0, scClipTop), ImVec2(x1, scClipBot), true);
        if (burstFrame < 10.0f) {
            const float u = sb_detail::EaseInCubic(burstFrame / 10.0f);
            const float dy = -u * 54.0f * scale;
            const int a = static_cast<int>(255.0f * (1.0f - u));
            std::snprintf(sc, sizeof(sc), "%d", std::max(0, burstOldScore));
            NbcV2_DrawFit(dl, scFont, cx + 1.5f * scale, scBaseY + 2.0f * scale + dy, 66.0f * scale, maxW,
                          sb_detail::WithAlpha(shade, 1.0f - u), sc);
            NbcV2_DrawFit(dl, scFont, cx, scBaseY + dy, 66.0f * scale, maxW,
                          (accent & 0x00FFFFFFu) | (static_cast<ImU32>(a) << 24), sc);
        } else {
            const float u = sb_detail::EaseOutCubic((burstFrame - 10.0f) / 12.0f);
            const float dy = (1.0f - u) * 54.0f * scale;
            const int a = static_cast<int>(255.0f * u);
            std::snprintf(sc, sizeof(sc), "%d", std::max(0, tm.score));
            NbcV2_DrawFit(dl, scFont, cx + 1.5f * scale, scBaseY + 2.0f * scale + dy, 66.0f * scale, maxW,
                          sb_detail::WithAlpha(shade, u), sc);
            NbcV2_DrawFit(dl, scFont, cx, scBaseY + dy, 66.0f * scale, maxW,
                          (accent & 0x00FFFFFFu) | (static_cast<ImU32>(a) << 24), sc);
        }
        dl->PopClipRect();
    } else {
        std::snprintf(sc, sizeof(sc), "%d", std::max(0, tm.score));
        NbcV2_DrawFit(dl, scFont, cx + 1.5f * scale, scBaseY + 2.0f * scale, 66.0f * scale, maxW, shade, sc);
        NbcV2_DrawFit(dl, scFont, cx, scBaseY, 66.0f * scale, maxW, accent, sc);
    }

    // Small +1 / +2 / +3 pop badge on outer corner of scoring team panel
    if (burstPts >= 1 && burstPts <= 3 && burstFrame >= 0.0f && burstFrame < 36.0f) {
        const float fade = (burstFrame < 6.0f)
            ? (burstFrame / 6.0f)
            : (burstFrame > 24.0f ? (1.0f - (burstFrame - 24.0f) / 12.0f) : 1.0f);
        const float lift = (burstFrame < 8.0f) ? (1.0f - sb_detail::EaseOutCubic(burstFrame / 8.0f)) * 6.0f * scale : 0.0f;
        const float bw = 34.0f * scale, bh = 20.0f * scale;
        const float bx0 = isLeft ? (x0 + 5.0f * scale) : (x1 - 5.0f * scale - bw);
        const float by0 = y0 + 5.0f * scale + lift;
        const ImU32 bg = (burstPts == 3)
            ? IM_COL32(234, 179, 8, static_cast<int>(240.0f * fade))
            : IM_COL32(15, 23, 42, static_cast<int>(225.0f * fade));
        const ImU32 fg = (burstPts == 3)
            ? IM_COL32(15, 20, 28, static_cast<int>(255.0f * fade))
            : IM_COL32(248, 250, 252, static_cast<int>(255.0f * fade));
        char pb[8];
        std::snprintf(pb, sizeof(pb), "+%d", burstPts);
        dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + bw, by0 + bh), bg, 3.0f * scale);
        NbcV2_DrawCenteredText(dl, condF ? condF : scFont, bx0 + bw * 0.5f, by0 + bh * 0.5f,
                               16.0f * scale, fg, pb);
    }

    // 7-segment timeout dashes right under the score
    const int toLeft = std::clamp(tm.timeoutsLeft, 0, 7);
    const float padX = 8.0f * scale;
    const float gap = 3.0f * scale;
    const float dashW = (w - padX * 2.0f - gap * 6.0f) / 7.0f;
    const float dashH = 3.4f * scale;
    const float dashY = y0 + 86.0f * scale;
    for (int i = 0; i < 7; ++i) {
        const float dx = x0 + padX + i * (dashW + gap);
        const ImU32 dc = (i < toLeft) ? accent : IM_COL32(0, 0, 0, 95);
        dl->AddRectFilled(ImVec2(dx, dashY), ImVec2(dx + dashW, dashY + dashH), dc, 1.0f * scale);
    }

    char fb[24];
    std::snprintf(fb, sizeof(fb), "FOULS: %d", std::max(0, tm.fouls));
    NbcV2_DrawFit(dl, wideF ? wideF : condF, cx, yTeamBot + foulH * 0.5f - 1.0f * scale,
                  19.0f * scale, maxW, IM_COL32(248, 250, 252, 255), fb);
}

inline void NbcV2_DrawSideFlyout(ImDrawList* dl, float boxX0, float boxX1, float bandY0, float bandY1,
                                 bool onLeft, ImU32 teamCol, float scale, ImFont* condF, ImFont* wideF,
                                 const char* line1, const char* line2, bool isStatGrid,
                                 const char* colHdr[3], const char* colVal[3], float alpha = 1.0f) {
    if (!line1 || !line1[0] || alpha <= 0.01f) return;
    const float a = std::clamp(alpha, 0.0f, 1.0f);
    ImFont* fC = condF ? condF : ImGui::GetFont();
    ImFont* fW = wideF ? wideF : fC;
    const float bandMidY = (bandY0 + bandY1) * 0.5f;
    const float gap = 4.0f * scale;

    if (isStatGrid && colHdr && colVal) {
        const float fw = 186.0f * scale;
        const float fh = 72.0f * scale;
        const float hdrH = 25.0f * scale;
        const float fx0 = onLeft ? (boxX0 - gap - fw) : (boxX1 + gap);
        const float fx1 = fx0 + fw;
        const float fy0 = bandMidY - fh * 0.5f;
        const float fy1 = fy0 + fh;

        dl->AddRectFilled(ImVec2(fx0, fy0), ImVec2(fx1, fy0 + hdrH), sb_detail::WithAlpha(NbcV2_ScaleColor(teamCol, 0.85f), a));
        dl->AddRectFilled(ImVec2(fx0, fy0 + hdrH), ImVec2(fx1, fy1), sb_detail::WithAlpha(IM_COL32(14, 18, 26, 242), a));
        dl->AddRect(ImVec2(fx0, fy0), ImVec2(fx1, fy1), sb_detail::WithAlpha(NbcV2_ScaleColor(teamCol, 1.18f), a), 0.0f, 0, 1.2f * scale);
        NbcV2_DrawFit(dl, fC, fx0 + fw * 0.5f, fy0 + hdrH * 0.5f, 16.0f * scale, fw - 10.0f * scale,
                      sb_detail::WithAlpha(IM_COL32(248, 250, 252, 255), a), line1);
        const float cw = fw / 3.0f;
        for (int i = 0; i < 3; ++i) {
            const float cx = fx0 + cw * (i + 0.5f);
            NbcV2_DrawCenteredText(dl, fC, cx, fy0 + hdrH + 13.0f * scale, 13.0f * scale,
                                   sb_detail::WithAlpha(IM_COL32(180, 194, 214, 255), a), colHdr[i]);
            NbcV2_DrawCenteredText(dl, fW, cx, fy0 + hdrH + 32.0f * scale, 21.0f * scale,
                                   sb_detail::WithAlpha(IM_COL32(252, 252, 255, 255), a), colVal[i]);
        }
        return;
    }

    const bool hasSub = (line2 && line2[0]);
    const float t1Sz = (hasSub ? 15.0f : 18.0f) * scale;
    const float t2Sz = 25.0f * scale;
    const float w1 = fC->CalcTextSizeA(t1Sz, 10000.0f, 0.0f, line1).x;
    const float w2 = hasSub ? fW->CalcTextSizeA(t2Sz, 10000.0f, 0.0f, line2).x : 0.0f;
    const float fw = std::clamp(std::max(w1, w2) + 22.0f * scale, 108.0f * scale, 210.0f * scale);
    const float fh = hasSub ? 56.0f * scale : 36.0f * scale;
    const float fx0 = onLeft ? (boxX0 - gap - fw) : (boxX1 + gap);
    const float fx1 = fx0 + fw;
    const float fy0 = bandMidY - fh * 0.5f;
    const float fy1 = fy0 + fh;
    const float maxW = fw - 12.0f * scale;
    const ImU32 white = sb_detail::WithAlpha(IM_COL32(252, 252, 255, 255), a);

    dl->AddRectFilledMultiColor(ImVec2(fx0, fy0), ImVec2(fx1, fy1),
                                sb_detail::WithAlpha(NbcV2_ScaleColor(teamCol, 0.90f), a),
                                sb_detail::WithAlpha(NbcV2_ScaleColor(teamCol, 0.90f), a),
                                sb_detail::WithAlpha(NbcV2_ScaleColor(teamCol, 0.45f), a),
                                sb_detail::WithAlpha(NbcV2_ScaleColor(teamCol, 0.45f), a));
    if (hasSub) {
        NbcV2_DrawFit(dl, fC, fx0 + fw * 0.5f, fy0 + 14.0f * scale, t1Sz, maxW, white, line1);
        NbcV2_DrawFit(dl, fW, fx0 + fw * 0.5f, fy0 + 39.0f * scale, t2Sz, maxW,
                      sb_detail::WithAlpha(IM_COL32(252, 211, 77, 255), a), line2);
    } else {
        NbcV2_DrawFit(dl, fC, fx0 + fw * 0.5f, fy0 + fh * 0.5f, t1Sz, maxW, white, line1);
    }
    dl->AddRect(ImVec2(fx0, fy0), ImVec2(fx1, fy1), sb_detail::WithAlpha(NbcV2_ScaleColor(teamCol, 1.25f), a), 0.0f, 0, 1.2f * scale);
}

inline void Scorebug_DrawNBCV2(ImDrawList* dl, float sw, float sh, double now,
                               const CachedTexture&, const CachedTexture&,
                               ImFont* wideFont, ImFont* condFont) {
    const float scale  = std::clamp(sh / 1080.0f, 0.58f, 1.85f);
    const float boxW   = 304.0f * scale;
    const float teamW  = boxW * 0.5f;
    const float hdrH   = 36.0f * scale;
    const float teamH  = 94.0f * scale;
    const float foulH  = 24.0f * scale;
    const float clkH   = 42.0f * scale;
    const float totalH = hdrH + teamH + foulH + clkH;

    float x0 = 0.0f, y0 = 0.0f;
    bool v2IsTop = false, v2IsLeft = false, v2IsRight = false;
    Scorebug_ComputeAnchor(sw, sh, boxW, totalH, 24.0f * scale, 20.0f * scale, x0, y0, v2IsTop, v2IsLeft, v2IsRight);
    const float x1     = x0 + boxW;
    const float yTeam  = y0 + hdrH;
    const float yFoul  = yTeam + teamH;
    const float yClk   = yFoul + foulH;
    const float yBot   = yClk + clkH;

    ImU32 awayPri = g_sb.away.primary, awaySec = g_sb.away.secondary;
    ImU32 homePri = g_sb.home.primary, homeSec = g_sb.home.secondary;
    sb_detail::LookupBroadcastPalette(g_sb.away.abbrev, SB_STYLE_FANDUEL, awayPri, awaySec);
    sb_detail::LookupBroadcastPalette(g_sb.home.abbrev, SB_STYLE_FANDUEL, homePri, homeSec);
    const ImU32 awayAcc = NbcV2_PickTextAccent(g_sb.away.abbrev, awayPri);
    const ImU32 homeAcc = NbcV2_PickTextAccent(g_sb.home.abbrev, homePri);

    // Outer crisp dark frame
    const float inset = 6.0f * scale;
    dl->AddRectFilled(ImVec2(x0 + 2.0f * scale, y0 + 4.0f * scale), ImVec2(x1 + 2.0f * scale, yClk + 5.0f * scale),
                      IM_COL32(0, 0, 0, 90), 4.0f * scale);
    dl->AddRectFilled(ImVec2(x0 + inset, yClk), ImVec2(x1 - inset, yBot + 5.0f * scale),
                      IM_COL32(0, 0, 0, 110), 4.0f * scale);
    dl->AddRectFilled(ImVec2(x0 - 1.5f * scale, y0 - 1.5f * scale), ImVec2(x1 + 1.5f * scale, yClk),
                      IM_COL32(8, 10, 14, 235), 3.0f * scale);

    // Row 1: Context Header Bar (REGULAR GAME / PLAYOFFS / NBA FINALS)
    char seriesText[64]{};
    const bool isFinals = g_assoc.valid && g_assoc.isPlayoff && (g_assoc.playoffRound >= 4);
    const bool isPlayoff = g_assoc.valid && g_assoc.isPlayoff && !isFinals;
    if (g_assoc.valid && g_assoc.footerBanner[0]) {
        const char* lastDot = std::strrchr(g_assoc.footerBanner, '\xB7');
        std::snprintf(seriesText, sizeof(seriesText), "%s", lastDot ? (lastDot + 1) : g_assoc.footerBanner);
    }
    const char* sTrim = seriesText;
    while (*sTrim == ' ') sTrim++;

    if (isFinals || isPlayoff) {
        const float splitX = x0 + boxW * 0.44f;
        const float skew = 9.0f * scale;
        const ImU32 leftBg = isFinals ? IM_COL32(28, 24, 14, 255) : IM_COL32(16, 72, 168, 255);
        const ImU32 leftFg = isFinals ? IM_COL32(252, 211, 77, 255) : IM_COL32(252, 252, 255, 255);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, yTeam), IM_COL32(20, 24, 34, 255));
        const ImVec2 lPoly[4] = {
            ImVec2(x0, y0), ImVec2(splitX + skew, y0),
            ImVec2(splitX - skew, yTeam), ImVec2(x0, yTeam)
        };
        dl->AddConvexPolyFilled(lPoly, 4, leftBg);
        dl->AddLine(ImVec2(splitX + skew, y0), ImVec2(splitX - skew, yTeam),
                    IM_COL32(248, 250, 252, 230), 2.0f * scale);
        NbcV2_DrawCenteredText(dl, condFont, x0 + (splitX - x0) * 0.48f, y0 + hdrH * 0.5f,
                               18.0f * scale, leftFg, isFinals ? "NBA FINALS" : "PLAYOFFS");
        NbcV2_DrawCenteredText(dl, condFont, splitX + (x1 - splitX) * 0.52f, y0 + hdrH * 0.5f,
                               15.0f * scale, IM_COL32(242, 246, 252, 255),
                               sTrim[0] ? sTrim : (isFinals ? "CHAMPIONSHIP" : "POSTSEASON"));
    } else {
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, yTeam), IM_COL32(22, 26, 36, 255));
        const float sw1 = 10.0f * scale;
        const ImVec2 lRed[4] = { ImVec2(x0 + 6 * scale, yTeam), ImVec2(x0 + 14 * scale, y0),
                                 ImVec2(x0 + 14 * scale + sw1, y0), ImVec2(x0 + 6 * scale + sw1, yTeam) };
        const ImVec2 rRed[4] = { ImVec2(x1 - 14 * scale - sw1, yTeam), ImVec2(x1 - 6 * scale - sw1, y0),
                                 ImVec2(x1 - 6 * scale, y0), ImVec2(x1 - 14 * scale, yTeam) };
        dl->AddConvexPolyFilled(lRed, 4, IM_COL32(220, 38, 62, 255));
        dl->AddConvexPolyFilled(rRed, 4, IM_COL32(220, 38, 62, 255));
        dl->AddLine(ImVec2(lRed[3].x + 3.0f * scale, yTeam), ImVec2(lRed[2].x + 3.0f * scale, y0),
                    IM_COL32(248, 250, 252, 190), 1.2f * scale);
        dl->AddLine(ImVec2(rRed[3].x + 3.0f * scale, yTeam), ImVec2(rRed[2].x + 3.0f * scale, y0),
                    IM_COL32(248, 250, 252, 190), 1.2f * scale);
        NbcV2_DrawFit(dl, condFont, x0 + boxW * 0.5f, y0 + hdrH * 0.5f, 26.0f * scale,
                      boxW - 60.0f * scale, IM_COL32(248, 250, 252, 255), "REGULAR GAME");
    }

    // Rows 2 & 3: Away | Home panels + Fouls strip (with scoring burst/roll)
    const double bElapsed = now - g_sb.burstStart;
    const bool   bLive    = (bElapsed >= 0.0 && bElapsed < g_sb.burstDur);
    const float  aFrame   = (bLive && g_sb.burstSide == 1) ? static_cast<float>(bElapsed * 30.0) : -1.0f;
    const float  hFrame   = (bLive && g_sb.burstSide == 2) ? static_cast<float>(bElapsed * 30.0) : -1.0f;
    NbcV2_DrawTeamPanel(dl, x0, yTeam, teamW, teamH, foulH, g_sb.away, awayPri, awayAcc, scale, wideFont, condFont, true,
                        g_sb.burstPts, g_sb.burstOldScore, aFrame);
    NbcV2_DrawTeamPanel(dl, x0 + teamW, yTeam, teamW, teamH, foulH, g_sb.home, homePri, homeAcc, scale, wideFont, condFont, false,
                        g_sb.burstPts, g_sb.burstOldScore, hFrame);
    dl->AddLine(ImVec2(x0 + teamW, yTeam), ImVec2(x0 + teamW, yClk), IM_COL32(8, 10, 14, 210), 1.5f * scale);

    // Row 4: inset off-white clock bar (Quarter | Game Clock | Shot Clock)
    const float cX0 = x0 + inset, cX1 = x1 - inset;
    const float qW = (cX1 - cX0) * 0.28f;
    const float gW = (cX1 - cX0) * 0.49f;
    const float scX0 = cX0 + qW + gW;
    dl->AddRectFilledMultiColor(ImVec2(cX0, yClk), ImVec2(cX1, yBot),
                                IM_COL32(252, 253, 255, 255), IM_COL32(252, 253, 255, 255),
                                IM_COL32(214, 221, 231, 255), IM_COL32(214, 221, 231, 255));
    dl->AddLine(ImVec2(cX0 + qW, yClk + 3.0f * scale), ImVec2(cX0 + qW, yBot - 3.0f * scale),
                IM_COL32(148, 163, 184, 180), 1.2f * scale);

    char qBuf[12], gBuf[16], scBuf[12];
    NbcV2_QuarterOrdinal(g_sb.quarter, qBuf, sizeof(qBuf));
    NbcV2_DrawCenteredText(dl, wideFont ? wideFont : condFont, cX0 + qW * 0.5f, yClk + clkH * 0.5f,
                           26.0f * scale, IM_COL32(15, 20, 28, 255), qBuf);

    if (g_sb.hasClock) {
        const int cs = std::max(0, g_sb.clockSec);
        std::snprintf(gBuf, sizeof(gBuf), "%d:%02d", cs / 60, cs % 60);
    } else {
        std::snprintf(gBuf, sizeof(gBuf), "--:--");
    }
    NbcV2_DrawCenteredText(dl, wideFont ? wideFont : condFont, cX0 + qW + gW * 0.5f, yClk + clkH * 0.5f,
                           38.0f * scale, IM_COL32(15, 20, 28, 255), gBuf);

    const bool scLow = g_sb.hasShotClock && (g_sb.shotClock <= 5);
    if (scLow) {
        dl->AddRectFilled(ImVec2(scX0, yClk), ImVec2(cX1, yBot), IM_COL32(190, 18, 44, 255));
    } else {
        dl->AddLine(ImVec2(scX0, yClk + 3.0f * scale), ImVec2(scX0, yBot - 3.0f * scale),
                    IM_COL32(148, 163, 184, 180), 1.2f * scale);
    }
    if (g_sb.hasShotClock) {
        if (scLow && g_sb.shotClockF > 0.0f && g_sb.shotClockF <= 5.0f) {
            std::snprintf(scBuf, sizeof(scBuf), "%.1f", std::clamp(g_sb.shotClockF, 0.0f, 5.0f));
        } else {
            std::snprintf(scBuf, sizeof(scBuf), ":%02d", std::clamp(g_sb.shotClock, 0, 24));
        }
    } else {
        std::snprintf(scBuf, sizeof(scBuf), "--");
    }
    NbcV2_DrawCenteredText(dl, wideFont ? wideFont : condFont, scX0 + (cX1 - scX0) * 0.5f, yClk + clkH * 0.5f,
                           27.0f * scale, scLow ? IM_COL32(252, 252, 255, 255) : IM_COL32(15, 20, 28, 255), scBuf);

    // Side Flyouts (Away = Left, Home = Right) with 0.18s fade-in/out
    auto nbcFlyAlpha = [](double el, double dur) -> float {
        const double fd = 0.18;
        if (el < fd) return sb_detail::EaseOutCubic(static_cast<float>(el / fd));
        if (el > dur - fd) return 1.0f - sb_detail::EaseInCubic(static_cast<float>((el - (dur - fd)) / fd));
        return 1.0f;
    };
    auto nbcPickFlySide = [&](bool preferLeft) -> bool {
        if (v2IsLeft)  return false; // docked left -> open inward right
        if (v2IsRight) return true;  // docked right -> open inward left
        return preferLeft;
    };
    if (g_sb.toastActive && (now - g_sb.toastStart) >= 0.0 && (now - g_sb.toastStart) < g_sb.toastDur) {
        bool prefLeft = true;
        if (g_sb.toastSide == 1) prefLeft = true;
        else if (g_sb.toastSide == 2) prefLeft = false;
        else prefLeft = (NbcV2_ColorDistSq(g_sb.toastTeamCol, awayPri) <= NbcV2_ColorDistSq(g_sb.toastTeamCol, homePri));
        const bool onLeft = nbcPickFlySide(prefLeft);

        char sub[48]{};
        if (g_sb.toastIsFoul) {
            if (g_sb.toastPF >= 0 && g_sb.toastTF >= 0) {
                std::snprintf(sub, sizeof(sub), "%d PF / %d TEAM", g_sb.toastPF, g_sb.toastTF);
            } else if (g_sb.toastTF >= 0) {
                std::snprintf(sub, sizeof(sub), "%d TEAM", g_sb.toastTF);
            }
        }
        const char* tLine1 = g_sb.toastLabel;
        const char* tLine2 = sub;
        if (!g_sb.toastIsFoul && std::strcmp(g_sb.toastLabel, "SHOT CLOCK VIOLATION") == 0) {
            tLine1 = "SHOT CLOCK"; tLine2 = "VIOLATION";
        } else if (!g_sb.toastIsFoul && std::strcmp(g_sb.toastLabel, "BASKET INTERFERENCE") == 0) {
            tLine1 = "BASKET"; tLine2 = "INTERFERENCE";
        }
        NbcV2_DrawSideFlyout(dl, x0, x1, yTeam, yClk, onLeft, g_sb.toastTeamCol, scale, condFont, wideFont,
                             tLine1, tLine2, false, nullptr, nullptr,
                             nbcFlyAlpha(now - g_sb.toastStart, g_sb.toastDur));
    } else if (g_sb.drawerMode == SB_DRAWER_SUB &&
               (now - g_sb.drawerStart) >= 0.0 && (now - g_sb.drawerStart) < g_sb.drawerDur) {
        const bool onLeft = nbcPickFlySide(g_sb.drawerAway);
        const ImU32 tCol = g_sb.drawerAway ? awayPri : homePri;
        char subHdr[64], subLine[96];
        std::snprintf(subHdr, sizeof(subHdr), "SUBSTITUTION");
        const char* inNm = g_sb.subIn.lastName[0] ? g_sb.subIn.lastName : g_sb.subIn.firstName;
        const char* outNm = g_sb.subOut.lastName[0] ? g_sb.subOut.lastName : g_sb.subOut.firstName;
        std::snprintf(subLine, sizeof(subLine), "IN: %s  /  OUT: %s", inNm[0] ? inNm : "--", outNm[0] ? outNm : "--");
        NbcV2_DrawSideFlyout(dl, x0, x1, yTeam, yClk, onLeft, tCol, scale, condFont, wideFont,
                             subHdr, subLine, false, nullptr, nullptr,
                             nbcFlyAlpha(now - g_sb.drawerStart, g_sb.drawerDur));
    } else if (g_sb.drawerMode == SB_DRAWER_BIO && g_sb.bioPlayer.valid &&
               (now - g_sb.drawerStart) >= 0.0 && (now - g_sb.drawerStart) < g_sb.drawerDur) {
        const bool onLeft = nbcPickFlySide(g_sb.drawerAway);
        const SbTeamInfo& tm = onLeft ? g_sb.away : g_sb.home;
        const ImU32 tCol = onLeft ? awayPri : homePri;
        char hdr[64], vPts[16], vFg[16], vTp[16];
        std::snprintf(hdr, sizeof(hdr), "%s / %s", tm.abbrev, g_sb.bioPlayer.lastName[0] ? g_sb.bioPlayer.lastName : g_sb.bioPlayer.firstName);
        for (int i = 0; hdr[i]; ++i) hdr[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(hdr[i])));
        std::snprintf(vPts, sizeof(vPts), "%d", std::max(0, g_sb.bioPlayer.pts));
        const int bFgm = std::max(0, g_sb.bioPlayer.fgm);
        const int bFga = std::max(0, g_sb.bioPlayer.fga);
        const int bTpm = std::max(0, g_sb.bioPlayer.tpm);
        const int bTpa = std::max(0, g_sb.bioPlayer.tpa);
        if (bFga > 0 || bFgm == 0) std::snprintf(vFg, sizeof(vFg), "%d/%d", bFgm, std::max(bFgm, bFga));
        else                       std::snprintf(vFg, sizeof(vFg), "%d", bFgm);
        if (bTpa > 0 || bTpm == 0) std::snprintf(vTp, sizeof(vTp), "%d/%d", bTpm, std::max(bTpm, bTpa));
        else                       std::snprintf(vTp, sizeof(vTp), "%d", bTpm);
        const char* hdrs[3] = { "PTS", "FG", "3PT" };
        const char* vals[3] = { vPts, vFg, vTp };
        NbcV2_DrawSideFlyout(dl, x0, x1, yTeam, yClk, onLeft, tCol, scale, condFont, wideFont,
                             hdr, nullptr, true, hdrs, vals,
                             nbcFlyAlpha(now - g_sb.drawerStart, g_sb.drawerDur));
    } else if (g_sb.drawerMode == SB_DRAWER_INSIGHT && g_sb.insHeader[0] &&
               (now - g_sb.drawerStart) >= 0.0 && (now - g_sb.drawerStart) < g_sb.drawerDur) {
        const bool onLeft = nbcPickFlySide(g_sb.drawerAway);
        const ImU32 tCol = g_sb.drawerAway ? awayPri : homePri;
        if (g_sb.insIsGrid) {
            const char* hdrs[3] = { "PTS", "FG", "3-PT" };
            const char* vals[3] = { g_sb.insGridVal[0], g_sb.insGridVal[1], g_sb.insGridVal[2] };
            NbcV2_DrawSideFlyout(dl, x0, x1, yTeam, yClk, onLeft, tCol, scale, condFont, wideFont,
                                 g_sb.insHeader, nullptr, true, hdrs, vals,
                                 nbcFlyAlpha(now - g_sb.drawerStart, g_sb.drawerDur));
        } else {
            NbcV2_DrawSideFlyout(dl, x0, x1, yTeam, yClk, onLeft, tCol, scale, condFont, wideFont,
                                 g_sb.insHeader, g_sb.insLine1, false, nullptr, nullptr,
                                 nbcFlyAlpha(now - g_sb.drawerStart, g_sb.drawerDur));
        }
    }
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

    const float logoW   = 127.0f * scale;
    const float scoreW  = 156.0f * scale;
    const float clockW  = 124.0f * scale;
    const float topH    = 67.0f * scale;
    const float subH    = 32.0f * scale;
    const float coreW   = logoW + scoreW + clockW + scoreW + logoW; // 690
    const float coreH   = topH + subH;                              // 99
    const float rad     = 2.0f * scale;
    const float botMarg = 28.0f * scale;

    float coreX = 0.0f, coreY = 0.0f;
    bool p27IsTop = false, p27IsLeft = false, p27IsRight = false;
    Scorebug_ComputeAnchor(sw, sh, coreW, coreH, 24.0f * scale, botMarg, coreX, coreY, p27IsTop, p27IsLeft, p27IsRight);

    // Frame-cached team logos (eliminates per-frame std::string alloc + map lookup overhead)
    static char s_aKey[64] = {}, s_hKey[64] = {};
    static int  s_lastStyle = -1;
    static CachedTexture s_awayLogo{}, s_homeLogo{}, s_awayLogo3D{}, s_homeLogo3D{};
    const char* curAKey = g_sb.away.logoKey[0] ? g_sb.away.logoKey : g_sb.away.teamName;
    const char* curHKey = g_sb.home.logoKey[0] ? g_sb.home.logoKey : g_sb.home.teamName;
    if (std::strcmp(s_aKey, curAKey) != 0 || s_lastStyle != static_cast<int>(g_sb.style)) {
        std::snprintf(s_aKey, sizeof(s_aKey), "%s", curAKey);
        s_awayLogo = Wipe_LoadTeamLogo(g_sb.away.logoKey, g_sb.away.teamName);
        if (g_sb.style != SB_STYLE_2K27) s_awayLogo3D = Wipe_LoadTeamLogo3D(g_sb.away.logoKey, g_sb.away.teamName);
    }
    if (std::strcmp(s_hKey, curHKey) != 0 || s_lastStyle != static_cast<int>(g_sb.style)) {
        std::snprintf(s_hKey, sizeof(s_hKey), "%s", curHKey);
        s_homeLogo = Wipe_LoadTeamLogo(g_sb.home.logoKey, g_sb.home.teamName);
        if (g_sb.style != SB_STYLE_2K27) s_homeLogo3D = Wipe_LoadTeamLogo3D(g_sb.home.logoKey, g_sb.home.teamName);
    }
    s_lastStyle = static_cast<int>(g_sb.style);
    const CachedTexture& awayLogo = s_awayLogo;
    const CachedTexture& homeLogo = s_homeLogo;

    // Dedicated broadcast renderers (2K27 default | NBC Peacock | Sportsnet | 2K25 Ribbon)
    if (g_sb.style == SB_STYLE_NBC || g_sb.style == SB_STYLE_FANDUEL || g_sb.style == SB_STYLE_2K25 || g_sb.style == SB_STYLE_NBC_V2) {
        const CachedTexture& aTex = (s_awayLogo3D.id != 0) ? s_awayLogo3D : awayLogo;
        const CachedTexture& hTex = (s_homeLogo3D.id != 0) ? s_homeLogo3D : homeLogo;
        if (g_sb.style == SB_STYLE_NBC) {
            Scorebug_DrawNBC(dl, sw, sh, now, aTex, hTex, wideFont, condFont);
            return;
        }
        if (g_sb.style == SB_STYLE_FANDUEL) {
            Scorebug_DrawFanDuel(dl, sw, sh, now, aTex, hTex, wideFont, condFont);
            return;
        }
        if (g_sb.style == SB_STYLE_NBC_V2) {
            ImFont* mWide = g_sbMontFont ? g_sbMontFont : wideFont;
            ImFont* mCond = g_sbMontItalicFont ? g_sbMontItalicFont : (g_sbMontFont ? g_sbMontFont : condFont);
            Scorebug_DrawNBCV2(dl, sw, sh, now, aTex, hTex, mWide, mCond);
            return;
        }
        Scorebug_Draw2K25(dl, sw, sh, now, aTex, hTex, wideFont, condFont);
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
    ImFont* primeFont = g_sbMontFont ? g_sbMontFont : condFont;
    const ImU32 awayDark = sb_detail::ScaleRgb(awayPri, 0.82f);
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
                                xALogo, halfW, false, g_sb.away.primary, aFrame, bEnd);
    } else {
        sb_detail::DrawFallbackCrest(dl, ImVec2(xALogo + logoW * 0.5f, coreY + topH * 0.5f),
                                     48.0f * scale, g_sb.away.abbrev);
    }
    dl->AddLine(ImVec2(xAScore, coreY), ImVec2(xAScore, coreY + topH), IM_COL32(0, 0, 0, 70), 1.5f * scale);
    sb_detail::DrawScoreTransition(dl, primeFont, xAScore, coreY - 0.08f * topH, scoreW, topH * 1.16f,
                                   g_sb.away.score, aNumCol,
                                   g_sb.burstPts, g_sb.burstOldScore, aFrame, scale, true, 0.50f);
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
    const float clkFs = sb_detail::FitFontSize(primeFont, 38.0f * scale, 24.0f * scale, clkBuf, clockW - 12.0f * scale);
    sb_detail::DrawCenteredText(dl, primeFont, clkFs,
                                ImVec2(xClock + clockW * 0.5f, coreY + topH * 0.26f),
                                isNbc ? IM_COL32(248, 250, 252, 255) : IM_COL32(13, 17, 23, 255), clkBuf);

    char qBuf[12];
    sb_detail::FormatQuarter(g_sb.quarter, qBuf, sizeof(qBuf));
    char scBuf[12];
    if (g_sb.hasShotClock) std::snprintf(scBuf, sizeof(scBuf), "%d", std::clamp(g_sb.shotClock, 0, 24));
    else std::snprintf(scBuf, sizeof(scBuf), "24");

    const float qFs    = 30.0f * scale;
    const float qTextW = primeFont->CalcTextSizeA(qFs, FLT_MAX, 0.0f, qBuf).x;
    const float scBoxW = 51.0f * scale;
    const float scBoxH = 25.0f * scale;
    const float qGap   = 7.0f * scale;
    const float qRowW  = qTextW + qGap + scBoxW;
    const float qStart = xClock + (clockW - qRowW) * 0.5f;
    const float qRowY  = coreY + topH * 0.74f;
    sb_detail::DrawCenteredText(dl, primeFont, qFs, ImVec2(qStart + qTextW * 0.5f, qRowY),
                                isNbc ? IM_COL32(232, 238, 246, 255) : IM_COL32(17, 24, 39, 255), qBuf);

    const bool scLow = g_sb.hasShotClock && g_sb.shotClock <= 5;
    const float scX0 = qStart + qTextW + qGap;
    const float scY0 = qRowY - scBoxH * 0.5f;
    dl->AddRectFilled(ImVec2(scX0, scY0), ImVec2(scX0 + scBoxW, scY0 + scBoxH),
                      scLow ? IM_COL32(220, 38, 38, 255) : IM_COL32(48, 50, 54, 255), 6.0f * scale);
    sb_detail::DrawCenteredText(dl, primeFont, 23.0f * scale, ImVec2(scX0 + scBoxW * 0.5f, qRowY),
                                IM_COL32(255, 255, 255, 255), scBuf);

    // -- Home Score Panel (134x55, team primary gradient + cream/white score) --
    const ImU32 homeDark = sb_detail::ScaleRgb(homePri, 0.82f);
    dl->AddRectFilledMultiColor(ImVec2(xHScore, coreY), ImVec2(xHScore + scoreW, coreY + topH),
                                homePri, homePri, homeDark, homeDark);
    const ImU32 hNumCol = (sb_detail::Luminance(homePri) > 0.62f)
        ? IM_COL32(18, 22, 30, 255)
        : ((isNbc && sb_detail::Luminance(homeSec) > 0.55f) ? homeSec : IM_COL32(255, 255, 255, 255));
    // -- Home Logo Panel (symmetric with Away panel so logo contrast matches cleanly) --
    dl->AddRectFilledMultiColor(ImVec2(xHLogo, coreY), ImVec2(xHLogo + logoW, coreY + topH),
                                homePri, homePri, homeDark, homeDark);
    if (hFrame >= 0.0f)
        sb_detail::DrawScoreSweep(dl, xHScore, xHLogo + logoW, coreY, coreY + topH, xHLogo + logoW, halfW,
                                  g_sb.home.primary, hFrame, bEnd);
    if (homeLogo.id != 0) {
        sb_detail::DrawTeamLogo(dl, homeLogo, ImVec2(xHLogo, coreY), ImVec2(xHLogo + logoW, coreY + topH),
                                xHLogo + logoW, halfW, true, g_sb.home.primary, hFrame, bEnd);
    } else {
        sb_detail::DrawFallbackCrest(dl, ImVec2(xHLogo + logoW * 0.5f, coreY + topH * 0.5f),
                                     48.0f * scale, g_sb.home.abbrev);
    }
    dl->AddLine(ImVec2(xHLogo, coreY), ImVec2(xHLogo, coreY + topH), IM_COL32(0, 0, 0, 70), 1.5f * scale);
    sb_detail::DrawScoreTransition(dl, primeFont, xHScore, coreY - 0.08f * topH, scoreW, topH * 1.16f,
                                   g_sb.home.score, hNumCol,
                                   g_sb.burstPts, g_sb.burstOldScore, hFrame, scale, true, 0.50f);
    if (g_sb.burstPts == 3)
        sb_detail::DrawThreeHand(dl, wideFont, xHScore + scoreW * 0.5f, coreY + topH, topH,
                                 g_sb.home.primary, g_sb.home.secondary, true, hFrame);

    // -- Bottom Sub-Strip (540x23, unified dark charcoal-navy) --
    const float subY = coreY + topH;
    dl->AddRectFilledMultiColor(ImVec2(coreX, subY), ImVec2(coreX + coreW, subY + subH),
                                IM_COL32(78, 78, 80, 255), IM_COL32(78, 78, 80, 255),
                                IM_COL32(40, 40, 42, 255), IM_COL32(40, 40, 42, 255));

    char aAb[12], hAb[12];
    sb_detail::UpperCopy(aAb, sizeof(aAb), g_sb.away.abbrev);
    sb_detail::UpperCopy(hAb, sizeof(hAb), g_sb.home.abbrev);
    const float subCy = subY + subH * 0.50f;
    auto drawStripText = [&](float cx, float size, float maxW, ImU32 col, const char* txt) {
        const float fs = sb_detail::FitFontSize(primeFont, size * scale, 12.0f * scale, txt, maxW);
        sb_detail::DrawCenteredText(dl, primeFont, fs, ImVec2(cx, subCy), col, txt);
    };
    auto drawFouls = [&](float x, int fouls, bool inBonus) {
        char fbuf[24];
        std::snprintf(fbuf, sizeof(fbuf), "FOULS: %d", std::max(0, fouls));
        drawStripText(x + scoreW * 0.5f, 22.0f, scoreW - 8.0f * scale,
                      inBonus ? IM_COL32(250, 204, 21, 255) : IM_COL32(255, 255, 255, 255), fbuf);
    };
    drawStripText(xALogo + logoW * 0.5f, 30.0f, logoW - 4.0f * scale, IM_COL32(255, 255, 255, 255), aAb);
    drawFouls(xAScore, g_sb.away.fouls, g_sb.away.inBonus);
    if (isNbc) {
        const float nFs = sb_detail::FitFontSize(condFont, 14.5f * scale, 9.5f * scale, "TIP-OFF", clockW - 10.0f * scale);
        sb_detail::DrawCenteredText(dl, condFont, nFs, ImVec2(xClock + clockW * 0.5f, subY + subH * 0.50f),
                                    IM_COL32(236, 240, 246, 235), "TIP-OFF");
    } else {
        sb_detail::DrawPrimeSmile(dl, ImVec2(xClock + clockW * 0.5f, subCy),
                                  80.0f * scale, 28.0f * scale, IM_COL32(255, 255, 255, 255));
    }
    drawFouls(xHScore, g_sb.home.fouls, g_sb.home.inBonus);
    drawStripText(xHLogo + logoW * 0.5f, 30.0f, logoW - 4.0f * scale, IM_COL32(255, 255, 255, 255), hAb);

    // Subtle outer hairline border
    dl->AddRect(ImVec2(coreX, coreY), ImVec2(coreX + coreW, coreY + coreH),
                IM_COL32(255, 255, 255, 36), rad, 0, 1.0f);

    // Phase 3: Top-right Foul / Violation toast
    // Scorebug_DrawNbcDrawer(dl, sw, now, coreY, coreW, awayLogo, homeLogo, scale * 0.90f, scale, condFont);
    Scorebug_DrawToast(dl, sw, sh, now);
}