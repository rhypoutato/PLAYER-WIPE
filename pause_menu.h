#pragma once

#include "imgui.h"
#include "player_wipe.h"
#include "scorebug.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

// Option A3: Flat 2D NBA 2K27 MyNBA Pause Menu (Angled Broadcast Split + Red Active Tile)
// Zero blur, zero FBOs, 720p/1080p/20:9 touch-ready. Fully covers stock sidebar, VC bar, and QUIT GAME.
struct PauseMenuCallbacks {
    void (*onResume)();
    void (*onTimeout)();
    void (*onOpenSubs)();
    void (*onOpenOptions)();
    void (*onOpenCamera)();
    void (*onQuit)();
};

struct PauseMenuState {
    bool   open       = false;
    bool   dismissed  = false; // user tapped Options/Camera/Quit to reveal stock menu for this pause
    bool   touchDown  = false; // tracks DOWN->UP/MOVE consumption so stock buttons never receive stray touches
    int    activeTile = 0;     // 0=Timeout, 1=Game Stats, 2=Subs, 3=Options, 4=Camera, 5=Quit
    bool   showStats  = false; // live Team Stats card on open right arena
    double openedAt   = 0.0;
};

inline PauseMenuState g_pauseMenu = {};

inline void PauseMenu_ResetDismiss() {
    g_pauseMenu.dismissed = false;
    g_pauseMenu.showStats = false;
    g_pauseMenu.touchDown = false;
}

