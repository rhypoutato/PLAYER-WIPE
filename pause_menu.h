#pragma once

#include "imgui.h"
#include "player_wipe.h"
#include "scorebug.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

// v27: NBA 2K27 Horizontal Top-Bar Pause Menu (1000025952.png style)
// - Paired with hooked_LayoutDrawWithOffset() in main.cpp to hide stock sidebar cleanly
// - Left-anchored dark slate MyNBA header bar + crimson accent line (NO duplicate scoreboard)
// - Tiles mirror the stock in-game pause nav (+ Timeout); dropdown rows open the stock menus
// - Bottom-left RESUME / BACK pill + full touch-eating while active
// Zero blur, zero FBOs, 720p/1080p/20:9 ready.
// Stock screens reachable from the pause nav
enum PauseItem {
    PI_SUBS, PI_COACH, PI_STATS, PI_REPLAY, PI_TOUCH, PI_TUTORIAL, PI_PHYSICAL,
    PI_CTRL_SETTINGS, PI_GAMEPLAY, PI_PRESENTATION, PI_SIDE, PI_SEB, PI_CAMERA, PI_COUNT
};

// One tile of the top nav: rows > 0 opens a dropdown, rows == 0 acts on tap
struct PauseTile {
    const char* label;
    int         icon;
    int         rows;
    const char* rowLabel[4];
    PauseItem   rowItem[4];
};
static constexpr int kPauseTiles = 8, kPauseVisible = 6;
static constexpr int kTileQuit = 0, kTileTimeout = 2, kTileStats = 3;
inline const PauseTile kPauseNav[kPauseTiles] = {
    { "Quit",           5, 0, {}, {} },
    { "Instant Replay", 6, 1, { "Watch Replay" }, { PI_REPLAY } },
    { "Timeout",        0, 0, {}, {} },
    { "Game Stats",     1, 0, {}, {} },
    { "Coaching",       2, 2, { "Substitutions", "Coach Settings" }, { PI_SUBS, PI_COACH } },
    { "Options",        3, 4, { "Gameplay", "Presentation", "Choose Side", "SEB Mods" },
                              { PI_GAMEPLAY, PI_PRESENTATION, PI_SIDE, PI_SEB } },
    { "Controller",     7, 4, { "Touch Controls", "Controller Tutorial", "Physical Controls", "Controller Settings" },
                              { PI_TOUCH, PI_TUTORIAL, PI_PHYSICAL, PI_CTRL_SETTINGS } },
    { "Camera",         4, 1, { "Change Camera" }, { PI_CAMERA } },
};

struct PauseMenuCallbacks {
    void (*onResume)();
    void (*onTimeout)();
    void (*onOpenItem)(PauseItem item);
    void (*onQuit)();
    void (*onOpenPause)();   // clickable top-left nba.png button
};

struct PauseMenuState {
    bool   open       = false;
    bool   dismissed  = false;
    bool   touchDown  = false;
    int    activeTile = 1;     // index into kPauseNav
    int    firstTile  = 0;     // leftmost tile on screen
    float  downX = 0, downY = 0;
    int    openTile   = -1;    // tile whose dropdown is showing
    // Clickable NBA logo pause button hitbox (replaces stock pause button hidden by Option B)
    bool   nbaBtnShown = false;
    float  nbaBtnX0 = 0, nbaBtnY0 = 0, nbaBtnX1 = 0, nbaBtnY1 = 0;
};

inline PauseMenuState g_pauseMenu = {};

inline void PauseMenu_ResetDismiss() {
    g_pauseMenu.dismissed = false;
    g_pauseMenu.openTile  = -1;
    g_pauseMenu.touchDown = false;
}

