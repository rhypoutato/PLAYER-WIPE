#pragma once

#include "imgui.h"
#include "player_wipe.h"
#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>

// Dedicated Prime-style scorebug fonts (initialized in main.cpp InitImGui)
inline ImFont* g_sbWideFont = nullptr; // EurostileExtendedBlack.ttf
inline ImFont* g_sbCondFont = nullptr; // BarlowCondensed-Bold.ttf

enum SbDrawerMode {
    SB_DRAWER_NONE = 0,
    SB_DRAWER_SUB  = 1,
    SB_DRAWER_BIO  = 2
};

enum SbPillMode {
    SB_PILL_NONE    = 0,
    SB_PILL_VIOL    = 1,
    SB_PILL_TIMEOUT = 2,
    SB_PILL_BONUS   = 3
};

struct SbPlayerSlot {
    char     firstName[32];
    char     lastName[32];
    char     pos[8];
    char     portraitKey[64];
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
    bool       inGame        = false;
    bool       suppressHud   = false;
    int        quarter       = 1;
    int        clockSec      = 0;
    int        shotClock     = 24;
    bool       hasClock      = false;
    bool       hasShotClock  = false;

    SbTeamInfo away          = {};
    SbTeamInfo home          = {};

    // Score burst (+1 / +2 / +3)
    int        burstSide     = 0; // 0 = none, 1 = away, 2 = home
    int        burstPts      = 0;
    double     burstStart    = -100.0;
    double     burstDur      = 1.65;

    // Left expandable drawer (Sub / Player Stats)
    SbDrawerMode drawerMode  = SB_DRAWER_NONE;
    bool         drawerAway  = true;
    double       drawerStart = -100.0;
    double       drawerDur   = 4.20;
    SbPlayerSlot subIn       = {};
    SbPlayerSlot subOut      = {};
    SbPlayerSlot bioPlayer   = {};

    // Top pill (Violation / Timeout / Bonus)
    SbPillMode pillMode      = SB_PILL_NONE;
    char       pillText[64]  = "";
    double     pillStart     = -100.0;
    double     pillDur       = 3.00;
};

inline ScorebugState g_sb = {};

namespace sb_detail {

inline ImU32 WithAlpha(ImU32 col, float a) {
    const int ai = static_cast<int>(std::clamp(a, 0.0f, 1.0f) * 255.0f);
    return (col & 0x00FFFFFFu) | (static_cast<ImU32>(ai) << 24);
}

inline ImU32 Darken(ImU32 col, float factor) {
    const int r = static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * factor);
    const int g = static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * factor);
    const int b = static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * factor);
    const int a = (col >> IM_COL32_A_SHIFT) & 0xFF;
    return IM_COL32(std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(b, 0, 255), a);
}

inline float EaseOutCubic(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float u = 1.0f - t;
    return 1.0f - u * u * u;
}

inline float EaseOutBack(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float c1 = 1.70158f;
    const float c3 = c1 + 1.0f;
    const float u  = t - 1.0f;
    return 1.0f + c3 * u * u * u + c1 * u * u;
}

inline float Luminance(ImU32 c) {
    const float r = ((c >> IM_COL32_R_SHIFT) & 0xFF) / 255.0f;
    const float g = ((c >> IM_COL32_G_SHIFT) & 0xFF) / 255.0f;
    const float b = ((c >> IM_COL32_B_SHIFT) & 0xFF) / 255.0f;
    return 0.2126f * r + 0.7152f * g + 0.0722f * b;
}

inline void DrawCenteredText(ImDrawList* dl, ImFont* font, float fs, ImVec2 center, ImU32 col, const char* text) {
    if (!font || !text || !text[0]) return;
    const ImVec2 sz = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, text);
    dl->AddText(font, fs, ImVec2(center.x - sz.x * 0.5f, center.y - sz.y * 0.5f), col, text);
}

inline void DrawFittedLogo(ImDrawList* dl, const CachedTexture& tex, ImVec2 center, float boxSize, float alpha) {
    if (tex.id == 0 || tex.width <= 0 || tex.height <= 0 || alpha <= 0.01f) return;
    const float aspect = static_cast<float>(tex.width) / static_cast<float>(tex.height);
    float w = boxSize, h = boxSize;
    if (aspect > 1.0f) h = boxSize / aspect;
    else w = boxSize * aspect;
    const ImVec2 p0(center.x - w * 0.5f, center.y - h * 0.5f);
    const ImVec2 p1(center.x + w * 0.5f, center.y + h * 0.5f);
    dl->AddImage(reinterpret_cast<ImTextureID>(static_cast<uintptr_t>(tex.id)), p0, p1,
                 ImVec2(0, 0), ImVec2(1, 1), WithAlpha(IM_COL32(255, 255, 255, 255), alpha));
}