namespace pause_detail {

struct A3Layout {
    float sw = 0, sh = 0, s = 1;
    float topH = 64, topW = 510, botW = 456;
    float padX = 24, boxY0 = 84, boxH = 74;
    float gridY0 = 176, gridW = 400, gap = 14, tileW = 193, tileH = 112;
    float resY0 = 560, resH = 54;
    float qgW = 370, qgH = 88;
};

inline A3Layout ComputeA3(float sw, float sh) {
    A3Layout L{};
    L.sw = sw; L.sh = sh;
    L.s = std::clamp(sh / 720.0f, 0.55f, 1.85f);
    const float s = L.s;
    L.topH  = 64.0f * s;
    // Wide enough at both top and bottom to completely cover the stock 2K20 sidebar (~448*s max)
    L.topW  = std::min(sw * 0.42f, 520.0f * s);
    L.botW  = std::min(sw * 0.37f, 464.0f * s);
    L.padX  = 22.0f * s;
    L.gridW = L.botW - L.padX * 2.0f - 12.0f * s;
    L.gap   = 14.0f * s;
    L.boxY0 = L.topH + 18.0f * s;
    L.boxH  = 70.0f * s;
    L.resH  = 54.0f * s;
    L.resY0 = sh - 24.0f * s - L.resH;
    L.gridY0 = L.boxY0 + L.boxH + 18.0f * s;
    const float availH = L.resY0 - 20.0f * s - L.gridY0;
    L.tileW = (L.gridW - L.gap) * 0.5f;
    L.tileH = std::max(72.0f * s, (availH - L.gap * 2.0f) / 3.0f);
    L.qgW   = 370.0f * s;
    L.qgH   = 88.0f * s;
    return L;
}

inline bool InLeftPanel(const A3Layout& L, float tx, float ty) {
    if (ty <= L.topH) return true;
    const float t = std::clamp((ty - L.topH) / std::max(1.0f, L.sh - L.topH), 0.0f, 1.0f);
    const float edgeX = L.topW + (L.botW - L.topW) * t + 10.0f * L.s;
    return tx <= edgeX;
}

inline bool InQuitBadge(const A3Layout& L, float tx, float ty) {
    return tx >= L.sw - L.qgW && ty >= L.sh - L.qgH;
}

inline void DrawTileIcon(ImDrawList* dl, int idx, ImVec2 c, float r, ImU32 col, float th) {
    switch (idx) {
        case 0: // Timeout (stopwatch)
            dl->AddCircle(ImVec2(c.x, c.y + r * 0.08f), r * 0.68f, col, 24, th);
            dl->AddLine(ImVec2(c.x - r * 0.24f, c.y - r * 0.72f), ImVec2(c.x + r * 0.24f, c.y - r * 0.72f), col, th * 1.1f);
            dl->AddLine(ImVec2(c.x, c.y - r * 0.60f), ImVec2(c.x, c.y - r * 0.72f), col, th);
            dl->AddLine(ImVec2(c.x, c.y + r * 0.08f), ImVec2(c.x, c.y - r * 0.30f), col, th);
            dl->AddLine(ImVec2(c.x, c.y + r * 0.08f), ImVec2(c.x + r * 0.28f, c.y + r * 0.22f), col, th);
            break;
        case 1: // Game Stats (bar chart)
            dl->AddRectFilled(ImVec2(c.x - r * 0.56f, c.y + r * 0.14f), ImVec2(c.x - r * 0.26f, c.y + r * 0.62f), col, 2.0f);
            dl->AddRectFilled(ImVec2(c.x - r * 0.14f, c.y - r * 0.22f), ImVec2(c.x + r * 0.16f, c.y + r * 0.62f), col, 2.0f);
            dl->AddRectFilled(ImVec2(c.x + r * 0.28f, c.y - r * 0.56f), ImVec2(c.x + r * 0.58f, c.y + r * 0.62f), col, 2.0f);
            dl->AddLine(ImVec2(c.x - r * 0.68f, c.y + r * 0.66f), ImVec2(c.x + r * 0.68f, c.y + r * 0.66f), col, th * 0.9f);
            break;
        case 2: // Subs (swap arrows)
            dl->AddLine(ImVec2(c.x - r * 0.58f, c.y - r * 0.22f), ImVec2(c.x + r * 0.54f, c.y - r * 0.22f), col, th * 1.1f);
            dl->AddLine(ImVec2(c.x + r * 0.26f, c.y - r * 0.48f), ImVec2(c.x + r * 0.56f, c.y - r * 0.22f), col, th * 1.1f);
            dl->AddLine(ImVec2(c.x + r * 0.26f, c.y + r * 0.04f), ImVec2(c.x + r * 0.56f, c.y - r * 0.22f), col, th * 1.1f);
            dl->AddLine(ImVec2(c.x + r * 0.58f, c.y + r * 0.24f), ImVec2(c.x - r * 0.54f, c.y + r * 0.24f), col, th * 1.1f);
            dl->AddLine(ImVec2(c.x - r * 0.26f, c.y - r * 0.02f), ImVec2(c.x - r * 0.56f, c.y + r * 0.24f), col, th * 1.1f);
            dl->AddLine(ImVec2(c.x - r * 0.26f, c.y + r * 0.50f), ImVec2(c.x - r * 0.56f, c.y + r * 0.24f), col, th * 1.1f);
            break;
        case 3: // Options (gear)
            dl->AddCircle(c, r * 0.52f, col, 16, th * 1.15f);
            dl->AddCircle(c, r * 0.22f, col, 16, th);
            for (int k = 0; k < 8; ++k) {
                const float a = k * 0.785398f;
                dl->AddLine(ImVec2(c.x + std::cos(a) * r * 0.52f, c.y + std::sin(a) * r * 0.52f),
                            ImVec2(c.x + std::cos(a) * r * 0.74f, c.y + std::sin(a) * r * 0.74f), col, th * 1.3f);
            }
            break;
        case 4: // Camera (aperture ring)
            dl->AddCircle(c, r * 0.66f, col, 24, th * 1.1f);
            dl->AddCircle(c, r * 0.28f, col, 16, th);
            for (int k = 0; k < 6; ++k) {
                const float a = k * 1.047198f;
                dl->AddLine(ImVec2(c.x + std::cos(a) * r * 0.28f, c.y + std::sin(a) * r * 0.28f),
                            ImVec2(c.x + std::cos(a + 0.55f) * r * 0.64f, c.y + std::sin(a + 0.55f) * r * 0.64f), col, th * 0.85f);
            }
            break;
        default: // Quit (door + arrow)
            dl->AddRect(ImVec2(c.x - r * 0.58f, c.y - r * 0.62f), ImVec2(c.x + r * 0.14f, c.y + r * 0.62f), col, 2.0f, 0, th);
            dl->AddLine(ImVec2(c.x - r * 0.10f, c.y), ImVec2(c.x + r * 0.66f, c.y), col, th * 1.15f);
            dl->AddLine(ImVec2(c.x + r * 0.38f, c.y - r * 0.28f), ImVec2(c.x + r * 0.68f, c.y), col, th * 1.15f);
            dl->AddLine(ImVec2(c.x + r * 0.38f, c.y + r * 0.28f), ImVec2(c.x + r * 0.68f, c.y), col, th * 1.15f);
            break;
    }
}

} // namespace pause_detail