namespace pause_detail {

struct TopBarLayout {
    float sw = 0, sh = 0, s = 1;
    float hdrH = 82, hdrW = 536, railW = 106;
    float stripX0 = 160, stripY0 = 106, gap = 16;
    float tileW = 144, tileH = 116, lift = 15;
    float ddRowH = 35, ddGap = 3;
};

inline TopBarLayout ComputeTopBar(float sw, float sh) {
    TopBarLayout L{};
    L.sw = sw; L.sh = sh;
    L.s  = std::clamp(sh / 720.0f, 0.55f, 1.85f);
    const float s = L.s;
    L.hdrH    = 82.0f * s;
    L.hdrW    = std::min(sw * 0.62f, 536.0f * s);
    L.railW   = 106.0f * s;
    L.gap     = 16.0f * s;
    L.stripX0 = 160.0f * s;
    L.stripY0 = 106.0f * s;
    L.tileW   = std::min(144.0f * s, (sw - L.stripX0 - 24.0f * s - L.gap * (kPauseVisible - 1)) / kPauseVisible);
    L.tileH   = 116.0f * s;
    L.lift    = 15.0f * s;
    L.ddRowH  = 35.0f * s;
    L.ddGap   = 3.0f * s;
    return L;
}

// Screen rect of a tile; the selected one is raised
inline void TileRect(const TopBarLayout& L, int idx, float& x0, float& y0, float& x1, float& y1) {
    x0 = L.stripX0 + (idx - g_pauseMenu.firstTile) * (L.tileW + L.gap);
    y0 = L.stripY0 - (idx == g_pauseMenu.activeTile ? L.lift : 0.0f);
    x1 = x0 + L.tileW;
    y1 = y0 + L.tileH;
}

inline void DropdownRect(const TopBarLayout& L, int tile, float& x0, float& y0, float& w) {
    float tx0, ty0, tx1, ty1;
    TileRect(L, tile, tx0, ty0, tx1, ty1);
    w  = L.tileW;
    x0 = tx0;
    y0 = ty1 + 3.0f * L.s;
}

inline void SelectTile(int i) {
    g_pauseMenu.activeTile = std::clamp(i, 0, kPauseTiles - 1);
    g_pauseMenu.firstTile  = std::clamp(g_pauseMenu.firstTile, g_pauseMenu.activeTile - kPauseVisible + 1, g_pauseMenu.activeTile);
    g_pauseMenu.openTile   = kPauseNav[g_pauseMenu.activeTile].rows > 0 ? g_pauseMenu.activeTile : -1;
}

inline void DrawTileIcon(ImDrawList* dl, int idx, ImVec2 c, float r, ImU32 col, float th) {
    switch (idx) {
        case 0: // Timeout (stopwatch)
            dl->AddCircle(ImVec2(c.x, c.y + r * 0.08f), r * 0.68f, col, 24, th);
            dl->AddLine(ImVec2(c.x - r * 0.28f, c.y - r * 0.72f), ImVec2(c.x + r * 0.28f, c.y - r * 0.72f), col, th * 1.25f);
            dl->AddLine(ImVec2(c.x, c.y - r * 0.58f), ImVec2(c.x, c.y - r * 0.72f), col, th * 1.1f);
            dl->AddLine(ImVec2(c.x, c.y + r * 0.08f), ImVec2(c.x, c.y - r * 0.34f), col, th * 1.1f);
            dl->AddLine(ImVec2(c.x, c.y + r * 0.08f), ImVec2(c.x + r * 0.30f, c.y + r * 0.24f), col, th * 1.1f);
            break;
        case 1: // Game Stats (bar chart)
            dl->AddRectFilled(ImVec2(c.x - r * 0.58f, c.y + r * 0.12f), ImVec2(c.x - r * 0.24f, c.y + r * 0.64f), col, 2.0f);
            dl->AddRectFilled(ImVec2(c.x - r * 0.16f, c.y - r * 0.24f), ImVec2(c.x + r * 0.18f, c.y + r * 0.64f), col, 2.0f);
            dl->AddRectFilled(ImVec2(c.x + r * 0.26f, c.y - r * 0.58f), ImVec2(c.x + r * 0.60f, c.y + r * 0.64f), col, 2.0f);
            dl->AddLine(ImVec2(c.x - r * 0.70f, c.y + r * 0.68f), ImVec2(c.x + r * 0.70f, c.y + r * 0.68f), col, th);
            break;
        case 2: // Subs (swap arrows)
            dl->AddLine(ImVec2(c.x - r * 0.60f, c.y - r * 0.24f), ImVec2(c.x + r * 0.56f, c.y - r * 0.24f), col, th * 1.2f);
            dl->AddLine(ImVec2(c.x + r * 0.24f, c.y - r * 0.52f), ImVec2(c.x + r * 0.58f, c.y - r * 0.24f), col, th * 1.2f);
            dl->AddLine(ImVec2(c.x + r * 0.24f, c.y + r * 0.04f), ImVec2(c.x + r * 0.58f, c.y - r * 0.24f), col, th * 1.2f);
            dl->AddLine(ImVec2(c.x + r * 0.60f, c.y + r * 0.24f), ImVec2(c.x - r * 0.56f, c.y + r * 0.24f), col, th * 1.2f);
            dl->AddLine(ImVec2(c.x - r * 0.24f, c.y - r * 0.04f), ImVec2(c.x - r * 0.58f, c.y + r * 0.24f), col, th * 1.2f);
            dl->AddLine(ImVec2(c.x - r * 0.24f, c.y + r * 0.52f), ImVec2(c.x - r * 0.58f, c.y + r * 0.24f), col, th * 1.2f);
            break;
        case 3: // Options (gear)
            dl->AddCircle(c, r * 0.50f, col, 16, th * 1.35f);
            dl->AddCircle(c, r * 0.22f, col, 16, th * 0.9f);
            for (int k = 0; k < 8; ++k) {
                const float a = k * 0.785398f;
                dl->AddLine(ImVec2(c.x + std::cos(a) * r * 0.48f, c.y + std::sin(a) * r * 0.48f),
                            ImVec2(c.x + std::cos(a) * r * 0.76f, c.y + std::sin(a) * r * 0.76f), col, th * 1.45f);
            }
            break;
        case 4: // Camera (aperture ring)
            dl->AddCircle(c, r * 0.66f, col, 24, th * 1.2f);
            dl->AddCircle(c, r * 0.28f, col, 16, th);
            for (int k = 0; k < 6; ++k) {
                const float a = k * 1.047198f;
                const float a2 = a + 0.55f;
                dl->AddLine(ImVec2(c.x + std::cos(a) * r * 0.28f, c.y + std::sin(a) * r * 0.28f),
                            ImVec2(c.x + std::cos(a2) * r * 0.66f, c.y + std::sin(a2) * r * 0.66f), col, th * 0.95f);
            }
            break;
        case 6: // Instant Replay (play in ring)
            dl->AddCircle(c, r * 0.66f, col, 24, th * 1.2f);
            dl->AddTriangleFilled(ImVec2(c.x - r * 0.20f, c.y - r * 0.32f), ImVec2(c.x - r * 0.20f, c.y + r * 0.32f),
                                  ImVec2(c.x + r * 0.34f, c.y), col);
            break;
        case 7: // Controller (gamepad)
            dl->AddRect(ImVec2(c.x - r * 0.72f, c.y - r * 0.42f), ImVec2(c.x + r * 0.72f, c.y + r * 0.42f), col, r * 0.36f, 0, th * 1.15f);
            dl->AddLine(ImVec2(c.x - r * 0.48f, c.y), ImVec2(c.x - r * 0.16f, c.y), col, th);
            dl->AddLine(ImVec2(c.x - r * 0.32f, c.y - r * 0.16f), ImVec2(c.x - r * 0.32f, c.y + r * 0.16f), col, th);
            dl->AddCircleFilled(ImVec2(c.x + r * 0.24f, c.y + r * 0.08f), r * 0.09f, col);
            dl->AddCircleFilled(ImVec2(c.x + r * 0.46f, c.y - r * 0.10f), r * 0.09f, col);
            break;
        default: // Quit (door + arrow)
            dl->AddRect(ImVec2(c.x - r * 0.60f, c.y - r * 0.62f), ImVec2(c.x + r * 0.14f, c.y + r * 0.62f), col, 3.0f, 0, th * 1.15f);
            dl->AddLine(ImVec2(c.x - r * 0.10f, c.y), ImVec2(c.x + r * 0.68f, c.y), col, th * 1.25f);
            dl->AddLine(ImVec2(c.x + r * 0.36f, c.y - r * 0.30f), ImVec2(c.x + r * 0.68f, c.y), col, th * 1.25f);
            dl->AddLine(ImVec2(c.x + r * 0.36f, c.y + r * 0.30f), ImVec2(c.x + r * 0.68f, c.y), col, th * 1.25f);
            break;
    }
}

inline const char* ResolvePauseAbbrev(const char* sbAbbrev, const char* fallbackName, const char* fallbackKey,
                                      const char* def, char out[8]) {
    if (sbAbbrev && sbAbbrev[0]) return sbAbbrev;
    auto keyToAb = [](const char* src, char dst[8]) -> bool {
        if (!src || !src[0]) return false;
        struct Map { const char* k; const char* ab; };
        static const Map kMap[] = {
            {"hawks","ATL"},{"celtics","BOS"},{"nets","BKN"},{"hornets","CHA"},{"bulls","CHI"},
            {"cavaliers","CLE"},{"cavs","CLE"},{"mavericks","DAL"},{"mavs","DAL"},{"nuggets","DEN"},
            {"pistons","DET"},{"warriors","GSW"},{"rockets","HOU"},{"pacers","IND"},{"clippers","LAC"},
            {"lakers","LAL"},{"grizzlies","MEM"},{"heat","MIA"},{"bucks","MIL"},{"timberwolves","MIN"},
            {"wolves","MIN"},{"pelicans","NOP"},{"knicks","NYK"},{"thunder","OKC"},{"magic","ORL"},
            {"76ers","PHI"},{"sixers","PHI"},{"suns","PHX"},{"blazers","POR"},{"kings","SAC"},
            {"spurs","SAS"},{"raptors","TOR"},{"jazz","UTA"},{"wizards","WAS"}
        };
        char lo[48];
        size_t n = 0;
        for (; src[n] && n + 1 < sizeof(lo); ++n)
            lo[n] = static_cast<char>(std::tolower(static_cast<unsigned char>(src[n])));
        lo[n] = '\0';
        for (const auto& m : kMap) {
            if (std::strstr(lo, m.k)) {
                std::snprintf(dst, 8, "%s", m.ab);
                return true;
            }
        }
        return false;
    };
    if (keyToAb(fallbackKey, out) || keyToAb(fallbackName, out)) return out;
    const char* raw = (fallbackName && fallbackName[0]) ? fallbackName : fallbackKey;
    if (raw && raw[0]) {
        size_t k = 0;
        for (size_t i = 0; raw[i] && k < 3; ++i) {
            if (std::isalpha(static_cast<unsigned char>(raw[i])))
                out[k++] = static_cast<char>(std::toupper(static_cast<unsigned char>(raw[i])));
        }
        out[k] = '\0';
        if (k > 0) return out;
    }
    return def;
}

} // namespace pause_detail