// Draws mini portrait slot: real PNG via Wipe_GetPortrait, else crisp vector silhouette
inline void DrawMiniPortrait(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float rounding,
                             const SbPlayerSlot& p, ImU32 jerseyCol, ImU32 trimCol,
                             ImU32 borderCol, bool showNumBadge, float alpha) {
    if (alpha <= 0.01f) return;
    const float w = p1.x - p0.x;
    const float h = p1.y - p0.y;
    const ImVec2 c(p0.x + w * 0.5f, p0.y + h * 0.5f);

    // Dark recessed portrait card backdrop
    dl->AddRectFilled(p0, p1, WithAlpha(IM_COL32(18, 22, 28, 255), alpha), rounding);
    dl->AddRectFilledMultiColor(
        ImVec2(p0.x + 1.0f, p0.y + 1.0f), ImVec2(p1.x - 1.0f, p1.y - 1.0f),
        WithAlpha(IM_COL32(255, 255, 255, 36), alpha),
        WithAlpha(IM_COL32(255, 255, 255, 36), alpha),
        WithAlpha(IM_COL32(0, 0, 0, 120), alpha),
        WithAlpha(IM_COL32(0, 0, 0, 120), alpha)
    );

    CachedTexture tex = {};
    if (p.portraitKey[0] != '\0') {
        tex = Wipe_GetPortrait(kPortraitDir, kPortraitDirAlt, p.portraitKey, "port");
    }

    dl->PushClipRect(p0, p1, true);
    if (tex.id != 0 && tex.width > 0 && tex.height > 0) {
        const float aspect = static_cast<float>(tex.width) / static_cast<float>(tex.height);
        float dw = w, dh = h;
        if (aspect > 1.0f) dw = h * aspect;
        else dh = w / aspect;
        // Anchor top-biased so headshots don't clip the crown
        const float ox = c.x - dw * 0.5f;
        const float oy = p0.y;
        dl->AddImage(reinterpret_cast<ImTextureID>(static_cast<uintptr_t>(tex.id)),
                     ImVec2(ox, oy), ImVec2(ox + dw, oy + dh),
                     ImVec2(0, 0), ImVec2(1, 1),
                     WithAlpha(IM_COL32(255, 255, 255, 255), alpha));
    } else {
        // Clean vector silhouette placeholder (no external asset needed)
        const float headR = w * 0.19f;
        dl->AddCircleFilled(ImVec2(c.x, p0.y + h * 0.36f), headR, WithAlpha(IM_COL32(229, 231, 235, 235), alpha), 20);
        const ImVec2 s0(p0.x + w * 0.18f, p1.y + 1.0f);
        const ImVec2 s1(p0.x + w * 0.24f, p0.y + h * 0.62f);
        const ImVec2 s2(p0.x + w * 0.76f, p0.y + h * 0.62f);
        const ImVec2 s3(p0.x + w * 0.82f, p1.y + 1.0f);
        ImVec2 shoulderPts[4] = { s0, s1, s2, s3 };
        dl->AddConvexPolyFilled(shoulderPts, 4, WithAlpha(jerseyCol, alpha));
        dl->AddPolyline(shoulderPts, 4, WithAlpha(trimCol, alpha), 0, std::max(1.5f, w * 0.035f));
        // V-neck collar accent
        dl->AddLine(ImVec2(p0.x + w * 0.36f, p0.y + h * 0.62f), ImVec2(c.x, p0.y + h * 0.78f),
                    WithAlpha(trimCol, alpha), std::max(1.5f, w * 0.04f));
        dl->AddLine(ImVec2(c.x, p0.y + h * 0.78f), ImVec2(p0.x + w * 0.64f, p0.y + h * 0.62f),
                    WithAlpha(trimCol, alpha), std::max(1.5f, w * 0.04f));
    }

    if (showNumBadge && p.jersey >= 0) {
        ImFont* nf = g_sbWideFont ? g_sbWideFont : ImGui::GetFont();
        char nbuf[16];
        std::snprintf(nbuf, sizeof(nbuf), "#%d", p.jersey);
        const float nfs = std::max(10.0f, h * 0.16f);
        const ImVec2 nsz = nf->CalcTextSizeA(nfs, FLT_MAX, 0.0f, nbuf);
        const float padX = h * 0.055f;
        const float padY = h * 0.028f;
        const ImVec2 bp1(p1.x - h * 0.04f, p1.y - h * 0.04f);
        const ImVec2 bp0(bp1.x - nsz.x - padX * 2.0f, bp1.y - nsz.y - padY * 2.0f);
        dl->AddRectFilled(bp0, bp1, WithAlpha(IM_COL32(8, 10, 14, 228), alpha), 3.0f);
        dl->AddRect(bp0, bp1, WithAlpha(IM_COL32(255, 255, 255, 58), alpha), 3.0f, 0, 1.0f);
        dl->AddText(nf, nfs, ImVec2(bp0.x + padX, bp0.y + padY), WithAlpha(IM_COL32(248, 250, 252, 255), alpha), nbuf);
    }
    dl->PopClipRect();

    dl->AddRect(p0, p1, WithAlpha(borderCol, alpha), rounding, 0, std::max(1.5f, w * 0.032f));
}