// Consumes DOWN, UP, and MOVE across the entire left panel, top bar, and bottom-right badge
// so hidden stock NBA 2K20 sidebar/VC/QUIT buttons never receive stray touches.
inline bool PauseMenu_HandleTouch(float tx, float ty, int action, const PauseMenuCallbacks& cb) {
    if (!g_sb.isPaused || !g_cfg.pauseMenu || g_pauseMenu.dismissed) {
        g_pauseMenu.touchDown = false;
        return false;
    }
    if (g_subMenu.open || g_modMenu.open) {
        g_pauseMenu.touchDown = false;
        return false;
    }

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    if (sz.x <= 10.0f || sz.y <= 10.0f) return false;
    const pause_detail::A3Layout L = pause_detail::ComputeA3(sz.x, sz.y);

    const bool insideCover = pause_detail::InLeftPanel(L, tx, ty) || pause_detail::InQuitBadge(L, tx, ty);

    if (action == 1 || action == 3) { // UP or CANCEL
        const bool eat = g_pauseMenu.touchDown || insideCover;
        g_pauseMenu.touchDown = false;
        return (action == 3) ? false : eat;
    }
    if (action == 2) { // MOVE
        return g_pauseMenu.touchDown || insideCover;
    }
    if (action != 0) return false;

    // ACTION_DOWN
    if (!insideCover) return false;
    g_pauseMenu.touchDown = true;

    // RESUME pill button (bottom of left panel)
    if (tx >= L.padX && tx <= L.padX + L.gridW && ty >= L.resY0 && ty <= L.resY0 + L.resH) {
        g_pauseMenu.showStats = false;
        g_pauseMenu.dismissed = true;
        if (cb.onResume) cb.onResume();
        return true;
    }

    // 2x3 Tile Grid (Timeout, Game Stats, Subs, Options, Camera, Quit)
    for (int i = 0; i < 6; ++i) {
        const int col = i % 2;
        const int row = i / 2;
        const float x0 = L.padX + col * (L.tileW + L.gap);
        const float y0 = L.gridY0 + row * (L.tileH + L.gap);
        if (tx >= x0 && tx <= x0 + L.tileW && ty >= y0 && ty <= y0 + L.tileH) {
            g_pauseMenu.activeTile = i;
            if (i == 0) {
                if (cb.onTimeout) cb.onTimeout();
            } else if (i == 1) {
                g_pauseMenu.showStats = !g_pauseMenu.showStats;
            } else if (i == 2) {
                g_pauseMenu.showStats = false;
                if (cb.onOpenSubs) cb.onOpenSubs();
            } else if (i == 3) {
                g_pauseMenu.showStats = false;
                g_pauseMenu.dismissed = true;
                if (cb.onOpenOptions) cb.onOpenOptions();
            } else if (i == 4) {
                g_pauseMenu.showStats = false;
                g_pauseMenu.dismissed = true;
                if (cb.onOpenCamera) cb.onOpenCamera();
            } else if (i == 5) {
                g_pauseMenu.showStats = false;
                g_pauseMenu.dismissed = true;
                if (cb.onQuit) cb.onQuit();
            }
            return true;
        }
    }

    // Swallow all other touches inside covered areas (top bar, matchup box, panel background, bottom-right badge)
    return true;
}