inline bool PauseMenu_HandleTouch(float tx, float ty, int action, const PauseMenuCallbacks& cb) {
    if (!g_sb.isPaused || !g_cfg.pauseMenu || g_pauseMenu.dismissed) {
        g_pauseMenu.touchDown = false;
        return false;
    }
    if (g_subMenu.open || g_modMenu.open) {
        g_pauseMenu.touchDown = false;
        return action != 3; // still paused: do not leak taps to the hidden stock menu
    }

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    if (sz.x <= 10.0f || sz.y <= 10.0f) return false;
    const pause_detail::TopBarLayout L = pause_detail::ComputeTopBar(sz.x, sz.y);

    // Eat ALL touches while paused. Taps act on release, so nothing leaks to the game and swipes can't misfire
    if (action == 3) { g_pauseMenu.touchDown = false; return false; }
    if (action == 0) {
        g_pauseMenu.touchDown = true;
        g_pauseMenu.downX = tx;
        g_pauseMenu.downY = ty;
        return true;
    }
    if (action == 2) return true;
    if (action != 1) return false;
    if (!g_pauseMenu.touchDown) return true;
    g_pauseMenu.touchDown = false;

    const float dx = tx - g_pauseMenu.downX;
    tx = g_pauseMenu.downX;
    ty = g_pauseMenu.downY;
    const float s = L.s;

    // Swipe along the tile row scrolls it
    if (std::fabs(dx) > 50.0f * s && ty < L.stripY0 + L.tileH) {
        const int step = std::max(1, static_cast<int>(std::fabs(dx) / (L.tileW + L.gap) + 0.5f));
        g_pauseMenu.firstTile = std::clamp(g_pauseMenu.firstTile + (dx < 0 ? step : -step), 0, kPauseTiles - kPauseVisible);
        g_pauseMenu.openTile = -1;
        return true;
    }

    // 1) CLOSE (or BACK) at the foot of the left rail
    if (tx <= L.railW + 24.0f * s && ty >= L.sh - 70.0f * s) {
        if (g_pauseMenu.openTile >= 0) {
            g_pauseMenu.openTile = -1;
            return true;
        }
        g_pauseMenu.dismissed = true;
        if (cb.onResume) cb.onResume();
        return true;
    }

    // 2) Arrows on the selected tile step the selection without firing it
    const int act = g_pauseMenu.activeTile;
    if (act >= g_pauseMenu.firstTile && act < g_pauseMenu.firstTile + kPauseVisible) {
        float x0, y0, x1, y1;
        pause_detail::TileRect(L, act, x0, y0, x1, y1);
        const float aw = L.tileW * 0.24f;
        if (ty >= y0 && ty <= y0 + L.tileH * 0.65f) {
            if (tx >= x0 && tx <= x0 + aw) { pause_detail::SelectTile(act - 1); return true; }
            if (tx >= x1 - aw && tx <= x1) { pause_detail::SelectTile(act + 1); return true; }
        }
    }

    // 3) Tiles
    for (int i = g_pauseMenu.firstTile; i < g_pauseMenu.firstTile + kPauseVisible; ++i) {
        float x0, y0, x1, y1;
        pause_detail::TileRect(L, i, x0, y0, x1, y1);
        if (tx >= x0 && tx <= x1 && ty >= y0 && ty <= y1) {
            const bool wasOpen = g_pauseMenu.openTile == i;
            pause_detail::SelectTile(i);
            if (wasOpen) g_pauseMenu.openTile = -1;
            if (i == kTileTimeout) {
                if (cb.onTimeout) cb.onTimeout();
            } else if (i == kTileStats) {
                if (cb.onOpenItem) cb.onOpenItem(PI_STATS);
            } else if (i == kTileQuit) { // reveals stock Quit dialog cleanly
                if (cb.onQuit) cb.onQuit();
            }
            return true;
        }
    }

    // 4) Dropdown rows; tapping outside closes it
    if (g_pauseMenu.openTile >= 0) {
        const PauseTile& tile = kPauseNav[g_pauseMenu.openTile];
        float ddX0, ddY0, ddW;
        pause_detail::DropdownRect(L, g_pauseMenu.openTile, ddX0, ddY0, ddW);
        for (int i = 0; i < tile.rows; ++i) {
            const float ry0 = ddY0 + i * (L.ddRowH + L.ddGap);
            if (tx >= ddX0 && tx <= ddX0 + ddW && ty >= ry0 && ty <= ry0 + L.ddRowH) {
                g_pauseMenu.openTile = -1;
                if (cb.onOpenItem) cb.onOpenItem(tile.rowItem[i]);
                return true;
            }
        }
        g_pauseMenu.openTile = -1;
    }

    return true;
}