inline void DrawQuarterLabel(int q, char* out, size_t cap) {
    if (q <= 1) std::snprintf(out, cap, "1st");
    else if (q == 2) std::snprintf(out, cap, "2nd");
    else if (q == 3) std::snprintf(out, cap, "3rd");
    else if (q == 4) std::snprintf(out, cap, "4th");
    else std::snprintf(out, cap, "OT%d", q - 4);
}

inline void FormatClockText(int sec, char* out, size_t cap) {
    if (sec < 0) sec = 0;
    std::snprintf(out, cap, "%d:%02d", sec / 60, sec % 60);
}

inline void DrawPrimeSmile(ImDrawList* dl, ImVec2 center, float width, float height, ImU32 col) {
    const float hw = width * 0.42f;
    const float hh = height * 0.36f;
    const float thick = std::max(2.0f, height * 0.16f);
    const ImVec2 p0(center.x - hw, center.y - hh * 0.45f);
    const ImVec2 c1(center.x - hw * 0.25f, center.y + hh * 1.15f);
    const ImVec2 c2(center.x + hw * 0.25f, center.y + hh * 1.15f);
    const ImVec2 p3(center.x + hw, center.y - hh * 0.45f);
    dl->AddBezierCubic(p0, c1, c2, p3, col, thick, 18);
    // Arrowhead on right tip
    const float ah = height * 0.30f;
    dl->AddLine(ImVec2(p3.x - ah * 0.95f, p3.y - ah * 0.15f), ImVec2(p3.x + ah * 0.22f, p3.y + ah * 0.05f), col, thick * 0.92f);
    dl->AddLine(ImVec2(p3.x + ah * 0.22f, p3.y + ah * 0.05f), ImVec2(p3.x - ah * 0.35f, p3.y + ah * 0.92f), col, thick * 0.92f);
}

inline void DrawFallbackCrest(ImDrawList* dl, ImVec2 center, float size, const char* abbrev, ImU32 accent) {
    const float r = size * 0.42f;
    dl->AddCircleFilled(center, r, IM_COL32(255, 255, 255, 26), 24);
    dl->AddCircle(center, r, WithAlpha(accent, 0.85f), 24, std::max(2.0f, size * 0.045f));
    ImFont* wf = g_sbWideFont ? g_sbWideFont : ImGui::GetFont();
    DrawCenteredText(dl, wf, size * 0.25f, center, IM_COL32(248, 250, 252, 255), abbrev);
}

inline void DrawMetaBlock(ImDrawList* dl, float x, float w, float y, float h, float scale,
                          int timeoutsLeft, int fouls, bool inBonus) {
    const float cx = x + w * 0.5f;
    const float dashW = 14.0f * scale;
    const float dashH = 4.0f * scale;
    const float gap   = 4.0f * scale;
    const int   total = 7;
    const float stripW = total * dashW + (total - 1) * gap;
    const float sx0 = cx - stripW * 0.5f;
    const float sy0 = y + 6.0f * scale;
    const int clampedTO = std::clamp(timeoutsLeft, 0, total);
    for (int i = 0; i < total; ++i) {
        const float dx = sx0 + i * (dashW + gap);
        const ImU32 dc = (i < clampedTO) ? IM_COL32(248, 250, 252, 255) : IM_COL32(255, 255, 255, 48);
        dl->AddRectFilled(ImVec2(dx, sy0), ImVec2(dx + dashW, sy0 + dashH), dc, 1.0f * scale);
    }

    ImFont* cf = g_sbCondFont ? g_sbCondFont : (g_wipeNarrowFont ? g_wipeNarrowFont : ImGui::GetFont());
    char fbuf[40];
    if (inBonus) std::snprintf(fbuf, sizeof(fbuf), "FOULS: %d \xC2\xB7 BONUS", fouls);
    else std::snprintf(fbuf, sizeof(fbuf), "FOULS: %d", fouls);
    const ImU32 fc = inBonus ? IM_COL32(250, 204, 21, 255) : IM_COL32(203, 213, 225, 255);
    DrawCenteredText(dl, cf, 14.5f * scale, ImVec2(cx, y + h - 10.5f * scale), fc, fbuf);
}

} // namespace sb_detail

inline void Scorebug_TriggerBurst(int side, int pts) {
    if (side != 1 && side != 2) return;
    if (pts < 1 || pts > 4) return;
    g_sb.burstSide  = side;
    g_sb.burstPts   = pts;
    g_sb.burstStart = ImGui::GetTime();
}

inline void Scorebug_TriggerSub(bool isAway, const SbPlayerSlot& pIn, const SbPlayerSlot& pOut) {
    g_sb.drawerMode  = SB_DRAWER_SUB;
    g_sb.drawerAway  = isAway;
    g_sb.subIn       = pIn;
    g_sb.subOut      = pOut;
    g_sb.drawerStart = ImGui::GetTime();
    g_sb.drawerDur   = 4.20;
}

inline void Scorebug_TriggerBio(bool isAway, const SbPlayerSlot& p) {
    g_sb.drawerMode  = SB_DRAWER_BIO;
    g_sb.drawerAway  = isAway;
    g_sb.bioPlayer   = p;
    g_sb.drawerStart = ImGui::GetTime();
    g_sb.drawerDur   = 4.20;
}