inline void PauseMenu_Draw(const CachedTexture& awayLogo, const CachedTexture& homeLogo) {
    if (!g_sb.isPaused) {
        g_pauseMenu.open = false;
        g_pauseMenu.dismissed = false;
        g_pauseMenu.showStats = false;
        g_pauseMenu.touchDown = false;
        return;
    }
    if (g_pauseMenu.dismissed || g_subMenu.open || g_modMenu.open) return;

    g_pauseMenu.open = true;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    if (!dl) return;
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    if (sz.x <= 10.0f || sz.y <= 10.0f) return;

    const pause_detail::A3Layout L = pause_detail::ComputeA3(sz.x, sz.y);
    const float s = L.s;
    ImFont* cf = g_sbCondFont ? g_sbCondFont : ImGui::GetFont();
    ImFont* wf = g_sbWideFont ? g_sbWideFont : cf;

    const ImU32 kRed    = IM_COL32(224, 52, 62, 255);
    const ImU32 kWhite  = IM_COL32(248, 250, 255, 255);
    const ImU32 kMuted  = IM_COL32(182, 190, 206, 255);
    const ImU32 kPanel  = IM_COL32(16, 20, 27, 252);
    const ImU32 kTileBg = IM_COL32(28, 33, 42, 252);
    const ImU32 kBorder = IM_COL32(255, 255, 255, 48);

    // Subtle matte dark scrim over the live frozen 3D court (right open arena)
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(L.sw, L.sh), IM_COL32(8, 10, 14, 118));

    // Angled matte graphite left panel completely covering the stock 2K20 sidebar
    const ImVec2 pTL(0, L.topH);
    const ImVec2 pTR(L.topW, L.topH);
    const ImVec2 pBR(L.botW, L.sh);
    const ImVec2 pBL(0, L.sh);
    dl->AddQuadFilled(pTL, pTR, pBR, pBL, kPanel);

    // Crisp diagonal crimson accent stripe separating panel from open 3D arena
    const float stW = 8.0f * s;
    dl->AddQuadFilled(ImVec2(L.topW, L.topH), ImVec2(L.topW + stW, L.topH),
                      ImVec2(L.botW + stW, L.sh), ImVec2(L.botW, L.sh), kRed);

    // Full-width dark top header bar (covers stock VC counter completely)
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(L.sw, L.topH), IM_COL32(18, 22, 30, 254));
    dl->AddRectFilled(ImVec2(0, L.topH - 3.0f * s), ImVec2(L.sw, L.topH), IM_COL32(255, 255, 255, 34));
    dl->AddRectFilled(ImVec2(0, L.topH - 3.0f * s), ImVec2(L.topW + stW, L.topH), kRed);

    // Top bar brand: MyNBA (left)
    const float tagFs = 28.0f * s;
    dl->AddText(wf, tagFs, ImVec2(L.padX, (L.topH - tagFs) * 0.5f), kWhite, "MyNBA");

    // Top bar team-colored score blocks + QTR / TIME (right-aligned from center, zero overlap)
    char aSc[12], hSc[12], qStr[8], clkStr[16];
    std::snprintf(aSc, sizeof(aSc), "%d", g_sb.away.score);
    std::snprintf(hSc, sizeof(hSc), "%d", g_sb.home.score);
    sb_detail::FormatQuarter(g_sb.quarter, qStr, sizeof(qStr));
    if (g_sb.hasClock) sb_detail::FormatClock(g_sb.clockSec, clkStr, sizeof(clkStr));
    else std::snprintf(clkStr, sizeof(clkStr), "0:00");

    const float blkH = L.topH - 12.0f * s;
    const float blkY = 6.0f * s;
    const float blkW = 148.0f * s;
    const float lSz  = 34.0f * s;
    const float infoW = 186.0f * s;
    const float scoreX0 = std::max(L.topW * 0.90f, L.sw - L.padX - infoW - blkW * 2.0f - 14.0f * s);
    const ImU32 awayCol = (g_sb.away.primary & 0x00FFFFFFu) ? (g_sb.away.primary | 0xFF000000u) : IM_COL32(60, 42, 118, 255);
    const ImU32 homeCol = (g_sb.home.primary & 0x00FFFFFFu) ? (g_sb.home.primary | 0xFF000000u) : IM_COL32(178, 34, 48, 255);

    // Away score block
    dl->AddRectFilled(ImVec2(scoreX0, blkY), ImVec2(scoreX0 + blkW, blkY + blkH), awayCol, 3.0f * s);
    if (awayLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, awayLogo, scoreX0 + blkW - lSz * 0.5f - 8.0f * s, L.topH * 0.5f, lSz, 1.0f);
    dl->AddText(cf, 22.0f * s, ImVec2(scoreX0 + 12.0f * s, (L.topH - 22.0f * s) * 0.5f), kWhite, g_sb.away.abbrev[0] ? g_sb.away.abbrev : "AWY");
    sb_detail::DrawCenteredText(dl, cf, 30.0f * s, ImVec2(scoreX0 + blkW * 0.54f, L.topH * 0.5f), kWhite, aSc);

    // Home score block
    const float hX0 = scoreX0 + blkW + 6.0f * s;
    dl->AddRectFilled(ImVec2(hX0, blkY), ImVec2(hX0 + blkW, blkY + blkH), homeCol, 3.0f * s);
    if (homeLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, homeLogo, hX0 + lSz * 0.5f + 8.0f * s, L.topH * 0.5f, lSz, 1.0f);
    sb_detail::DrawCenteredText(dl, cf, 30.0f * s, ImVec2(hX0 + blkW * 0.46f, L.topH * 0.5f), kWhite, hSc);
    const char* hAb = g_sb.home.abbrev[0] ? g_sb.home.abbrev : "HME";
    const float hAbW = cf->CalcTextSizeA(22.0f * s, FLT_MAX, 0.0f, hAb).x;
    dl->AddText(cf, 22.0f * s, ImVec2(hX0 + blkW - 12.0f * s - hAbW, (L.topH - 22.0f * s) * 0.5f), kWhite, hAb);

    // QTR & TIME
    const float ix = hX0 + blkW + 22.0f * s;
    dl->AddText(cf, 13.0f * s, ImVec2(ix, 11.0f * s), kMuted, "QTR");
    dl->AddText(cf, 26.0f * s, ImVec2(ix, 26.0f * s), kWhite, qStr);
    dl->AddText(cf, 13.0f * s, ImVec2(ix + 74.0f * s, 11.0f * s), kMuted, "TIME");
    dl->AddText(cf, 26.0f * s, ImVec2(ix + 74.0f * s, 26.0f * s), kWhite, clkStr);

    // Mini matchup box at top of left panel
    dl->AddRectFilled(ImVec2(L.padX, L.boxY0), ImVec2(L.padX + L.gridW, L.boxY0 + L.boxH), IM_COL32(24, 29, 38, 252), 6.0f * s);
    dl->AddRect(ImVec2(L.padX, L.boxY0), ImVec2(L.padX + L.gridW, L.boxY0 + L.boxH), kBorder, 6.0f * s, 0, 1.1f);
    const float mCy = L.boxY0 + L.boxH * 0.5f;
    if (awayLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, awayLogo, L.padX + 34.0f * s, mCy, 38.0f * s, 1.0f);
    char midScore[32];
    std::snprintf(midScore, sizeof(midScore), "%d - %d", g_sb.away.score, g_sb.home.score);
    sb_detail::DrawCenteredText(dl, cf, 30.0f * s, ImVec2(L.padX + 108.0f * s, mCy), kWhite, midScore);
    if (homeLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, homeLogo, L.padX + 182.0f * s, mCy, 38.0f * s, 1.0f);
    dl->AddLine(ImVec2(L.padX + 216.0f * s, L.boxY0 + 14.0f * s), ImVec2(L.padX + 216.0f * s, L.boxY0 + L.boxH - 14.0f * s), kBorder, 1.0f);

    char fStr[24], tStr[24];
    std::snprintf(fStr, sizeof(fStr), "%d-%d", g_sb.away.fouls, g_sb.home.fouls);
    std::snprintf(tStr, sizeof(tStr), "%d-%d", g_sb.away.timeoutsLeft, g_sb.home.timeoutsLeft);
    sb_detail::DrawCenteredText(dl, cf, 13.0f * s, ImVec2(L.padX + 266.0f * s, L.boxY0 + 22.0f * s), kMuted, "FOULS");
    sb_detail::DrawCenteredText(dl, cf, 22.0f * s, ImVec2(L.padX + 266.0f * s, L.boxY0 + 46.0f * s), kWhite, fStr);
    sb_detail::DrawCenteredText(dl, cf, 13.0f * s, ImVec2(L.padX + 340.0f * s, L.boxY0 + 22.0f * s), kMuted, "TO");
    sb_detail::DrawCenteredText(dl, cf, 22.0f * s, ImVec2(L.padX + 340.0f * s, L.boxY0 + 46.0f * s), kWhite, tStr);

    // 2x3 flat touch-tile grid with white icons and crimson active tile
    static const char* kLabels[6] = { "TIMEOUT", "GAME STATS", "SUBS", "OPTIONS", "CAMERA", "QUIT GAME" };
    for (int i = 0; i < 6; ++i) {
        const int col = i % 2;
        const int row = i / 2;
        const bool act = (i == g_pauseMenu.activeTile);
        const float x0 = L.padX + col * (L.tileW + L.gap);
        const float y0 = L.gridY0 + row * (L.tileH + L.gap);
        const float x1 = x0 + L.tileW;
        const float y1 = y0 + L.tileH;
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), act ? kRed : kTileBg, 7.0f * s);
        dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), act ? IM_COL32(255, 255, 255, 110) : kBorder, 7.0f * s, 0, 1.2f);
        pause_detail::DrawTileIcon(dl, i, ImVec2((x0 + x1) * 0.5f, y0 + L.tileH * 0.40f), L.tileH * 0.23f, kWhite, 2.7f * s);
        const float lFs = sb_detail::FitFontSize(cf, 19.0f * s, 13.0f * s, kLabels[i], L.tileW - 14.0f * s);
        sb_detail::DrawCenteredText(dl, cf, lFs, ImVec2((x0 + x1) * 0.5f, y1 - 21.0f * s), kWhite, kLabels[i]);
    }

    // Wide crimson RESUME pill across bottom of left panel
    dl->AddRectFilled(ImVec2(L.padX, L.resY0), ImVec2(L.padX + L.gridW, L.resY0 + L.resH), kRed, L.resH * 0.5f);
    sb_detail::DrawCenteredText(dl, cf, 24.0f * s, ImVec2(L.padX + L.gridW * 0.5f, L.resY0 + L.resH * 0.5f), kWhite, "RESUME");

    // Live Team / Assoc Stats card on the open right arena when Game Stats is toggled
    if (g_pauseMenu.showStats) {
        const float px0 = L.topW + 34.0f * s;
        const float pw  = std::min(L.sw - px0 - 30.0f * s, 600.0f * s);
        const float ph  = 176.0f * s;
        const float py0 = (L.sh - L.qgH - L.topH - ph) * 0.5f + L.topH;
        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + ph), IM_COL32(16, 20, 27, 242), 8.0f * s);
        dl->AddRect(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + ph), IM_COL32(255, 255, 255, 65), 8.0f * s, 0, 1.2f);
        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + 3.0f * s), kRed);

        char row1[96], row2[96], row3[96];
        std::snprintf(row1, sizeof(row1), "%s  %d  -  %d  %s   |   FOULS: %d-%d   |   TO: %d-%d",
                      g_sb.away.abbrev, g_sb.away.score, g_sb.home.score, g_sb.home.abbrev,
                      g_sb.away.fouls, g_sb.home.fouls, g_sb.away.timeoutsLeft, g_sb.home.timeoutsLeft);
        if (g_assoc.valid) {
            std::snprintf(row2, sizeof(row2), "%s", g_assoc.footerBanner);
            std::snprintf(row3, sizeof(row3), "%s L5: %.1f PPG / %.1f OPP   |   %s L5: %.1f PPG / %.1f OPP",
                          g_sb.away.abbrev, g_assoc.away.l5Ppg, g_assoc.away.l5OppPpg,
                          g_sb.home.abbrev, g_assoc.home.l5Ppg, g_assoc.home.l5OppPpg);
        } else {
            std::snprintf(row2, sizeof(row2), "QUICK PLAY / EXHIBITION");
            std::snprintf(row3, sizeof(row3), "TAP SUBS, TIMEOUT, OR OPTIONS ON THE LEFT");
        }
        sb_detail::DrawCenteredText(dl, cf, 23.0f * s, ImVec2(px0 + pw * 0.5f, py0 + 46.0f * s), kWhite, row1);
        sb_detail::DrawCenteredText(dl, cf, 21.0f * s, ImVec2(px0 + pw * 0.5f, py0 + 92.0f * s), kRed, row2);
        sb_detail::DrawCenteredText(dl, cf, 19.0f * s, ImVec2(px0 + pw * 0.5f, py0 + 136.0f * s), kMuted, row3);
    }

    // Bottom-right matte angled badge covering the stock QUIT GAME button completely
    dl->AddRectFilled(ImVec2(L.sw - L.qgW, L.sh - L.qgH), ImVec2(L.sw, L.sh), IM_COL32(14, 18, 25, 252), 6.0f * s, ImDrawFlags_RoundCornersTopLeft);
    dl->AddLine(ImVec2(L.sw - L.qgW, L.sh - L.qgH), ImVec2(L.sw, L.sh - L.qgH), kRed, 2.2f * s);
    sb_detail::DrawCenteredText(dl, wf, 21.0f * s, ImVec2(L.sw - L.qgW * 0.5f, L.sh - L.qgH * 0.5f), kWhite, "2K27 PAUSE");
}