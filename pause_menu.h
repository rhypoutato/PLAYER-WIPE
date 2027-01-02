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
static constexpr int kPauseTiles = 8;
static constexpr int kTileTimeout = 0, kTileStats = 2, kTileQuit = 7;
inline const PauseTile kPauseNav[kPauseTiles] = {
    { "Timeout",        0, 0, {}, {} },
    { "Coaching",       2, 2, { "SUBSTITUTIONS", "COACH SETTINGS" }, { PI_SUBS, PI_COACH } },
    { "Game Stats",     1, 0, {}, {} },
    { "Instant Replay", 6, 1, { "WATCH REPLAY" }, { PI_REPLAY } },
    { "Controller",     7, 4, { "TOUCH CONTROLS", "CONTROLLER TUTORIAL", "PHYSICAL CONTROLS", "CONTROLLER SETTINGS" },
                              { PI_TOUCH, PI_TUTORIAL, PI_PHYSICAL, PI_CTRL_SETTINGS } },
    { "Options",        3, 4, { "GAMEPLAY", "PRESENTATION", "CHOOSE SIDE", "SEB MODS" },
                              { PI_GAMEPLAY, PI_PRESENTATION, PI_SIDE, PI_SEB } },
    { "Camera",         4, 1, { "CHANGE CAMERA" }, { PI_CAMERA } },
    { "Quit",           5, 0, {}, {} },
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
    int    activeTile = 0;     // index into kPauseNav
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
    float hdrH = 62, hdrW = 620;
    float stripX0 = 0, stripY0 = 76, gap = 14;
    float tileW = 146, tileH = 128;
    float resX0 = 16, resY0 = 640, resW = 152, resH = 48;
    // Dropdown metrics
    float ddRowH = 44, ddGap = 4;
};

inline TopBarLayout ComputeTopBar(float sw, float sh) {
    TopBarLayout L{};
    L.sw = sw; L.sh = sh;
    L.s  = std::clamp(sh / 720.0f, 0.55f, 1.85f);
    const float s = L.s;

    L.hdrH = 64.0f * s;
    L.hdrW = std::min(sw * 0.52f, 640.0f * s);

    L.gap   = 13.0f * s;
    const float sidePad = 24.0f * s;
    const float availW  = std::max(300.0f * s, sw - sidePad * 2.0f);
    // Keep the tiles balanced & sleek like 1000025952.png
    const float idealW  = 152.0f * s;
    const float maxFitW = (availW - L.gap * (kPauseTiles - 1)) / kPauseTiles;
    L.tileW = std::min(idealW, maxFitW);
    L.tileH = std::clamp(L.tileW * 0.88f, 84.0f * s, 136.0f * s);
    L.stripX0 = sidePad; // Shift tile row flush-left to eliminate left gap
    L.stripY0 = L.hdrH + 14.0f * s;

    L.resW  = 156.0f * s;
    L.resH  = 48.0f * s;
    L.resX0 = 18.0f * s;
    L.resY0 = sh - 18.0f * s - L.resH;

    L.ddRowH = 42.0f * s;
    L.ddGap  = 3.0f * s;

    return L;
}

inline void TileRect(const TopBarLayout& L, int idx, float& x0, float& y0, float& x1, float& y1) {
    x0 = L.stripX0 + idx * (L.tileW + L.gap);
    y0 = L.stripY0;
    x1 = x0 + L.tileW;
    y1 = y0 + L.tileH;
}