inline void Scorebug_TriggerPill(SbPillMode mode, const char* text, double durSec) {
    if (!text || !text[0]) return;
    g_sb.pillMode  = mode;
    std::snprintf(g_sb.pillText, sizeof(g_sb.pillText), "%s", text);
    g_sb.pillStart = ImGui::GetTime();
    g_sb.pillDur   = durSec;
}

inline void Scorebug_DismissTimeoutPill() {
    if (g_sb.pillMode == SB_PILL_TIMEOUT) {
        g_sb.pillMode  = SB_PILL_NONE;
        g_sb.pillStart = -100.0;
    }
}

inline void Scorebug_Draw() {
    if (!g_sb.inGame || g_sb.suppressHud) return;

    const ImVec2 disp  = ImGui::GetIO().DisplaySize;
    const float  sw    = disp.x;
    const float  sh    = disp.y;
    if (sw <= 1.0f || sh <= 1.0f) return;

    const float scale  = std::clamp(sh / 1080.0f, 0.55f, 2.0f);
    const double now   = ImGui::GetTime();

    ImDrawList* dl     = ImGui::GetForegroundDrawList();
    ImFont* wideFont   = g_sbWideFont ? g_sbWideFont : (g_wipeDigitFont ? g_wipeDigitFont : ImGui::GetFont());
    ImFont* condFont   = g_sbCondFont ? g_sbCondFont : (g_wipeNarrowFont ? g_wipeNarrowFont : ImGui::GetFont());

    // Exact 1:1 dimensions from mockup (reference 1920x1080)
    const float logoW  = 112.0f * scale;
    const float scoreW = 156.0f * scale;
    const float clockW = 168.0f * scale;
    const float coreW  = logoW * 2.0f + scoreW * 2.0f + clockW; // 704px
    const float topH   = 82.0f * scale;
    const float subH   = 34.0f * scale;
    const float coreH  = topH + subH; // 116px
    const float rad    = 8.0f * scale;

    // Slight horizontal centering shift when left drawer opens? Keep core centered like Prime broadcast!
    const float coreX  = (sw - coreW) * 0.5f;
    const float coreY  = sh - 48.0f * scale - coreH;

    // ================== LEFT EXPANDABLE DRAWER ==================
    if (g_sb.drawerMode != SB_DRAWER_NONE) {
        const double elapsed = now - g_sb.drawerStart;
        if (elapsed >= g_sb.drawerDur) {
            g_sb.drawerMode = SB_DRAWER_NONE;
        } else {
            float slide = 1.0f;
            if (elapsed < 0.30) slide = sb_detail::EaseOutCubic(static_cast<float>(elapsed / 0.30));
            else if (elapsed > g_sb.drawerDur - 0.28) slide = sb_detail::EaseOutCubic(static_cast<float>((g_sb.drawerDur - elapsed) / 0.28));

            const float fullW  = 556.0f * scale;
            const float curW   = fullW * slide;
            const float hdrH   = 42.0f * scale;
            const float bodyH  = 112.0f * scale;
            const float dRight = coreX + 4.0f * scale;
            const float dLeft  = dRight - curW;
            const float dBodyY = coreY + coreH - bodyH;
            const float dHdrY  = dBodyY - hdrH;

            const SbTeamInfo& dt = g_sb.drawerAway ? g_sb.away : g_sb.home;
            const ImU32 teamBgL  = sb_detail::Darken(dt.primary, 0.42f);
            const ImU32 teamBgR  = sb_detail::Darken(dt.primary, 0.24f);
            const ImU32 trimCol  = (sb_detail::Luminance(dt.secondary) > 0.25f) ? dt.secondary : IM_COL32(250, 204, 21, 255);

            dl->PushClipRect(ImVec2(dLeft, dHdrY - 2.0f), ImVec2(coreX + 1.0f, coreY + coreH + 2.0f), true);

            // Header bar (fixed inner origin sliding from right)
            const float innerX = dRight - fullW;
            dl->AddRectFilled(ImVec2(innerX, dHdrY), ImVec2(dRight, dHdrY + hdrH),
                              sb_detail::WithAlpha(IM_COL32(16, 20, 23, 248), slide), rad, ImDrawFlags_RoundCornersTop);
            dl->AddRect(ImVec2(innerX, dHdrY), ImVec2(dRight, dHdrY + hdrH),
                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 46), slide), rad, ImDrawFlags_RoundCornersTop, 1.0f);

            const char* hdrTitle = (g_sb.drawerMode == SB_DRAWER_SUB) ? "SUBSTITUTION" :
                                   (g_sb.bioPlayer.lastName[0] ? g_sb.bioPlayer.lastName : "PLAYER");
            char hdrFull[80];
            if (g_sb.drawerMode == SB_DRAWER_BIO && g_sb.bioPlayer.firstName[0]) {
                std::snprintf(hdrFull, sizeof(hdrFull), "%s %s", g_sb.bioPlayer.firstName, g_sb.bioPlayer.lastName);
                hdrTitle = hdrFull;
            }
            dl->AddText(condFont, 22.0f * scale, ImVec2(innerX + 18.0f * scale, dHdrY + 9.0f * scale),
                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), slide), hdrTitle);
            if (dt.abbrev[0]) {
                const ImVec2 abSz = condFont->CalcTextSizeA(17.0f * scale, FLT_MAX, 0.0f, dt.abbrev);
                dl->AddText(condFont, 17.0f * scale, ImVec2(dRight - 22.0f * scale - abSz.x, dHdrY + 12.0f * scale),
                            sb_detail::WithAlpha(IM_COL32(250, 204, 21, 255), slide), dt.abbrev);
            }

            // Body panel
            dl->AddRectFilledMultiColor(
                ImVec2(innerX, dBodyY), ImVec2(dRight, dBodyY + bodyH),
                sb_detail::WithAlpha(teamBgL, slide),
                sb_detail::WithAlpha(teamBgR, slide),
                sb_detail::WithAlpha(teamBgR, slide),
                sb_detail::WithAlpha(teamBgL, slide)
            );
            dl->AddRect(ImVec2(innerX, dBodyY), ImVec2(dRight, dBodyY + bodyH),
                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 46), slide), rad, ImDrawFlags_RoundCornersLeft, 1.0f);

            if (g_sb.drawerMode == SB_DRAWER_SUB) {
                auto drawSubRow = [&](float rowY, const SbPlayerSlot& pl, bool isIn) {
                    const float px = innerX + 18.0f * scale;
                    const float ps = 42.0f * scale;
                    const ImU32 ring = isIn ? IM_COL32(34, 197, 94, 255) : IM_COL32(239, 68, 68, 255);
                    sb_detail::DrawMiniPortrait(dl, ImVec2(px, rowY), ImVec2(px + ps, rowY + ps),
                                                6.0f * scale, pl, dt.primary, trimCol, ring, false, slide);

                    // IN / OUT pill badge
                    const float bx = px + ps + 11.0f * scale;
                    const float bw = 58.0f * scale;
                    const float bh = 26.0f * scale;
                    const float by = rowY + (ps - bh) * 0.5f;
                    dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), sb_detail::WithAlpha(ring, slide), 4.0f * scale);
                    const ImU32 bText = isIn ? IM_COL32(7, 16, 19, 255) : IM_COL32(255, 255, 255, 255);
                    sb_detail::DrawCenteredText(dl, condFont, 17.0f * scale, ImVec2(bx + bw * 0.5f, by + bh * 0.5f),
                                                sb_detail::WithAlpha(bText, slide), isIn ? "IN" : "OUT");

                    // #num + Name
                    const float nx = bx + bw + 11.0f * scale;
                    char numBuf[16];
                    std::snprintf(numBuf, sizeof(numBuf), "#%d", pl.jersey);
                    const ImVec2 nSz = condFont->CalcTextSizeA(22.0f * scale, FLT_MAX, 0.0f, numBuf);
                    const float ty = rowY + (ps - nSz.y) * 0.5f;
                    dl->AddText(condFont, 22.0f * scale, ImVec2(nx, ty),
                                sb_detail::WithAlpha(IM_COL32(156, 163, 175, 255), slide), numBuf);

                    char nameBuf[68];
                    if (pl.firstName[0] && pl.lastName[0])
                        std::snprintf(nameBuf, sizeof(nameBuf), "%s %s", pl.firstName, pl.lastName);
                    else
                        std::snprintf(nameBuf, sizeof(nameBuf), "%s", pl.lastName[0] ? pl.lastName : "PLAYER");
                    dl->AddText(condFont, 22.0f * scale, ImVec2(nx + 48.0f * scale, ty),
                                sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), slide), nameBuf);
                };
                drawSubRow(dBodyY + 11.0f * scale, g_sb.subIn,  true);
                drawSubRow(dBodyY + 59.0f * scale, g_sb.subOut, false);
            } else {
                const float px = innerX + 18.0f * scale;
                const float ps = 84.0f * scale;
                const float py = dBodyY + (bodyH - ps) * 0.5f;
                sb_detail::DrawMiniPortrait(dl, ImVec2(px, py), ImVec2(px + ps, py + ps),
                                            8.0f * scale, g_sb.bioPlayer, dt.primary, trimCol,
                                            IM_COL32(255, 255, 255, 72), true, slide);
                const float sx = px + ps + 16.0f * scale;
                char line1[96], line2[96];
                std::snprintf(line1, sizeof(line1), "POS: %s   PTS: %d   REB: %d   AST: %d",
                              g_sb.bioPlayer.pos[0] ? g_sb.bioPlayer.pos : "-",
                              g_sb.bioPlayer.pts, g_sb.bioPlayer.reb, g_sb.bioPlayer.ast);
                std::snprintf(line2, sizeof(line2), "FG: %d   3PT: %d   FT: %d   +/-: %+d",
                              g_sb.bioPlayer.fgm, g_sb.bioPlayer.tpm, g_sb.bioPlayer.ftm, g_sb.bioPlayer.plusMinus);
                dl->AddText(condFont, 21.0f * scale, ImVec2(sx, dBodyY + 28.0f * scale),
                            sb_detail::WithAlpha(IM_COL32(248, 250, 252, 255), slide), line1);
                dl->AddText(condFont, 21.0f * scale, ImVec2(sx, dBodyY + 60.0f * scale),
                            sb_detail::WithAlpha(IM_COL32(250, 204, 21, 255), slide), line2);
            }
            dl->PopClipRect();
        }
    }

    // ================== TOP PILL (VIOLATION / TIMEOUT / BONUS) ==================
    if (g_sb.pillMode != SB_PILL_NONE) {
        const double elapsed = now - g_sb.pillStart;
        if (elapsed >= g_sb.pillDur) {
            g_sb.pillMode = SB_PILL_NONE;
        } else {
            float pSlide = 1.0f;
            if (elapsed < 0.22) pSlide = sb_detail::EaseOutCubic(static_cast<float>(elapsed / 0.22));
            else if (elapsed > g_sb.pillDur - 0.22) pSlide = sb_detail::EaseOutCubic(static_cast<float>((g_sb.pillDur - elapsed) / 0.22));

            const float pfs = 23.0f * scale;
            const ImVec2 tsz = wideFont->CalcTextSizeA(pfs, FLT_MAX, 0.0f, g_sb.pillText);
            const float pw = std::max(clockW + 64.0f * scale, tsz.x + 52.0f * scale);
            const float ph = 46.0f * scale;
            const float px = coreX + (coreW - pw) * 0.5f;
            const float py = coreY - ph + (1.0f - pSlide) * 14.0f * scale;

            ImU32 topCol = IM_COL32(185, 28, 28, 255);
            ImU32 botCol = IM_COL32(127, 29, 29, 255);
            if (g_sb.pillMode == SB_PILL_TIMEOUT) {
                topCol = IM_COL32(30, 41, 59, 255);
                botCol = IM_COL32(15, 23, 42, 255);
            } else if (g_sb.pillMode == SB_PILL_BONUS) {
                topCol = IM_COL32(217, 119, 6, 255);
                botCol = IM_COL32(146, 64, 14, 255);
            }

            dl->AddRectFilledMultiColor(
                ImVec2(px, py), ImVec2(px + pw, py + ph),
                sb_detail::WithAlpha(topCol, pSlide), sb_detail::WithAlpha(topCol, pSlide),
                sb_detail::WithAlpha(botCol, pSlide), sb_detail::WithAlpha(botCol, pSlide)
            );
            if (g_sb.pillMode == SB_PILL_TIMEOUT) {
                dl->AddRectFilled(ImVec2(px, py), ImVec2(px + pw, py + 3.5f * scale),
                                  sb_detail::WithAlpha(IM_COL32(245, 158, 11, 255), pSlide));
            }
            dl->AddRect(ImVec2(px, py), ImVec2(px + pw, py + ph),
                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 62), pSlide), rad, ImDrawFlags_RoundCornersTop, 1.0f);
            sb_detail::DrawCenteredText(dl, wideFont, pfs, ImVec2(px + pw * 0.5f, py + ph * 0.5f + 1.0f * scale),
                                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), pSlide), g_sb.pillText);
        }
    }

    // ================== CORE SCOREBUG SHADOW ==================
    dl->AddRectFilled(ImVec2(coreX + 2.0f * scale, coreY + 8.0f * scale),
                      ImVec2(coreX + coreW + 2.0f * scale, coreY + coreH + 10.0f * scale),
                      IM_COL32(0, 0, 0, 125), rad);

    // ================== TOP ROW (82px) ==================
    const float xALogo  = coreX;
    const float xAScore = xALogo + logoW;
    const float xClock  = xAScore + scoreW;
    const float xHScore = xClock + clockW;
    const float xHLogo  = xHScore + scoreW;

    // 1. Away Logo Box
    dl->AddRectFilledMultiColor(
        ImVec2(xALogo, coreY), ImVec2(xALogo + logoW, coreY + topH),
        sb_detail::Darken(g_sb.away.primary, 1.25f), sb_detail::Darken(g_sb.away.primary, 1.05f),
        sb_detail::Darken(g_sb.away.primary, 0.72f), sb_detail::Darken(g_sb.away.primary, 0.85f)
    );
    const CachedTexture aLogo = Wipe_LoadTeamLogo(g_sb.away.logoKey, g_sb.away.teamName);
    if (aLogo.id != 0) sb_detail::DrawFittedLogo(dl, aLogo, ImVec2(xALogo + logoW * 0.5f, coreY + topH * 0.5f), 74.0f * scale, 1.0f);
    else sb_detail::DrawFallbackCrest(dl, ImVec2(xALogo + logoW * 0.5f, coreY + topH * 0.5f), 74.0f * scale, g_sb.away.abbrev, g_sb.away.secondary);

    // 2. Away Score Box (light off-white, team primary numeral)
    dl->AddRectFilledMultiColor(
        ImVec2(xAScore, coreY), ImVec2(xAScore + scoreW, coreY + topH),
        IM_COL32(248, 250, 252, 255), IM_COL32(248, 250, 252, 255),
        IM_COL32(226, 232, 240, 255), IM_COL32(226, 232, 240, 255)
    );
    char aScoreBuf[16];
    std::snprintf(aScoreBuf, sizeof(aScoreBuf), "%d", g_sb.away.score);
    const ImU32 aNumCol = (sb_detail::Luminance(g_sb.away.primary) < 0.72f) ? g_sb.away.primary : IM_COL32(12, 35, 64, 255);
    sb_detail::DrawCenteredText(dl, wideFont, 54.0f * scale, ImVec2(xAScore + scoreW * 0.5f, coreY + topH * 0.5f), aNumCol, aScoreBuf);

    // 3. Center Clock Box
    dl->AddRectFilledMultiColor(
        ImVec2(xClock, coreY), ImVec2(xClock + clockW, coreY + topH),
        IM_COL32(243, 244, 246, 255), IM_COL32(243, 244, 246, 255),
        IM_COL32(209, 213, 219, 255), IM_COL32(209, 213, 219, 255)
    );
    dl->AddLine(ImVec2(xClock, coreY), ImVec2(xClock, coreY + topH), IM_COL32(0, 0, 0, 48), 1.0f);
    dl->AddLine(ImVec2(xHScore, coreY), ImVec2(xHScore, coreY + topH), IM_COL32(0, 0, 0, 48), 1.0f);

    char clkBuf[16];
    if (g_sb.hasClock) sb_detail::FormatClockText(g_sb.clockSec, clkBuf, sizeof(clkBuf));
    else std::snprintf(clkBuf, sizeof(clkBuf), "--:--");
    sb_detail::DrawCenteredText(dl, wideFont, 32.0f * scale, ImVec2(xClock + clockW * 0.5f, coreY + 28.0f * scale),
                                IM_COL32(15, 23, 42, 255), clkBuf);

    char qBuf[12];
    sb_detail::DrawQuarterLabel(g_sb.quarter, qBuf, sizeof(qBuf));
    const float scBoxW = 46.0f * scale;
    const float scBoxH = 26.0f * scale;
    const float qRowY  = coreY + 59.0f * scale;
    const float qTextW = condFont->CalcTextSizeA(22.0f * scale, FLT_MAX, 0.0f, qBuf).x;
    const float qGap   = 9.0f * scale;
    const float qStart = xClock + (clockW - (qTextW + qGap + scBoxW)) * 0.5f;
    sb_detail::DrawCenteredText(dl, condFont, 22.0f * scale, ImVec2(qStart + qTextW * 0.5f, qRowY), IM_COL32(17, 24, 39, 255), qBuf);

    const float scX0 = qStart + qTextW + qGap;
    const float scY0 = qRowY - scBoxH * 0.5f;
    const bool  scLow = g_sb.hasShotClock && g_sb.shotClock <= 5;
    dl->AddRectFilled(ImVec2(scX0, scY0), ImVec2(scX0 + scBoxW, scY0 + scBoxH),
                      scLow ? IM_COL32(220, 38, 38, 255) : IM_COL32(17, 24, 39, 255), 4.0f * scale);
    char scBuf[12];
    if (g_sb.hasShotClock) std::snprintf(scBuf, sizeof(scBuf), "%d", std::clamp(g_sb.shotClock, 0, 99));
    else std::snprintf(scBuf, sizeof(scBuf), "--");
    sb_detail::DrawCenteredText(dl, wideFont, 16.5f * scale, ImVec2(scX0 + scBoxW * 0.5f, qRowY), IM_COL32(255, 255, 255, 255), scBuf);

    // 4. Home Score Box (dark team primary, cream/secondary numeral)
    dl->AddRectFilledMultiColor(
        ImVec2(xHScore, coreY), ImVec2(xHScore + scoreW, coreY + topH),
        g_sb.home.primary, g_sb.home.primary,
        sb_detail::Darken(g_sb.home.primary, 0.72f), sb_detail::Darken(g_sb.home.primary, 0.72f)
    );
    char hScoreBuf[16];
    std::snprintf(hScoreBuf, sizeof(hScoreBuf), "%d", g_sb.home.score);
    const ImU32 hNumCol = (sb_detail::Luminance(g_sb.home.secondary) > 0.35f) ? g_sb.home.secondary : IM_COL32(248, 250, 252, 255);
    sb_detail::DrawCenteredText(dl, wideFont, 54.0f * scale, ImVec2(xHScore + scoreW * 0.5f, coreY + topH * 0.5f), hNumCol, hScoreBuf);

    // 5. Home Logo Box
    dl->AddRectFilledMultiColor(
        ImVec2(xHLogo, coreY), ImVec2(xHLogo + logoW, coreY + topH),
        sb_detail::Darken(g_sb.home.primary, 1.05f), sb_detail::Darken(g_sb.home.primary, 1.25f),
        sb_detail::Darken(g_sb.home.primary, 0.85f), sb_detail::Darken(g_sb.home.primary, 0.72f)
    );
    const CachedTexture hLogo = Wipe_LoadTeamLogo(g_sb.home.logoKey, g_sb.home.teamName);
    if (hLogo.id != 0) sb_detail::DrawFittedLogo(dl, hLogo, ImVec2(xHLogo + logoW * 0.5f, coreY + topH * 0.5f), 74.0f * scale, 1.0f);
    else sb_detail::DrawFallbackCrest(dl, ImVec2(xHLogo + logoW * 0.5f, coreY + topH * 0.5f), 74.0f * scale, g_sb.home.abbrev, g_sb.home.secondary);

    // Score burst overlay (+1 / +2 / +3)
    if (g_sb.burstSide != 0) {
        const double be = now - g_sb.burstStart;
        if (be >= g_sb.burstDur) {
            g_sb.burstSide = 0;
        } else {
            float bAlpha = 1.0f;
            float bScale = 1.0f;
            if (be < 0.22) {
                const float t = static_cast<float>(be / 0.22);
                bAlpha = t;
                bScale = 1.42f - 0.42f * sb_detail::EaseOutBack(t);
            } else if (be > g_sb.burstDur - 0.25) {
                bAlpha = static_cast<float>((g_sb.burstDur - be) / 0.25);
            }
            const float bx0 = (g_sb.burstSide == 1) ? xAScore : xHScore;
            const ImU32 bCol = (g_sb.burstSide == 1) ? g_sb.away.primary : g_sb.home.primary;
            dl->AddRectFilledMultiColor(
                ImVec2(bx0, coreY), ImVec2(bx0 + scoreW, coreY + topH),
                sb_detail::WithAlpha(sb_detail::Darken(bCol, 1.25f), bAlpha),
                sb_detail::WithAlpha(bCol, bAlpha),
                sb_detail::WithAlpha(bCol, bAlpha),
                sb_detail::WithAlpha(sb_detail::Darken(bCol, 0.85f), bAlpha)
            );
            char bTxt[12];
            std::snprintf(bTxt, sizeof(bTxt), "+%d", g_sb.burstPts);
            sb_detail::DrawCenteredText(dl, wideFont, 48.0f * scale * bScale,
                                        ImVec2(bx0 + scoreW * 0.5f, coreY + topH * 0.5f),
                                        sb_detail::WithAlpha(IM_COL32(255, 255, 255, 255), bAlpha), bTxt);
        }
    }

    // Subtle crisp top border around core top row
    dl->AddRect(ImVec2(coreX, coreY), ImVec2(coreX + coreW, coreY + topH),
                IM_COL32(255, 255, 255, 52), rad, ImDrawFlags_RoundCornersTop, 1.0f);

    // ================== BOTTOM SUB-STRIP (34px) ==================
    const float subY = coreY + topH;
    dl->AddRectFilled(ImVec2(coreX, subY), ImVec2(coreX + coreW, subY + subH),
                      IM_COL32(11, 13, 18, 255), rad, ImDrawFlags_RoundCornersBottom);
    dl->AddRectFilled(ImVec2(xClock, subY), ImVec2(xClock + clockW, subY + subH), IM_COL32(15, 19, 26, 255));
    dl->AddLine(ImVec2(xClock, subY), ImVec2(xClock, subY + subH), IM_COL32(255, 255, 255, 28), 1.0f);
    dl->AddLine(ImVec2(xHScore, subY), ImVec2(xHScore, subY + subH), IM_COL32(255, 255, 255, 28), 1.0f);
    dl->AddRect(ImVec2(coreX, subY), ImVec2(coreX + coreW, subY + subH),
                IM_COL32(255, 255, 255, 52), rad, ImDrawFlags_RoundCornersBottom, 1.0f);

    sb_detail::DrawCenteredText(dl, wideFont, 17.0f * scale, ImVec2(xALogo + logoW * 0.5f, subY + subH * 0.5f),
                                IM_COL32(243, 244, 246, 255), g_sb.away.abbrev[0] ? g_sb.away.abbrev : "AWY");
    sb_detail::DrawMetaBlock(dl, xAScore, scoreW, subY, subH, scale, g_sb.away.timeoutsLeft, g_sb.away.fouls, g_sb.away.inBonus);
    sb_detail::DrawPrimeSmile(dl, ImVec2(xClock + clockW * 0.5f, subY + subH * 0.52f), 84.0f * scale, 22.0f * scale, IM_COL32(248, 250, 252, 255));
    sb_detail::DrawMetaBlock(dl, xHScore, scoreW, subY, subH, scale, g_sb.home.timeoutsLeft, g_sb.home.fouls, g_sb.home.inBonus);
    sb_detail::DrawCenteredText(dl, wideFont, 17.0f * scale, ImVec2(xHLogo + logoW * 0.5f, subY + subH * 0.5f),
                                IM_COL32(243, 244, 246, 255), g_sb.home.abbrev[0] ? g_sb.home.abbrev : "HME");
}