inline void PauseMenu_Draw(const CachedTexture& awayLogo, const CachedTexture& homeLogo, bool timeoutOk = true) {
    if (!g_sb.isPaused) {
        g_pauseMenu.open      = false;
        g_pauseMenu.dismissed = false;
        g_pauseMenu.openTile  = -1;
        g_pauseMenu.touchDown = false;
        return;
    }
    if (g_pauseMenu.dismissed) return;

    g_pauseMenu.open = true;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    if (!dl) return;
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    if (sz.x <= 10.0f || sz.y <= 10.0f) return;

    const pause_detail::TopBarLayout L = pause_detail::ComputeTopBar(sz.x, sz.y);
    const float s = L.s;
    ImFont* cf = g_sbCondSmallFont ? g_sbCondSmallFont : (g_sbCondFont ? g_sbCondFont : ImGui::GetFont());
    ImFont* wf = g_sbMontSmallFont ? g_sbMontSmallFont : (g_sbMontFont ? g_sbMontFont : cf);
    if (!wf) return;

    const ImU32 kGold     = IM_COL32(222, 178, 52, 255);
    const ImU32 kWhite    = IM_COL32(252, 253, 255, 255);
    const ImU32 kDarkTxt  = IM_COL32(18, 22, 28, 255);
    const ImU32 kMuted    = IM_COL32(150, 152, 158, 255);
    const ImU32 kPanel    = IM_COL32(24, 28, 34, 238);
    const ImU32 kTileBg   = IM_COL32(52, 55, 62, 218);
    const ImU32 kBorder   = IM_COL32(255, 255, 255, 70);
    const ImU32 kFocus    = IM_COL32(230, 240, 48, 255);

    // Live game stays visible: light scrim only
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(L.sw, L.sh), IM_COL32(6, 8, 12, 45));
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(L.hdrW, L.hdrH), kPanel);
    dl->AddRectFilled(ImVec2(0, L.hdrH), ImVec2(L.railW, L.sh), kPanel);

    const float padX = 38.0f * s;
    const float tagFs = 31.0f * s;
    dl->AddText(wf, tagFs, ImVec2(std::floor(padX + 0.5f), std::floor((L.hdrH - tagFs) * 0.5f + 0.5f)), kWhite, "MyNBA");

    char aSc[12], hSc[12], qStr[8], clkStr[16];
    std::snprintf(aSc, sizeof(aSc), "%d", g_sb.away.score);
    std::snprintf(hSc, sizeof(hSc), "%d", g_sb.home.score);
    if (g_sb.quarter <= 4) std::snprintf(qStr, sizeof(qStr), "%d", g_sb.quarter);
    else sb_detail::FormatQuarter(g_sb.quarter, qStr, sizeof(qStr));
    if (g_sb.hasClock && g_sb.clockSec < 60.0f) std::snprintf(clkStr, sizeof(clkStr), "%.1f", g_sb.clockSec);
    else if (g_sb.hasClock) sb_detail::FormatClock(g_sb.clockSec, clkStr, sizeof(clkStr));
    else std::snprintf(clkStr, sizeof(clkStr), "0:00");

    char aAbBuf[8] = "", hAbBuf[8] = "";
    const char* aNameFb = g_lineup.data.away.teamName[0] ? g_lineup.data.away.teamName : g_title.lineupData.away.teamName;
    const char* aKeyFb  = g_sb.away.logoKey[0] ? g_sb.away.logoKey : (g_lineup.data.away.logoKey[0] ? g_lineup.data.away.logoKey : g_title.lineupData.away.logoKey);
    const char* hNameFb = g_lineup.data.home.teamName[0] ? g_lineup.data.home.teamName : g_title.lineupData.home.teamName;
    const char* hKeyFb  = g_sb.home.logoKey[0] ? g_sb.home.logoKey : (g_lineup.data.home.logoKey[0] ? g_lineup.data.home.logoKey : g_title.lineupData.home.logoKey);
    const char* aAb = pause_detail::ResolvePauseAbbrev(g_sb.away.abbrev, aNameFb, aKeyFb, "AWY", aAbBuf);
    const char* hAb = pause_detail::ResolvePauseAbbrev(g_sb.home.abbrev, hNameFb, hKeyFb, "HME", hAbBuf);

    // Logo (or abbrev) + score per team, then centred QTR and TIME columns
    float cx = padX + wf->CalcTextSizeA(tagFs, FLT_MAX, 0.0f, "MyNBA").x + 20.0f * s;
    auto team = [&](const CachedTexture& logo, const char* ab, const char* score) {
        const float lSz = 46.0f * s, scFs = 35.0f * s;
        if (logo.id != 0) {
            wipe_detail::DrawLogoNormalized(dl, logo, cx + lSz * 0.5f, L.hdrH * 0.5f, lSz, 1.0f);
            cx += lSz + 6.0f * s;
        } else {
            dl->AddText(wf, 17.0f * s, ImVec2(cx, (L.hdrH - 17.0f * s) * 0.5f), kMuted, ab);
            cx += wf->CalcTextSizeA(17.0f * s, FLT_MAX, 0.0f, ab).x + 8.0f * s;
        }
        dl->AddText(wf, scFs, ImVec2(std::floor(cx + 0.5f), std::floor((L.hdrH - scFs) * 0.5f + 0.5f)), kWhite, score);
        cx += wf->CalcTextSizeA(scFs, FLT_MAX, 0.0f, score).x + 16.0f * s;
    };
    team(awayLogo, aAb, aSc);
    team(homeLogo, hAb, hSc);
    auto column = [&](const char* label, const char* value, float w) {
        sb_detail::DrawCenteredText(dl, wf, 16.0f * s, ImVec2(cx + w * 0.5f, L.hdrH * 0.32f), kWhite, label);
        sb_detail::DrawCenteredText(dl, wf, 23.0f * s, ImVec2(cx + w * 0.5f, L.hdrH * 0.66f), kWhite, value);
        cx += w + 8.0f * s;
    };
    column("QTR", qStr, 52.0f * s);
    column("TIME", clkStr, 68.0f * s);

    // Tiles: slate cards with ringed gold icons; selected = raised white with arrows
    for (int i = g_pauseMenu.firstTile; i < g_pauseMenu.firstTile + kPauseVisible; ++i) {
        float x0, y0, x1, y1;
        pause_detail::TileRect(L, i, x0, y0, x1, y1);
        const char* label = kPauseNav[i].label;
        const bool act = (i == g_pauseMenu.activeTile);
        const bool off = (i == kTileTimeout && !timeoutOk);
        const ImU32 icon = off ? IM_COL32(222, 178, 52, 70) : kGold;
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), act ? kWhite : kTileBg, 7.0f * s);
        dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), act ? kWhite : kBorder, 7.0f * s, 0, 1.5f * s);
        const ImVec2 ic((x0 + x1) * 0.5f, y0 + L.tileH * 0.39f);
        dl->AddCircle(ic, 29.0f * s, icon, 40, 2.0f * s);
        pause_detail::DrawTileIcon(dl, kPauseNav[i].icon, ic, 24.0f * s, icon, 2.6f * s);
        const float lFs = sb_detail::FitFontSize(wf, 16.0f * s, 10.0f * s, label, L.tileW - 12.0f * s);
        sb_detail::DrawCenteredText(dl, wf, lFs, ImVec2(ic.x, y1 - 21.0f * s), act ? kDarkTxt : (off ? kMuted : kWhite), label);
        if (act) {
            const float ah = 11.0f * s, aw = 10.0f * s;
            if (i > 0)
                dl->AddTriangleFilled(ImVec2(x0 + 11.0f * s, ic.y), ImVec2(x0 + 11.0f * s + aw, ic.y - ah),
                                      ImVec2(x0 + 11.0f * s + aw, ic.y + ah), kDarkTxt);
            if (i < kPauseTiles - 1)
                dl->AddTriangleFilled(ImVec2(x1 - 11.0f * s, ic.y), ImVec2(x1 - 11.0f * s - aw, ic.y + ah),
                                      ImVec2(x1 - 11.0f * s - aw, ic.y - ah), kDarkTxt);
        }
    }

    // Scroll thumb after the last visible tile
    {
        const float x = L.stripX0 + kPauseVisible * (L.tileW + L.gap) - L.gap + 7.0f * s;
        const float seg = L.tileH / kPauseTiles;
        const float y = L.stripY0 + g_pauseMenu.firstTile * seg;
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + 4.0f * s, y + seg * kPauseVisible), IM_COL32(255, 255, 255, 170), 2.0f * s);
    }

    // Dropdown under the selected tile
    const int open = g_pauseMenu.openTile;
    if (open >= g_pauseMenu.firstTile && open < g_pauseMenu.firstTile + kPauseVisible) {
        const PauseTile& tile = kPauseNav[open];
        float ddX0, ddY0, ddW;
        pause_detail::DropdownRect(L, open, ddX0, ddY0, ddW);
        for (int i = 0; i < tile.rows; ++i) {
            const float ry0 = ddY0 + i * (L.ddRowH + L.ddGap);
            const bool focus = (i == 0);
            dl->AddRectFilled(ImVec2(ddX0, ry0), ImVec2(ddX0 + ddW, ry0 + L.ddRowH), focus ? kFocus : kTileBg, 5.0f * s);
            dl->AddRect(ImVec2(ddX0, ry0), ImVec2(ddX0 + ddW, ry0 + L.ddRowH), focus ? kFocus : kBorder, 5.0f * s, 0, 1.0f);
            const float fs = sb_detail::FitFontSize(wf, 16.0f * s, 9.0f * s, tile.rowLabel[i], ddW - 14.0f * s);
            sb_detail::DrawCenteredText(dl, wf, fs, ImVec2(ddX0 + ddW * 0.5f, ry0 + L.ddRowH * 0.5f), focus ? kDarkTxt : kWhite, tile.rowLabel[i]);
        }
    }

    // Left rail: NBA logo (nba.png) + CLOSE / BACK
    static CachedTexture s_nba{};
    static bool s_nbaTried = false;
    if (!s_nbaTried) {
        s_nbaTried = true;
        s_nba = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "nba");
    }
    const float railX = L.railW * 0.72f;
    if (s_nba.id != 0) wipe_detail::DrawLogoNormalized(dl, s_nba, railX, L.sh - 105.0f * s, 66.0f * s, 1.0f);
    else sb_detail::DrawCenteredText(dl, wf, 18.0f * s, ImVec2(railX, L.sh - 105.0f * s), kWhite, "NBA");
    const float closeY = L.sh - 38.0f * s;
    dl->AddCircle(ImVec2(34.0f * s, closeY), 7.0f * s, kWhite, 20, 1.6f * s);
    dl->AddCircleFilled(ImVec2(34.0f * s, closeY), 3.5f * s, kWhite);
    dl->AddText(wf, 17.0f * s, ImVec2(48.0f * s, closeY - 9.0f * s), kWhite, g_pauseMenu.openTile >= 0 ? "BACK" : "CLOSE");
}

