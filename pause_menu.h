#pragma once

#include "imgui.h"
#include "player_wipe.h"
#include "scorebug.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

// Flat 2D NBA 2K27 MyNBA Pause Menu overlay (zero blur, zero FBOs, 720p touch-ready)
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
    bool   dismissed  = false; // user tapped to reveal stock pause menu for this pause
    int    activeTile = 1;     // 0=Timeout, 1=Game Stats, 2=Subs, 3=Options, 4=Camera, 5=Quit
    int    subItem    = 0;     // highlighted item in dropdown under activeTile
    bool   showStats  = false; // compact inline team/game stats view
    int    statsTab   = 0;     // 0=Team Stats, 1=Box Score
    double openedAt   = 0.0;
};

inline PauseMenuState g_pauseMenu = {};

inline void PauseMenu_ResetDismiss() {
    g_pauseMenu.dismissed = false;
    g_pauseMenu.showStats = false;
}

inline bool PauseMenu_HandleTouch(float tx, float ty, int action, const PauseMenuCallbacks& cb) {
    if (!g_sb.isPaused || !g_cfg.pauseMenu || g_pauseMenu.dismissed) return false;
    if (g_subMenu.open || g_modMenu.open) return false;
    if (action != 0) return false; // ACTION_DOWN only

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    const float sw = sz.x, sh = sz.y;
    if (sw <= 10.0f || sh <= 10.0f) return false;
    const float s = std::clamp(sh / 720.0f, 0.55f, 1.85f);

    const float railW = 104.0f * s;
    const float topH  = 64.0f * s;

    // RESUME / CLOSE button on left rail bottom
    if (tx >= 0.0f && tx <= railW + 54.0f * s && ty >= sh - 110.0f * s && ty <= sh) {
        g_pauseMenu.showStats = false;
        g_pauseMenu.dismissed = true;
        if (cb.onResume) cb.onResume();
        return true;
    }

    // Tile strip geometry (6 square tiles)
    const float tileGap = 14.0f * s;
    const float stripX0 = railW + 24.0f * s;
    const float stripW  = std::min(sw - stripX0 - 24.0f * s, 960.0f * s);
    const float tileW   = (stripW - tileGap * 5.0f) / 6.0f;
    const float tileH   = tileW * 0.92f;
    const float tileY0  = topH + 18.0f * s;

    // Check dropdown items under active tile first
    if (g_pauseMenu.activeTile == 1) {
        const float dx0 = stripX0 + 1 * (tileW + tileGap);
        const float dy0 = tileY0 + tileH + 4.0f * s;
        const float itemH = 38.0f * s;
        if (tx >= dx0 && tx <= dx0 + tileW + 18.0f * s && ty >= dy0 && ty <= dy0 + itemH * 2.0f) {
            g_pauseMenu.subItem = (ty < dy0 + itemH) ? 0 : 1;
            g_pauseMenu.statsTab = g_pauseMenu.subItem;
            g_pauseMenu.showStats = true;
            return true;
        }
    }

    // Check tile taps
    if (ty >= tileY0 && ty <= tileY0 + tileH) {
        for (int i = 0; i < 6; ++i) {
            const float x0 = stripX0 + i * (tileW + tileGap);
            if (tx >= x0 && tx <= x0 + tileW) {
                g_pauseMenu.activeTile = i;
                g_pauseMenu.subItem = 0;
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
    }
    // Consume taps inside the left rail / top bar / stats panel so they don't hit hidden stock buttons
    if (tx <= railW || ty <= topH) return true;
    return false;
}

namespace pause_detail {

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

inline void PauseMenu_Draw(const CachedTexture& awayLogo, const CachedTexture& homeLogo) {
    if (!g_sb.isPaused) {
        g_pauseMenu.open = false;
        g_pauseMenu.dismissed = false;
        g_pauseMenu.showStats = false;
        return;
    }
    if (g_pauseMenu.dismissed || g_subMenu.open || g_modMenu.open) return;

    g_pauseMenu.open = true;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    if (!dl) return;
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    const float sw = sz.x, sh = sz.y;
    if (sw <= 10.0f || sh <= 10.0f) return;
    const float s = std::clamp(sh / 720.0f, 0.55f, 1.85f);
    ImFont* cf = g_sbCondFont ? g_sbCondFont : ImGui::GetFont();
    ImFont* wf = g_sbWideFont ? g_sbWideFont : cf;

    const ImU32 kGold   = IM_COL32(250, 204, 21, 255);
    const ImU32 kYellow = IM_COL32(255, 224, 28, 255);
    const ImU32 kWhite  = IM_COL32(250, 252, 255, 255);
    const ImU32 kInk    = IM_COL32(14, 18, 24, 255);
    const ImU32 kRail   = IM_COL32(18, 22, 28, 246);
    const ImU32 kTileBg = IM_COL32(34, 38, 46, 236);

    // Subtle matte dark scrim over the live frozen 3D court (zero blur, zero FBOs)
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(sw, sh), IM_COL32(8, 10, 14, 118));

    const float railW = 104.0f * s;
    const float topH  = 64.0f * s;

    // Left vertical dark rail
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(railW, sh), kRail);
    dl->AddLine(ImVec2(railW, 0), ImVec2(railW, sh), IM_COL32(255, 255, 255, 42), 1.2f);

    // NBA logo on rail
    static bool s_nbaLoaded = false;
    static CachedTexture s_nbaTex{};
    if (!s_nbaLoaded) {
        s_nbaLoaded = true;
        s_nbaTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "nba_logo");
    }
    if (s_nbaTex.id != 0 && s_nbaTex.h > 0) {
        const float nh = 74.0f * s;
        const float nw = nh * (static_cast<float>(s_nbaTex.w) / static_cast<float>(s_nbaTex.h));
        dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(s_nbaTex.id)),
                     ImVec2((railW - nw) * 0.5f, sh - 178.0f * s),
                     ImVec2((railW + nw) * 0.5f, sh - 178.0f * s + nh),
                     ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 200));
    }

    // RESUME / CLOSE pill button
    dl->AddRectFilled(ImVec2(10.0f * s, sh - 82.0f * s), ImVec2(railW + 44.0f * s, sh - 36.0f * s),
                      IM_COL32(26, 30, 38, 248), 6.0f * s);
    dl->AddRect(ImVec2(10.0f * s, sh - 82.0f * s), ImVec2(railW + 44.0f * s, sh - 36.0f * s),
                IM_COL32(255, 255, 255, 95), 6.0f * s, 0, 1.2f);
    sb_detail::DrawCenteredText(dl, cf, 21.0f * s, ImVec2((railW + 54.0f * s) * 0.5f, sh - 59.0f * s), kWhite, "RESUME");

    // Top score header bar (matches MyNBA 2K27 look)
    const float hdrW = std::min(sw, 620.0f * s);
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(hdrW, topH), IM_COL32(18, 22, 30, 250));
    dl->AddRectFilled(ImVec2(0, topH - 3.0f * s), ImVec2(hdrW, topH), IM_COL32(255, 255, 255, 55));

    const float tagFs = 26.0f * s;
    dl->AddText(wf, tagFs, ImVec2(20.0f * s, (topH - tagFs) * 0.5f), kWhite, "MyNBA");

    float hx = 148.0f * s;
    const float lSz = 38.0f * s;
    if (awayLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, awayLogo, hx + lSz * 0.5f, topH * 0.5f, lSz, 1.0f);
    hx += lSz + 10.0f * s;
    char aSc[12], hSc[12], qStr[8], clkStr[16];
    std::snprintf(aSc, sizeof(aSc), "%d", g_sb.away.score);
    std::snprintf(hSc, sizeof(hSc), "%d", g_sb.home.score);
    sb_detail::FormatQuarter(g_sb.quarter, qStr, sizeof(qStr));
    if (g_sb.hasClock) sb_detail::FormatClock(g_sb.clockSec, clkStr, sizeof(clkStr));
    else std::snprintf(clkStr, sizeof(clkStr), "0:00");

    const float scFs = 34.0f * s;
    dl->AddText(cf, scFs, ImVec2(hx, (topH - scFs) * 0.5f), kWhite, aSc);
    hx += cf->CalcTextSizeA(scFs, FLT_MAX, 0.0f, aSc).x + 22.0f * s;
    if (homeLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, homeLogo, hx + lSz * 0.5f, topH * 0.5f, lSz, 1.0f);
    hx += lSz + 10.0f * s;
    dl->AddText(cf, scFs, ImVec2(hx, (topH - scFs) * 0.5f), kWhite, hSc);
    hx += cf->CalcTextSizeA(scFs, FLT_MAX, 0.0f, hSc).x + 34.0f * s;

    dl->AddLine(ImVec2(hx - 16.0f * s, 12.0f * s), ImVec2(hx - 16.0f * s, topH - 12.0f * s), IM_COL32(255, 255, 255, 45), 1.0f);
    dl->AddText(cf, 14.0f * s, ImVec2(hx, 10.0f * s), IM_COL32(180, 188, 204, 255), "QTR");
    dl->AddText(cf, 28.0f * s, ImVec2(hx + 2.0f * s, 26.0f * s), kWhite, qStr);
    hx += 74.0f * s;
    dl->AddText(cf, 14.0f * s, ImVec2(hx, 10.0f * s), IM_COL32(180, 188, 204, 255), "TIME");
    dl->AddText(cf, 28.0f * s, ImVec2(hx, 26.0f * s), kWhite, clkStr);

    // 6 Horizontal Square Touch Tiles
    static const char* kTileLabels[6] = { "Timeout", "Game Stats", "Subs", "Options", "Camera", "Quit" };
    const float tileGap = 14.0f * s;
    const float stripX0 = railW + 24.0f * s;
    const float stripW  = std::min(sw - stripX0 - 24.0f * s, 960.0f * s);
    const float tileW   = (stripW - tileGap * 5.0f) / 6.0f;
    const float tileH   = tileW * 0.92f;
    const float tileY0  = topH + 18.0f * s;

    for (int i = 0; i < 6; ++i) {
        const bool act = (i == g_pauseMenu.activeTile);
        const float x0 = stripX0 + i * (tileW + tileGap);
        const float y0 = tileY0;
        const float x1 = x0 + tileW;
        const float y1 = y0 + tileH;
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), act ? kWhite : kTileBg, 4.0f * s);
        dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), act ? kWhite : IM_COL32(255, 255, 255, 65), 4.0f * s, 0, 1.4f);

        pause_detail::DrawTileIcon(dl, i, ImVec2((x0 + x1) * 0.5f, y0 + tileH * 0.42f), tileH * 0.24f, kGold, 2.8f * s);
        const float lFs = sb_detail::FitFontSize(cf, 19.0f * s, 13.0f * s, kTileLabels[i], tileW - 14.0f * s);
        sb_detail::DrawCenteredText(dl, cf, lFs, ImVec2((x0 + x1) * 0.5f, y1 - 20.0f * s), act ? kInk : kWhite, kTileLabels[i]);
    }

    // Yellow-highlighted dropdown under active Game Stats tile
    if (g_pauseMenu.activeTile == 1) {
        const float dx0 = stripX0 + 1 * (tileW + tileGap);
        const float dx1 = dx0 + tileW + 18.0f * s;
        const float dy0 = tileY0 + tileH + 4.0f * s;
        const float itemH = 38.0f * s;
        static const char* kDrop[2] = { "Team Stats", "Box Score" };
        for (int k = 0; k < 2; ++k) {
            const bool sel = (g_pauseMenu.subItem == k);
            const float iy0 = dy0 + k * itemH;
            dl->AddRectFilled(ImVec2(dx0, iy0), ImVec2(dx1, iy0 + itemH), sel ? kYellow : IM_COL32(30, 34, 42, 245), 3.0f * s);
            sb_detail::DrawCenteredText(dl, cf, 20.0f * s, ImVec2((dx0 + dx1) * 0.5f, iy0 + itemH * 0.5f),
                                        sel ? kInk : kWhite, kDrop[k]);
        }
    }

    // Compact live Team / Assoc Stats panel when toggled
    if (g_pauseMenu.showStats) {
        const float px0 = stripX0 + 20.0f * s;
        const float py0 = tileY0 + tileH + 92.0f * s;
        const float pw  = std::min(stripW - 40.0f * s, 680.0f * s);
        const float ph  = 168.0f * s;
        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + ph), IM_COL32(20, 24, 32, 242), 6.0f * s);
        dl->AddRect(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + ph), IM_COL32(255, 255, 255, 70), 6.0f * s, 0, 1.2f);
        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + 3.0f * s), kYellow);

        char row1[96], row2[96], row3[96];
        std::snprintf(row1, sizeof(row1), "%s  %d  -  %d  %s   |   FOULS: %d - %d   |   TO: %d - %d",
                      g_sb.away.abbrev, g_sb.away.score, g_sb.home.score, g_sb.home.abbrev,
                      g_sb.away.fouls, g_sb.home.fouls, g_sb.away.timeoutsLeft, g_sb.home.timeoutsLeft);
        if (g_assoc.valid) {
            std::snprintf(row2, sizeof(row2), "%s", g_assoc.footerBanner);
            std::snprintf(row3, sizeof(row3), "%s L5: %.1f PPG / %.1f OPP   |   %s L5: %.1f PPG / %.1f OPP",
                          g_sb.away.abbrev, g_assoc.away.l5Ppg, g_assoc.away.l5OppPpg,
                          g_sb.home.abbrev, g_assoc.home.l5Ppg, g_assoc.home.l5OppPpg);
        } else {
            std::snprintf(row2, sizeof(row2), "QUICK PLAY / EXHIBITION");
            std::snprintf(row3, sizeof(row3), "TAP SUBS OR OPTIONS FOR LIVE CONTROLS");
        }
        sb_detail::DrawCenteredText(dl, cf, 24.0f * s, ImVec2(px0 + pw * 0.5f, py0 + 42.0f * s), kWhite, row1);
        sb_detail::DrawCenteredText(dl, cf, 22.0f * s, ImVec2(px0 + pw * 0.5f, py0 + 86.0f * s), kYellow, row2);
        sb_detail::DrawCenteredText(dl, cf, 20.0f * s, ImVec2(px0 + pw * 0.5f, py0 + 128.0f * s), IM_COL32(214, 222, 236, 255), row3);
    }
}