inline void DropdownRect(const TopBarLayout& L, int tile, float& x0, float& y0, float& w) {
    float tx0, ty0, tx1, ty1;
    TileRect(L, tile, tx0, ty0, tx1, ty1);
    w  = std::max(L.tileW + 104.0f * L.s, 250.0f * L.s);
    x0 = std::clamp(tx0, 12.0f * L.s, std::max(12.0f * L.s, L.sw - 12.0f * L.s - w));
    y0 = ty1 + 6.0f * L.s;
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

    // Eat ALL DOWN/MOVE/UP touches while 2K27 PAUSE is open (never leak taps to hidden stock UI)
    // Quit fires on release: opening the popup on press leaks the release to the game
    static bool quitArmed = false;
    if (action == 0) quitArmed = false;
    if (action == 1 || action == 3) {
        g_pauseMenu.touchDown = false;
        if (action == 1 && quitArmed && cb.onQuit) cb.onQuit();
        quitArmed = false;
        return (action == 3) ? false : true;
    }
    if (action == 2) return true;
    if (action != 0) return false;

    g_pauseMenu.touchDown = true;

    // 1) Bottom-left RESUME (or BACK while a dropdown is open)
    if (tx >= L.resX0 && tx <= L.resX0 + L.resW && ty >= L.resY0 && ty <= L.resY0 + L.resH) {
        if (g_pauseMenu.openTile >= 0) {
            g_pauseMenu.openTile = -1;
            return true;
        }
        g_pauseMenu.dismissed = true;
        if (cb.onResume) cb.onResume();
        return true;
    }

    // 2) Top tiles (always tappable for instant 1-tap switching)
    for (int i = 0; i < kPauseTiles; ++i) {
        float x0, y0, x1, y1;
        pause_detail::TileRect(L, i, x0, y0, x1, y1);
        if (tx >= x0 && tx <= x1 && ty >= y0 && ty <= y1) {
            g_pauseMenu.activeTile = i;
            g_pauseMenu.openTile = (kPauseNav[i].rows > 0 && g_pauseMenu.openTile != i) ? i : -1;
            if (i == kTileTimeout) {
                if (cb.onTimeout) cb.onTimeout();
            } else if (i == kTileStats) {
                if (cb.onOpenItem) cb.onOpenItem(PI_STATS);
            } else if (i == kTileQuit) { // reveals stock Quit dialog cleanly
                quitArmed = true;
            }
            return true;
        }
    }

    // 3) Dropdown rows; tapping outside closes it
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

inline void PauseMenu_Draw(const CachedTexture& awayLogo, const CachedTexture& homeLogo) {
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
    ImFont* wf = g_sbWideSmallFont ? g_sbWideSmallFont : (g_sbWideFont ? g_sbWideFont : cf);
    if (!wf) return;

    const ImU32 kRed      = IM_COL32(224, 52, 62, 255);
    const ImU32 kGold     = IM_COL32(246, 195, 36, 255);
    const ImU32 kWhite    = IM_COL32(252, 253, 255, 255);
    const ImU32 kDarkTxt  = IM_COL32(18, 22, 28, 255);
    const ImU32 kMuted    = IM_COL32(178, 188, 206, 255);
    const ImU32 kHdrBg    = IM_COL32(20, 24, 32, 248);
    const ImU32 kTileBg   = IM_COL32(28, 33, 42, 244);
    const ImU32 kBorder   = IM_COL32(255, 255, 255, 48);

    // Optional static pause_bg.jpg -> fallback arena_bg.jpg backdrop behind a clean dark scrim
    static bool s_pauseBgTried = false;
    static CachedTexture s_pauseBgTex{};
    if (!s_pauseBgTried) {
        s_pauseBgTried = true;
        s_pauseBgTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "pause_bg", "pause_bg");
        if (s_pauseBgTex.id == 0) s_pauseBgTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "arena_bg", "arena_bg");
        if (s_pauseBgTex.id == 0) s_pauseBgTex = Wipe_GetTexture(kPortraitDir, kPortraitDirAlt, "pause_bg", "pause_bg_alt");
        if (s_pauseBgTex.id == 0) s_pauseBgTex = Wipe_GetTexture(kPortraitDir, kPortraitDirAlt, "arena_bg", "arena_bg_alt");
    }
    if (s_pauseBgTex.id != 0) {
        dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(s_pauseBgTex.id)),
                     ImVec2(0, 0), ImVec2(L.sw, L.sh), ImVec2(0, 0), ImVec2(1, 1),
                     IM_COL32(255, 255, 255, 255));
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(L.sw, L.sh), IM_COL32(6, 8, 12, 186));
    } else {
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(L.sw, L.sh), IM_COL32(6, 8, 12, 92));
    }

    // Left-anchored top MyNBA header bar + crimson accent line (1000025952.png)
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(L.hdrW, L.hdrH), kHdrBg);
    dl->AddRectFilled(ImVec2(0, L.hdrH - 3.0f * s), ImVec2(L.sw, L.hdrH), IM_COL32(255, 255, 255, 24));
    dl->AddRectFilled(ImVec2(0, L.hdrH - 3.0f * s), ImVec2(L.hdrW, L.hdrH), kRed);

    const float padX = 20.0f * s;
    const float tagFs = 27.0f * s;
    dl->AddText(wf, tagFs, ImVec2(std::floor((padX) + 0.5f), std::floor(((L.hdrH - tagFs) * 0.5f - 1.0f * s) + 0.5f)), kWhite, "MyNBA");

    char aSc[12], hSc[12], qStr[8], clkStr[16];
    std::snprintf(aSc, sizeof(aSc), "%d", g_sb.away.score);
    std::snprintf(hSc, sizeof(hSc), "%d", g_sb.home.score);
    sb_detail::FormatQuarter(g_sb.quarter, qStr, sizeof(qStr));
    if (g_sb.hasClock) sb_detail::FormatClock(g_sb.clockSec, clkStr, sizeof(clkStr));
    else std::snprintf(clkStr, sizeof(clkStr), "0:00");

    char aAbBuf[8] = "", hAbBuf[8] = "";
    const char* aNameFb = g_lineup.data.away.teamName[0] ? g_lineup.data.away.teamName : g_title.lineupData.away.teamName;
    const char* aKeyFb  = g_sb.away.logoKey[0] ? g_sb.away.logoKey : (g_lineup.data.away.logoKey[0] ? g_lineup.data.away.logoKey : g_title.lineupData.away.logoKey);
    const char* hNameFb = g_lineup.data.home.teamName[0] ? g_lineup.data.home.teamName : g_title.lineupData.home.teamName;
    const char* hKeyFb  = g_sb.home.logoKey[0] ? g_sb.home.logoKey : (g_lineup.data.home.logoKey[0] ? g_lineup.data.home.logoKey : g_title.lineupData.home.logoKey);
    const char* aAb = pause_detail::ResolvePauseAbbrev(g_sb.away.abbrev, aNameFb, aKeyFb, "AWY", aAbBuf);
    const char* hAb = pause_detail::ResolvePauseAbbrev(g_sb.home.abbrev, hNameFb, hKeyFb, "HME", hAbBuf);

    // Compact away/home logo (or abbrev) + score + QTR + TIME — zero empty gap when logo missing
    const float lSz = 32.0f * s;
    const float scFs = 24.0f * s;
    const float abFs = 15.0f * s;
    float cx = padX + wf->CalcTextSizeA(tagFs, FLT_MAX, 0.0f, "MyNBA").x + 22.0f * s;
    if (awayLogo.id != 0) {
        wipe_detail::DrawLogoNormalized(dl, awayLogo, cx + lSz * 0.5f, L.hdrH * 0.5f, lSz, 1.0f);
        cx += lSz + 6.0f * s;
    } else if (aAb && aAb[0]) {
        dl->AddText(cf, abFs, ImVec2(std::floor((cx) + 0.5f), std::floor(((L.hdrH - abFs) * 0.5f + 1.0f * s) + 0.5f)), kMuted, aAb);
        cx += cf->CalcTextSizeA(abFs, FLT_MAX, 0.0f, aAb).x + 6.0f * s;
    }
    dl->AddText(wf, scFs, ImVec2(std::floor((cx) + 0.5f), std::floor(((L.hdrH - scFs) * 0.5f) + 0.5f)), kWhite, aSc);
    cx += wf->CalcTextSizeA(scFs, FLT_MAX, 0.0f, aSc).x + 18.0f * s;
    if (homeLogo.id != 0) {
        wipe_detail::DrawLogoNormalized(dl, homeLogo, cx + lSz * 0.5f, L.hdrH * 0.5f, lSz, 1.0f);
        cx += lSz + 6.0f * s;
    } else if (hAb && hAb[0]) {
        dl->AddText(cf, abFs, ImVec2(std::floor((cx) + 0.5f), std::floor(((L.hdrH - abFs) * 0.5f + 1.0f * s) + 0.5f)), kMuted, hAb);
        cx += cf->CalcTextSizeA(abFs, FLT_MAX, 0.0f, hAb).x + 6.0f * s;
    }
    dl->AddText(wf, scFs, ImVec2(std::floor((cx) + 0.5f), std::floor(((L.hdrH - scFs) * 0.5f) + 0.5f)), kWhite, hSc);
    cx += wf->CalcTextSizeA(scFs, FLT_MAX, 0.0f, hSc).x + 22.0f * s;
    dl->AddLine(ImVec2(cx, 12.0f * s), ImVec2(cx, L.hdrH - 12.0f * s), kBorder, 1.2f);
    cx += 18.0f * s;
    dl->AddText(wf, 11.0f * s, ImVec2(std::floor((cx) + 0.5f), std::floor((10.0f * s) + 0.5f)), kMuted, "QTR");
    dl->AddText(wf, 22.0f * s, ImVec2(std::floor((cx) + 0.5f), std::floor((26.0f * s) + 0.5f)), kWhite, qStr);
    cx += 74.0f * s;
    dl->AddText(wf, 11.0f * s, ImVec2(std::floor((cx) + 0.5f), std::floor((10.0f * s) + 0.5f)), kMuted, "TIME");
    dl->AddText(wf, 22.0f * s, ImVec2(std::floor((cx) + 0.5f), std::floor((26.0f * s) + 0.5f)), kWhite, clkStr);

    // Top tiles (dark matte + gold icons; active = crisp white)
    for (int i = 0; i < kPauseTiles; ++i) {
        float x0, y0, x1, y1;
        pause_detail::TileRect(L, i, x0, y0, x1, y1);
        const char* label = kPauseNav[i].label;
        const bool act = (i == g_pauseMenu.activeTile);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), act ? kWhite : kTileBg, 7.0f * s);
        dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), act ? kWhite : kBorder, 7.0f * s, 0, 1.2f);
        pause_detail::DrawTileIcon(dl, kPauseNav[i].icon, ImVec2((x0 + x1) * 0.5f, y0 + L.tileH * 0.39f), L.tileH * 0.22f, kGold, 3.0f * s);
        const float lFs = sb_detail::FitFontSize(wf, 15.0f * s, 9.5f * s, label, L.tileW - 12.0f * s);
        sb_detail::DrawCenteredText(dl, wf, lFs, ImVec2((x0 + x1) * 0.5f, y1 - 22.0f * s), act ? kDarkTxt : kWhite, label);
    }

    // Dropdown under the open tile
    if (g_pauseMenu.openTile >= 0) {
        const PauseTile& tile = kPauseNav[g_pauseMenu.openTile];
        float ddX0, ddY0, ddW;
        pause_detail::DropdownRect(L, g_pauseMenu.openTile, ddX0, ddY0, ddW);
        for (int i = 0; i < tile.rows; ++i) {
            const float ry0 = ddY0 + i * (L.ddRowH + L.ddGap);
            dl->AddRectFilled(ImVec2(ddX0, ry0), ImVec2(ddX0 + ddW, ry0 + L.ddRowH), kTileBg, 5.0f * s);
            dl->AddRect(ImVec2(ddX0, ry0), ImVec2(ddX0 + ddW, ry0 + L.ddRowH), kBorder, 5.0f * s, 0, 1.0f);
            const float fs = sb_detail::FitFontSize(wf, 14.5f * s, 9.5f * s, tile.rowLabel[i], ddW - 44.0f * s);
            dl->AddText(wf, fs, ImVec2(std::floor((ddX0 + 14.0f * s) + 0.5f), std::floor((ry0 + (L.ddRowH - fs) * 0.5f) + 0.5f)), kWhite, tile.rowLabel[i]);
            dl->AddText(wf, 13.0f * s, ImVec2(std::floor((ddX0 + ddW - 22.0f * s) + 0.5f), std::floor((ry0 + (L.ddRowH - 13.0f * s) * 0.5f) + 0.5f)),
                        kMuted, ">");
        }
    }

    // Bottom-left RESUME (or BACK) pill button (1000025952.png style)
    const bool showBack = g_pauseMenu.openTile >= 0;
    dl->AddRectFilled(ImVec2(L.resX0, L.resY0), ImVec2(L.resX0 + L.resW, L.resY0 + L.resH), kTileBg, 7.0f * s);
    dl->AddRect(ImVec2(L.resX0, L.resY0), ImVec2(L.resX0 + L.resW, L.resY0 + L.resH), showBack ? kGold : kBorder, 7.0f * s, 0, 1.3f);
    sb_detail::DrawCenteredText(dl, wf, 16.5f * s, ImVec2(L.resX0 + L.resW * 0.5f, L.resY0 + L.resH * 0.5f),
                                showBack ? kGold : kWhite, showBack ? "BACK" : "RESUME");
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