inline bool PauseMenu_HandleNbaButtonTouch(float tx, float ty, int action, const PauseMenuCallbacks& cb) {
    if (!g_pauseMenu.nbaBtnShown || g_sb.isPaused || g_modMenu.open || g_subMenu.open) return false;
    if (tx < g_pauseMenu.nbaBtnX0 || tx > g_pauseMenu.nbaBtnX1 ||
        ty < g_pauseMenu.nbaBtnY0 || ty > g_pauseMenu.nbaBtnY1) return false;
    if (action == 0 && cb.onOpenPause) cb.onOpenPause();
    return (action == 0 || action == 1 || action == 2);
}

inline void PauseMenu_DrawNbaButton(bool allowShow, const CachedTexture& nbaLogo) {
    g_pauseMenu.nbaBtnShown = false;
    if (!allowShow || g_sb.isPaused || g_modMenu.open || g_subMenu.open) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    if (!dl) return;
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    if (sz.x <= 10.0f || sz.y <= 10.0f) return;
    const float s = std::clamp(sz.y / 720.0f, 0.55f, 1.85f);
    const float btnW = 46.0f * s;
    const float btnH = 46.0f * s;
    const float x0 = 14.0f * s;
    const float y0 = 12.0f * s;
    const float x1 = x0 + btnW;
    const float y1 = y0 + btnH;

    g_pauseMenu.nbaBtnShown = true;
    g_pauseMenu.nbaBtnX0 = x0;
    g_pauseMenu.nbaBtnY0 = y0;
    g_pauseMenu.nbaBtnX1 = x1;
    g_pauseMenu.nbaBtnY1 = y1;

    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(14, 18, 26, 200), 10.0f * s);
    dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(255, 255, 255, 72), 10.0f * s, 0, 1.2f);
    if (nbaLogo.id != 0) {
        wipe_detail::DrawLogoNormalized(dl, nbaLogo, (x0 + x1) * 0.5f, (y0 + y1) * 0.5f, btnH * 0.78f, 1.0f);
    } else {
        const ImU32 kW = IM_COL32(250, 252, 255, 240);
        const float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f;
        dl->AddRectFilled(ImVec2(cx - 7.0f * s, cy - 10.0f * s), ImVec2(cx - 2.0f * s, cy + 10.0f * s), kW, 1.5f * s);
        dl->AddRectFilled(ImVec2(cx + 2.0f * s, cy - 10.0f * s), ImVec2(cx + 7.0f * s, cy + 10.0f * s), kW, 1.5f * s);
    }
}