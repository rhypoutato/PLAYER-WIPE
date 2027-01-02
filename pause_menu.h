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
// - 6 horizontal rounded tiles with bold gold icons (active tile flips crisp white)
// - Clean dropdowns under Game Stats (Team Stats / Box Score) & Options (6 items + live 8-ch Audio)
// - Bottom-left RESUME / BACK pill + full touch-eating while active
// Zero blur, zero FBOs, 720p/1080p/20:9 ready.
struct PauseMenuCallbacks {
    void (*onResume)();
    void (*onTimeout)();
    void (*onOpenSubs)();
    void (*onOptionItem)(int optIdx);       // 0=Game Settings, 1=Game Rules, 2=Controller, 3=Touch Controls, 4=Choose Side, 5=Camera, 6=Video, 7=Presentation, 8=Instant Replay
    void (*onOpenCamera)();
    void (*onQuit)();
    float (*getAudioVol)(int ch);            // 0..7 live volume getter (returns -1 if unresolved)
    void (*stepAudioVol)(int ch, int delta); // delta: -1 = Dec, +1 = Inc
    void (*onOpenPause)();                   // optional: triggered by clickable top-left nba.png button
    void (*onOpenBoxScore)();                // optional: direct BoxScoreMenu_InGame launch
    void (*onOpenTeamStats)();               // optional: direct Team Stats card focus
    int  (*getCtrlVal)(int row);             // 0=Type, 1=Size, 2=LS Mode, 3=RS Mode
    void (*stepCtrlVal)(int row, int delta); // delta: -1 = Dec, +1 = Inc
};

struct PauseTeamBox {
    bool valid = false;
    int  fgm = 0, tpm = 0, ftm = 0;
    int  reb = 0, ast = 0, stl = 0, blk = 0, tov = 0;
};

struct PauseMenuState {
    bool   open       = false;
    bool   dismissed  = false;
    bool   touchDown  = false;
    int    activeTile = 1;     // 0=Timeout, 1=Game Stats, 2=Subs, 3=Options, 4=Camera, 5=Quit
    bool   showStats  = false;
    int    statsTab   = 0;     // 0=Team Stats, 1=Box Score
    bool         inOptions    = false;
    bool         inAudio      = false;
    bool         inController = false;
    double       openedAt     = 0.0;
    // Tracked per-quarter scores (auto-updated from live g_sb scores)
    int          qAway[4]     = {0, 0, 0, 0};
    int          qHome[4]     = {0, 0, 0, 0};
    int          lastTotalA   = -1;
    int          lastTotalH   = -1;
    int          lastQtr      = 1;
    PauseTeamBox awayBox{};
    PauseTeamBox homeBox{};
    // Clickable NBA logo pause button hitbox (replaces stock pause button hidden by Option B)
    bool   nbaBtnShown = false;
    float  nbaBtnX0 = 0, nbaBtnY0 = 0, nbaBtnX1 = 0, nbaBtnY1 = 0;
};

inline PauseMenuState g_pauseMenu = {};

inline void PauseMenu_ResetDismiss() {
    g_pauseMenu.dismissed = false;
    g_pauseMenu.showStats = false;
    g_pauseMenu.inOptions    = false;
    g_pauseMenu.inAudio      = false;
    g_pauseMenu.inController = false;
    g_pauseMenu.touchDown    = false;
}

inline void PauseMenu_TrackQuarterScores() {
    const int q = std::clamp(g_sb.quarter, 1, 4);
    const int a = std::max(0, g_sb.away.score);
    const int h = std::max(0, g_sb.home.score);
    if (g_pauseMenu.lastTotalA < 0 || (q == 1 && (a < g_pauseMenu.lastTotalA || h < g_pauseMenu.lastTotalH))) {
        for (int i = 0; i < 4; ++i) { g_pauseMenu.qAway[i] = 0; g_pauseMenu.qHome[i] = 0; }
        g_pauseMenu.qAway[0] = a;
        g_pauseMenu.qHome[0] = h;
    } else {
        int prevA = 0, prevH = 0;
        for (int i = 0; i < q - 1; ++i) { prevA += g_pauseMenu.qAway[i]; prevH += g_pauseMenu.qHome[i]; }
        g_pauseMenu.qAway[q - 1] = std::max(0, a - prevA);
        g_pauseMenu.qHome[q - 1] = std::max(0, h - prevH);
    }
    g_pauseMenu.lastTotalA = a;
    g_pauseMenu.lastTotalH = h;
    g_pauseMenu.lastQtr    = q;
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
    // Audio mixer metrics
    float audW = 460, audRowH = 38, audGap = 5;
    // Controller settings metrics
    float ctrlW = 460, ctrlRowH = 44, ctrlGap = 6;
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
    // Keep 6 tiles balanced & sleek like 1000025952.png
    const float idealW  = 152.0f * s;
    const float maxFitW = (availW - L.gap * 5.0f) / 6.0f;
    L.tileW = std::min(idealW, maxFitW);
    L.tileH = std::clamp(L.tileW * 0.88f, 84.0f * s, 136.0f * s);
    const float totalW = L.tileW * 6.0f + L.gap * 5.0f;
    L.stripX0 = sidePad; // Shift 6-tile row flush-left to eliminate left gap
    L.stripY0 = L.hdrH + 14.0f * s;

    L.resW  = 156.0f * s;
    L.resH  = 48.0f * s;
    L.resX0 = 18.0f * s;
    L.resY0 = sh - 18.0f * s - L.resH;

    L.ddRowH = 42.0f * s;
    L.ddGap  = 3.0f * s;

    L.audW    = std::min(sw - 48.0f * s, 468.0f * s);
    L.audRowH = std::clamp((L.resY0 - (L.stripY0 + L.tileH + 28.0f * s) - 7.0f * 5.0f * s) / 8.0f, 30.0f * s, 44.0f * s);
    L.audGap   = 5.0f * s;
    L.ctrlW    = std::min(sw - 48.0f * s, 476.0f * s);
    L.ctrlRowH = 44.0f * s;
    L.ctrlGap  = 6.0f * s;
    return L;
}

inline void TileRect(const TopBarLayout& L, int idx, float& x0, float& y0, float& x1, float& y1) {
    x0 = L.stripX0 + idx * (L.tileW + L.gap);
    y0 = L.stripY0;
    x1 = x0 + L.tileW;
    y1 = y0 + L.tileH;
}

inline void AudioPanelRect(const TopBarLayout& L, float& x0, float& y0, float& x1, float& y1) {
    float tx0, ty0, tx1, ty1;
    TileRect(L, 3, tx0, ty0, tx1, ty1);
    const float totalH = L.audRowH * 8.0f + L.audGap * 7.0f + 16.0f * L.s;
    y0 = ty1 + 10.0f * L.s;
    // Clamp so it never overlaps bottom RESUME/BACK pill
    const float maxBottom = L.resY0 - 12.0f * L.s;
    if (y0 + totalH > maxBottom) y0 = std::max(L.stripY0 + L.tileH + 6.0f * L.s, maxBottom - totalH);
    y1 = y0 + totalH;
    x0 = std::clamp((tx0 + tx1) * 0.5f - L.audW * 0.5f, 18.0f * L.s, std::max(18.0f * L.s, L.sw - 18.0f * L.s - L.audW));
    x1 = x0 + L.audW;
}

inline void CtrlPanelRect(const TopBarLayout& L, float& x0, float& y0, float& x1, float& y1, float& hdrH) {
    float tx0, ty0, tx1, ty1;
    TileRect(L, 3, tx0, ty0, tx1, ty1);
    hdrH = 34.0f * L.s;
    const float totalH = hdrH + L.ctrlRowH * 4.0f + L.ctrlGap * 3.0f + 16.0f * L.s;
    y0 = ty1 + 10.0f * L.s;
    const float maxBottom = L.resY0 - 12.0f * L.s;
    if (y0 + totalH > maxBottom) y0 = std::max(L.stripY0 + L.tileH + 6.0f * L.s, maxBottom - totalH);
    y1 = y0 + totalH;
    x0 = std::clamp((tx0 + tx1) * 0.5f - L.ctrlW * 0.5f, 18.0f * L.s, std::max(18.0f * L.s, L.sw - 18.0f * L.s - L.ctrlW));
    x1 = x0 + L.ctrlW;
}

inline void OptionDropdownRect(const TopBarLayout& L, int count, float& ddX0, float& ddY0, float& ddW, float& rowH, float& rowGap) {
    float tx0, ty0, tx1, ty1;
    TileRect(L, 3, tx0, ty0, tx1, ty1);
    ddW  = std::max(L.tileW + 104.0f * L.s, 260.0f * L.s);
    ddX0 = std::clamp(tx0, 12.0f * L.s, std::max(12.0f * L.s, L.sw - 12.0f * L.s - ddW));
    ddY0 = ty1 + 6.0f * L.s;
    const float maxBottom = L.resY0 - 10.0f * L.s;
    const float availH = std::max(120.0f * L.s, maxBottom - ddY0);
    rowGap = std::max(2.0f * L.s, L.ddGap);
    const float fitRow = (availH - rowGap * (count - 1)) / static_cast<float>(count);
    rowH = std::clamp(fitRow, 28.0f * L.s, L.ddRowH);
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

    // 1) Bottom-left RESUME (or BACK when inside AUDIO / CONTROLLER / OPTIONS / STATS)
    if (tx >= L.resX0 && tx <= L.resX0 + L.resW && ty >= L.resY0 && ty <= L.resY0 + L.resH) {
        if (g_pauseMenu.inAudio) {
            g_pauseMenu.inAudio = false;
            return true;
        }
        if (g_pauseMenu.inController) {
            g_pauseMenu.inController = false;
            return true;
        }
        if (g_pauseMenu.inOptions) {
            g_pauseMenu.inOptions = false;
            return true;
        }
        if (g_pauseMenu.showStats) {
            g_pauseMenu.showStats = false;
            return true;
        }
        g_pauseMenu.dismissed = true;
        if (cb.onResume) cb.onResume();
        return true;
    }

    // 2) Top 6 horizontal tiles (always tappable for instant 1-tap switching!)
    for (int i = 0; i < 6; ++i) {
        float x0, y0, x1, y1;
        pause_detail::TileRect(L, i, x0, y0, x1, y1);
        if (tx >= x0 && tx <= x1 && ty >= y0 && ty <= y1) {
            g_pauseMenu.activeTile = i;
            if (i == 0) { // TIMEOUT (1-tap)
                g_pauseMenu.showStats    = false;
                g_pauseMenu.inOptions    = false;
                g_pauseMenu.inAudio      = false;
                g_pauseMenu.inController = false;
                if (cb.onTimeout) cb.onTimeout();
            } else if (i == 1) { // GAME STATS dropdown toggle
                g_pauseMenu.inOptions    = false;
                g_pauseMenu.inAudio      = false;
                g_pauseMenu.inController = false;
                g_pauseMenu.showStats    = !g_pauseMenu.showStats;
            } else if (i == 2) { // SUBS (1-tap)
                g_pauseMenu.showStats    = false;
                g_pauseMenu.inOptions    = false;
                g_pauseMenu.inAudio      = false;
                g_pauseMenu.inController = false;
                if (cb.onOpenSubs) cb.onOpenSubs();
            } else if (i == 3) { // OPTIONS dropdown toggle
                g_pauseMenu.showStats = false;
                if (g_pauseMenu.inAudio || g_pauseMenu.inController) {
                    g_pauseMenu.inAudio      = false;
                    g_pauseMenu.inController = false;
                } else {
                    g_pauseMenu.inOptions = !g_pauseMenu.inOptions;
                }
            } else if (i == 4) { // CAMERA (1-tap)
                g_pauseMenu.showStats    = false;
                g_pauseMenu.inOptions    = false;
                g_pauseMenu.inAudio      = false;
                g_pauseMenu.inController = false;
                if (cb.onOpenCamera) cb.onOpenCamera();
            } else if (i == 5) { // QUIT (reveals stock Quit dialog cleanly)
                g_pauseMenu.showStats    = false;
                g_pauseMenu.inOptions    = false;
                g_pauseMenu.inAudio      = false;
                g_pauseMenu.inController = false;
                quitArmed = true;
            }
            return true;
        }
    }

    // 3) Native 8-channel PRESENTATION / AUDIO mixer card
    if (g_pauseMenu.inAudio) {
        float ax0, ay0, ax1, ay1;
        pause_detail::AudioPanelRect(L, ax0, ay0, ax1, ay1);
        const float pad = 8.0f * L.s;
        const float innerX0 = ax0 + pad;
        const float innerW  = (ax1 - ax0) - pad * 2.0f;
        const float btnW    = 38.0f * L.s;
        const float valW    = 46.0f * L.s;
        const float plusX1  = innerX0 + innerW - 4.0f * L.s - valW;
        const float plusX0  = plusX1 - btnW;
        const float minusX0 = innerX0 + innerW * 0.40f;
        const float minusX1 = minusX0 + btnW;
        for (int i = 0; i < 8; ++i) {
            const float y0 = ay0 + pad + i * (L.audRowH + L.audGap);
            if (ty >= y0 && ty <= y0 + L.audRowH) {
                if (tx >= minusX0 - 4.0f * L.s && tx <= minusX1 + 4.0f * L.s) {
                    if (cb.stepAudioVol) cb.stepAudioVol(i, -1);
                } else if (tx >= plusX0 - 4.0f * L.s && tx <= plusX1 + 4.0f * L.s) {
                    if (cb.stepAudioVol) cb.stepAudioVol(i, +1);
                }
                return true;
            }
        }
        return true;
    }

    // 3b) Custom 2K27 Controller Setup card (direct GlobalData_* bindings)
    if (g_pauseMenu.inController) {
        float cx0, cy0, cx1, cy1, hdrH;
        pause_detail::CtrlPanelRect(L, cx0, cy0, cx1, cy1, hdrH);
        const float pad     = 8.0f * L.s;
        const float innerX0 = cx0 + pad;
        const float innerW  = (cx1 - cx0) - pad * 2.0f;
        const float btnW    = 38.0f * L.s;
        const float plusX1  = innerX0 + innerW - 4.0f * L.s;
        const float plusX0  = plusX1 - btnW;
        const float minusX0 = innerX0 + innerW * 0.48f;
        const float minusX1 = minusX0 + btnW;
        for (int i = 0; i < 4; ++i) {
            const float y0 = cy0 + hdrH + 6.0f * L.s + i * (L.ctrlRowH + L.ctrlGap);
            if (ty >= y0 && ty <= y0 + L.ctrlRowH) {
                if (tx >= minusX0 - 4.0f * L.s && tx <= minusX1 + 4.0f * L.s) {
                    if (cb.stepCtrlVal) cb.stepCtrlVal(i, -1);
                } else if (tx >= plusX0 - 4.0f * L.s && tx <= plusX1 + 4.0f * L.s) {
                    if (cb.stepCtrlVal) cb.stepCtrlVal(i, +1);
                }
                return true;
            }
        }
        return true;
    }

    // 4) OPTIONS dropdown directly beneath Options tile (tile 3)
    if (g_pauseMenu.inOptions) {
        float ddX0, ddY0, ddW, rowH, rowGap;
        pause_detail::OptionDropdownRect(L, 9, ddX0, ddY0, ddW, rowH, rowGap);
        for (int i = 0; i < 9; ++i) {
            const float ry0 = ddY0 + i * (rowH + rowGap);
            if (tx >= ddX0 && tx <= ddX0 + ddW && ty >= ry0 && ty <= ry0 + rowH) {
                if (i == 3) {
                    g_pauseMenu.inController = true;
                    return true;
                }
                if (i == 7) {
                    g_pauseMenu.inAudio = true;
                    return true;
                }
                if (cb.onOptionItem) cb.onOptionItem(i);
                return true;
            }
        }
        // Tapping outside closes dropdown cleanly
        g_pauseMenu.inOptions = false;
        return true;
    }

    // 5) GAME STATS dropdown directly beneath Game Stats tile (tile 1)
    if (g_pauseMenu.showStats) {
        float tx0, ty0, tx1, ty1;
        pause_detail::TileRect(L, 1, tx0, ty0, tx1, ty1);
        const float ddW  = L.tileW;
        const float ddY0 = ty1 + 6.0f * L.s;
        for (int i = 0; i < 2; ++i) {
            const float ry0 = ddY0 + i * (L.ddRowH + L.ddGap);
            if (tx >= tx0 && tx <= tx0 + ddW && ty >= ry0 && ty <= ry0 + L.ddRowH) {
                if (i == 0 && g_pauseMenu.statsTab == 0 && cb.onOpenTeamStats) {
                    cb.onOpenTeamStats();
                    return true;
                }
                if (i == 1 && g_pauseMenu.statsTab == 1 && cb.onOpenBoxScore) {
                    cb.onOpenBoxScore();
                    return true;
                }
                g_pauseMenu.statsTab = i;
                return true;
            }
        }
        return true;
    }

    return true;
}

inline void PauseMenu_Draw(const CachedTexture& awayLogo, const CachedTexture& homeLogo,
                           float (*getAudioVol)(int) = nullptr, int (*getCtrlVal)(int) = nullptr) {
    PauseMenu_TrackQuarterScores();
    if (!g_sb.isPaused) {
        g_pauseMenu.open         = false;
        g_pauseMenu.dismissed    = false;
        g_pauseMenu.showStats    = false;
        g_pauseMenu.inOptions    = false;
        g_pauseMenu.inAudio      = false;
        g_pauseMenu.inController = false;
        g_pauseMenu.touchDown    = false;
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
    const ImU32 kCardBg   = IM_COL32(18, 22, 30, 246);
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

    // 6 Horizontal Top Tiles (1000025952.png style: dark matte + gold icons; active = crisp white)
    static const char* kLabels[6] = { "Timeout", "Game Stats", "Subs", "Options", "Camera", "Quit" };
    for (int i = 0; i < 6; ++i) {
        float x0, y0, x1, y1;
        pause_detail::TileRect(L, i, x0, y0, x1, y1);
        const bool act = (i == g_pauseMenu.activeTile);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), act ? kWhite : kTileBg, 7.0f * s);
        dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), act ? kWhite : kBorder, 7.0f * s, 0, 1.2f);
        pause_detail::DrawTileIcon(dl, i, ImVec2((x0 + x1) * 0.5f, y0 + L.tileH * 0.39f), L.tileH * 0.22f, kGold, 3.0f * s);
        const float lFs = sb_detail::FitFontSize(wf, 15.0f * s, 11.0f * s, kLabels[i], L.tileW - 12.0f * s);
        sb_detail::DrawCenteredText(dl, wf, lFs, ImVec2((x0 + x1) * 0.5f, y1 - 22.0f * s), act ? kDarkTxt : kWhite, kLabels[i]);
    }

    // Dropdown 1: GAME STATS (Team Stats / Box Score) + compact live card
    if (g_pauseMenu.showStats && !g_pauseMenu.inOptions && !g_pauseMenu.inAudio && !g_pauseMenu.inController) {
        float tx0, ty0, tx1, ty1;
        pause_detail::TileRect(L, 1, tx0, ty0, tx1, ty1);
        const float ddY0 = ty1 + 6.0f * s;
        static const char* kStatsItems[2] = { "Team Stats", "Box Score" };
        for (int i = 0; i < 2; ++i) {
            const float ry0 = ddY0 + i * (L.ddRowH + L.ddGap);
            const bool sel = (g_pauseMenu.statsTab == i);
            dl->AddRectFilled(ImVec2(tx0, ry0), ImVec2(tx0 + L.tileW, ry0 + L.ddRowH), sel ? kGold : kTileBg, 5.0f * s);
            dl->AddRect(ImVec2(tx0, ry0), ImVec2(tx0 + L.tileW, ry0 + L.ddRowH), sel ? kGold : kBorder, 5.0f * s, 0, 1.0f);
            sb_detail::DrawCenteredText(dl, wf, 14.5f * s, ImVec2(tx0 + L.tileW * 0.5f, ry0 + L.ddRowH * 0.5f),
                                        sel ? kDarkTxt : kWhite, kStatsItems[i]);
        }

        // Live Stats Card cleanly to the right of the dropdown
        const float px0 = tx1 + 14.0f * s;
        const float pw  = std::min(L.sw - px0 - 20.0f * s, 500.0f * s);
        const bool  hasBox = (g_pauseMenu.statsTab == 0 && g_pauseMenu.awayBox.valid && g_pauseMenu.homeBox.valid);
        const float ph  = hasBox ? 256.0f * s : 168.0f * s;
        const float py0 = ddY0;
        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + ph), kCardBg, 7.0f * s);
        dl->AddRect(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + ph), kBorder, 7.0f * s, 0, 1.2f);
        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + 3.0f * s), kGold);

        if (g_pauseMenu.statsTab == 0) {
            // Team Stats + Quarter Line Score
            const float hdrY = py0 + 18.0f * s;
            const float colT = px0 + 18.0f * s;
            const float colQ[5] = {
                px0 + pw * 0.30f, px0 + pw * 0.45f,
                px0 + pw * 0.60f, px0 + pw * 0.75f,
                px0 + pw * 0.90f
            };
            static const char* kHdrs[5] = { "1ST", "2ND", "3RD", "4TH", "TOT" };
            dl->AddText(wf, 13.0f * s, ImVec2(std::floor((colT) + 0.5f), std::floor((hdrY) + 0.5f)), kMuted, "TEAM");
            for (int c = 0; c < 5; ++c) sb_detail::DrawCenteredText(dl, wf, 13.0f * s, ImVec2(colQ[c], hdrY + 6.0f * s), kMuted, kHdrs[c]);
            dl->AddLine(ImVec2(px0 + 12.0f * s, hdrY + 22.0f * s), ImVec2(px0 + pw - 12.0f * s, hdrY + 22.0f * s), kBorder, 1.0f);
            const int curQ = std::clamp(g_sb.quarter, 1, 4);
            auto drawQRow = [&](float ry, const char* ab, const int qArr[4], int tot) {
                dl->AddText(wf, 16.5f * s, ImVec2(std::floor((colT) + 0.5f), std::floor((ry - 8.0f * s) + 0.5f)), kWhite, ab);
                for (int c = 0; c < 4; ++c) {
                    char buf[8];
                    if (c + 1 <= curQ) std::snprintf(buf, sizeof(buf), "%d", qArr[c]);
                    else std::snprintf(buf, sizeof(buf), "-");
                    sb_detail::DrawCenteredText(dl, wf, 16.5f * s, ImVec2(colQ[c], ry), (c + 1 <= curQ) ? kWhite : kMuted, buf);
                }
                char tbuf[8];
                std::snprintf(tbuf, sizeof(tbuf), "%d", tot);
                sb_detail::DrawCenteredText(dl, wf, 18.0f * s, ImVec2(colQ[4], ry), kWhite, tbuf);
            };
            drawQRow(py0 + 66.0f * s, aAb, g_pauseMenu.qAway, g_sb.away.score);
            drawQRow(py0 + 102.0f * s, hAb, g_pauseMenu.qHome, g_sb.home.score);
            char foot[96];
            std::snprintf(foot, sizeof(foot), "FOULS: %s %d - %d %s    |    TO: %d - %d",
                          aAb, g_sb.away.fouls, g_sb.home.fouls, hAb,
                          g_sb.away.timeoutsLeft, g_sb.home.timeoutsLeft);
            sb_detail::DrawCenteredText(dl, wf, 13.5f * s, ImVec2(px0 + pw * 0.5f, py0 + 142.0f * s), kGold, foot);
            if (hasBox) {
                const float byHdr = py0 + 166.0f * s;
                dl->AddLine(ImVec2(px0 + 12.0f * s, byHdr - 6.0f * s), ImVec2(px0 + pw - 12.0f * s, byHdr - 6.0f * s), kBorder, 1.0f);
                static const char* kBoxHdrs[8] = { "FG", "3P", "FT", "REB", "AST", "STL", "BLK", "TO" };
                const int aVals[8] = { g_pauseMenu.awayBox.fgm, g_pauseMenu.awayBox.tpm, g_pauseMenu.awayBox.ftm,
                                       g_pauseMenu.awayBox.reb, g_pauseMenu.awayBox.ast, g_pauseMenu.awayBox.stl,
                                       g_pauseMenu.awayBox.blk, g_pauseMenu.awayBox.tov };
                const int hVals[8] = { g_pauseMenu.homeBox.fgm, g_pauseMenu.homeBox.tpm, g_pauseMenu.homeBox.ftm,
                                       g_pauseMenu.homeBox.reb, g_pauseMenu.homeBox.ast, g_pauseMenu.homeBox.stl,
                                       g_pauseMenu.homeBox.blk, g_pauseMenu.homeBox.tov };
                const float bxStart = px0 + pw * 0.22f;
                const float bxStep  = (pw * 0.74f) / 7.0f;
                for (int c = 0; c < 8; ++c) {
                    const float cx = bxStart + c * bxStep;
                    sb_detail::DrawCenteredText(dl, wf, 11.5f * s, ImVec2(cx, byHdr + 6.0f * s), kMuted, kBoxHdrs[c]);
                    char ab[8], hb[8];
                    std::snprintf(ab, sizeof(ab), "%d", aVals[c]);
                    std::snprintf(hb, sizeof(hb), "%d", hVals[c]);
                    sb_detail::DrawCenteredText(dl, wf, 14.0f * s, ImVec2(cx, byHdr + 34.0f * s), kWhite, ab);
                    sb_detail::DrawCenteredText(dl, wf, 14.0f * s, ImVec2(cx, byHdr + 64.0f * s), kWhite, hb);
                }
                dl->AddText(wf, 13.5f * s, ImVec2(std::floor((colT) + 0.5f), std::floor((byHdr + 27.0f * s) + 0.5f)), kWhite, aAb);
                dl->AddText(wf, 13.5f * s, ImVec2(std::floor((colT) + 0.5f), std::floor((byHdr + 57.0f * s) + 0.5f)), kWhite, hAb);
            }
        } else {
            // Box Score / Mode summary
            char r1[96], r2[96], r3[96];
            std::snprintf(r1, sizeof(r1), "%s  %d  -  %d  %s", aAb, g_sb.away.score, g_sb.home.score, hAb);
            if (g_assoc.valid) {
                std::snprintf(r2, sizeof(r2), "%s", g_assoc.footerBanner);
                std::snprintf(r3, sizeof(r3), "%s L5: %.1f / %.1f   |   %s L5: %.1f / %.1f",
                              aAb, g_assoc.away.l5Ppg, g_assoc.away.l5OppPpg,
                              hAb, g_assoc.home.l5Ppg, g_assoc.home.l5OppPpg);
            } else {
                std::snprintf(r2, sizeof(r2), "QUICK PLAY / EXHIBITION");
                std::snprintf(r3, sizeof(r3), "TAP SUBS FOR LIVE ROSTER & ROTATIONS");
            }
            sb_detail::DrawCenteredText(dl, wf, 22.0f * s, ImVec2(px0 + pw * 0.5f, py0 + 48.0f * s), kWhite, r1);
            sb_detail::DrawCenteredText(dl, wf, 16.0f * s, ImVec2(px0 + pw * 0.5f, py0 + 96.0f * s), kGold, r2);
            sb_detail::DrawCenteredText(dl, wf, 14.0f * s, ImVec2(px0 + pw * 0.5f, py0 + 136.0f * s), kMuted, r3);
        }
    }

    // Dropdown 2: OPTIONS (9 verified items, clamped cleanly above bottom pill)
    if (g_pauseMenu.inOptions && !g_pauseMenu.inAudio && !g_pauseMenu.inController) {
        float ddX0, ddY0, ddW, rowH, rowGap;
        pause_detail::OptionDropdownRect(L, 9, ddX0, ddY0, ddW, rowH, rowGap);
        static const char* kOptLabels[9] = {
            "GAME SETTINGS", "GAME RULES", "CONTROLLER",
            "CONTROLLER SETUP", "CHOOSE SIDE", "CAMERA",
            "VIDEO SETTINGS", "PRESENTATION", "INSTANT REPLAY"
        };
        for (int i = 0; i < 9; ++i) {
            const float ry0 = ddY0 + i * (rowH + rowGap);
            const bool isFirst = (i == 0);
            dl->AddRectFilled(ImVec2(ddX0, ry0), ImVec2(ddX0 + ddW, ry0 + rowH), isFirst ? kGold : kTileBg, 5.0f * s);
            dl->AddRect(ImVec2(ddX0, ry0), ImVec2(ddX0 + ddW, ry0 + rowH), isFirst ? kGold : kBorder, 5.0f * s, 0, 1.0f);
            const float maxFs = std::min(14.5f * s, rowH * 0.44f);
            const float fs = sb_detail::FitFontSize(wf, maxFs, 9.5f * s, kOptLabels[i], ddW - 44.0f * s);
            dl->AddText(wf, fs, ImVec2(std::floor((ddX0 + 14.0f * s) + 0.5f), std::floor((ry0 + (rowH - fs) * 0.5f) + 0.5f)), isFirst ? kDarkTxt : kWhite, kOptLabels[i]);
            dl->AddText(wf, 13.0f * s, ImVec2(std::floor((ddX0 + ddW - 22.0f * s) + 0.5f), std::floor((ry0 + (rowH - 13.0f * s) * 0.5f) + 0.5f)),
                        isFirst ? kDarkTxt : kMuted, ">");
        }
    }

    // Native 8-channel PRESENTATION / AUDIO Mixer Card
    if (g_pauseMenu.inAudio) {
        static const char* kAudioLabels[8] = {
            "COMMENTARY", "SOUND FX", "CROWD", "PA ANNOUNCER",
            "ARENA MUSIC", "2K BEATS", "PLAYER CHATTER", "MENU MUSIC"
        };
        float ax0, ay0, ax1, ay1;
        pause_detail::AudioPanelRect(L, ax0, ay0, ax1, ay1);
        dl->AddRectFilled(ImVec2(ax0, ay0), ImVec2(ax1, ay1), kCardBg, 8.0f * s);
        dl->AddRect(ImVec2(ax0, ay0), ImVec2(ax1, ay1), kBorder, 8.0f * s, 0, 1.2f);
        dl->AddRectFilled(ImVec2(ax0, ay0), ImVec2(ax1, ay0 + 3.0f * s), kGold);

        const float pad     = 8.0f * s;
        const float innerX0 = ax0 + pad;
        const float innerW  = (ax1 - ax0) - pad * 2.0f;
        const float btnW    = 38.0f * s;
        const float valW    = 46.0f * s;
        const float plusX1  = innerX0 + innerW - 4.0f * s - valW;
        const float plusX0  = plusX1 - btnW;
        const float minusX0 = innerX0 + innerW * 0.40f;
        const float minusX1 = minusX0 + btnW;
        const float barX0   = minusX1 + 8.0f * s;
        const float barX1   = plusX0 - 8.0f * s;

        for (int i = 0; i < 8; ++i) {
            const float y0 = ay0 + pad + i * (L.audRowH + L.audGap);
            const float yc = y0 + L.audRowH * 0.5f;
            dl->AddRectFilled(ImVec2(innerX0, y0), ImVec2(innerX0 + innerW, y0 + L.audRowH), kTileBg, 4.0f * s);

            const float lFs = sb_detail::FitFontSize(wf, 13.5f * s, 10.0f * s, kAudioLabels[i], (minusX0 - innerX0) - 12.0f * s);
            dl->AddText(wf, lFs, ImVec2(std::floor((innerX0 + 10.0f * s) + 0.5f), std::floor((yc - lFs * 0.5f) + 0.5f)), kWhite, kAudioLabels[i]);

            const float by0 = y0 + 3.0f * s, by1 = y0 + L.audRowH - 3.0f * s;
            dl->AddRectFilled(ImVec2(minusX0, by0), ImVec2(minusX1, by1), IM_COL32(42, 50, 64, 255), 4.0f * s);
            dl->AddRect(ImVec2(minusX0, by0), ImVec2(minusX1, by1), kBorder, 4.0f * s, 0, 1.0f);
            sb_detail::DrawCenteredText(dl, wf, 17.0f * s, ImVec2((minusX0 + minusX1) * 0.5f, yc - 1.0f * s), kWhite, "-");

            const float raw   = getAudioVol ? getAudioVol(i) : -1.0f;
            const bool  valid = (raw >= 0.0f && std::isfinite(raw));
            const float norm  = valid ? std::clamp((raw > 1.05f) ? (raw / 100.0f) : raw, 0.0f, 1.0f) : 0.0f;

            const float bh = std::max(6.0f * s, L.audRowH * 0.28f);
            dl->AddRectFilled(ImVec2(barX0, yc - bh * 0.5f), ImVec2(barX1, yc + bh * 0.5f), IM_COL32(12, 16, 22, 255), 3.0f * s);
            if (valid && norm > 0.005f) {
                dl->AddRectFilled(ImVec2(barX0, yc - bh * 0.5f), ImVec2(barX0 + (barX1 - barX0) * norm, yc + bh * 0.5f), kGold, 3.0f * s);
            }

            dl->AddRectFilled(ImVec2(plusX0, by0), ImVec2(plusX1, by1), IM_COL32(42, 50, 64, 255), 4.0f * s);
            dl->AddRect(ImVec2(plusX0, by0), ImVec2(plusX1, by1), kBorder, 4.0f * s, 0, 1.0f);
            sb_detail::DrawCenteredText(dl, wf, 17.0f * s, ImVec2((plusX0 + plusX1) * 0.5f, yc - 1.0f * s), kWhite, "+");

            char vbuf[12];
            if (valid) std::snprintf(vbuf, sizeof(vbuf), "%d%%", static_cast<int>(std::lround(norm * 100.0f)));
            else std::snprintf(vbuf, sizeof(vbuf), "--");
            sb_detail::DrawCenteredText(dl, wf, 12.5f * s, ImVec2(plusX1 + valW * 0.5f + 2.0f * s, yc), valid ? kWhite : kMuted, vbuf);
        }
    }

    // Custom 2K27 Controller Setup Card (GlobalData_* bindings)
    if (g_pauseMenu.inController) {
        static const char* kCtrlLabels[4] = { "CONTROLLER TYPE", "BUTTON SIZE", "LEFT STICK", "RIGHT STICK" };
        float cx0, cy0, cx1, cy1, hdrH;
        pause_detail::CtrlPanelRect(L, cx0, cy0, cx1, cy1, hdrH);
        dl->AddRectFilled(ImVec2(cx0, cy0), ImVec2(cx1, cy1), kCardBg, 8.0f * s);
        dl->AddRect(ImVec2(cx0, cy0), ImVec2(cx1, cy1), kBorder, 8.0f * s, 0, 1.2f);
        dl->AddRectFilled(ImVec2(cx0, cy0), ImVec2(cx1, cy0 + 3.0f * s), kGold);
        sb_detail::DrawCenteredText(dl, wf, 14.0f * s, ImVec2((cx0 + cx1) * 0.5f, cy0 + hdrH * 0.5f + 1.0f * s), kGold, "CONTROLLER SETUP");

        const float pad     = 8.0f * s;
        const float innerX0 = cx0 + pad;
        const float innerW  = (cx1 - cx0) - pad * 2.0f;
        const float btnW    = 38.0f * s;
        const float plusX1  = innerX0 + innerW - 4.0f * s;
        const float plusX0  = plusX1 - btnW;
        const float minusX0 = innerX0 + innerW * 0.48f;
        const float minusX1 = minusX0 + btnW;

        for (int i = 0; i < 4; ++i) {
            const float y0 = cy0 + hdrH + 6.0f * s + i * (L.ctrlRowH + L.ctrlGap);
            const float yc = y0 + L.ctrlRowH * 0.5f;
            dl->AddRectFilled(ImVec2(innerX0, y0), ImVec2(innerX0 + innerW, y0 + L.ctrlRowH), kTileBg, 4.0f * s);

            const float lFs = sb_detail::FitFontSize(wf, 13.5f * s, 10.0f * s, kCtrlLabels[i], (minusX0 - innerX0) - 12.0f * s);
            dl->AddText(wf, lFs, ImVec2(std::floor((innerX0 + 10.0f * s) + 0.5f), std::floor((yc - lFs * 0.5f) + 0.5f)), kWhite, kCtrlLabels[i]);

            const float by0 = y0 + 4.0f * s, by1 = y0 + L.ctrlRowH - 4.0f * s;
            dl->AddRectFilled(ImVec2(minusX0, by0), ImVec2(minusX1, by1), IM_COL32(42, 50, 64, 255), 4.0f * s);
            dl->AddRect(ImVec2(minusX0, by0), ImVec2(minusX1, by1), kBorder, 4.0f * s, 0, 1.0f);
            sb_detail::DrawCenteredText(dl, wf, 17.0f * s, ImVec2((minusX0 + minusX1) * 0.5f, yc - 1.0f * s), kWhite, "<");

            const int val = getCtrlVal ? getCtrlVal(i) : -1;
            char vbuf[24];
            if (val < 0) std::snprintf(vbuf, sizeof(vbuf), "--");
            else if (i == 1) std::snprintf(vbuf, sizeof(vbuf), val == 1 ? "SMALL" : (val == 2 ? "MEDIUM" : (val == 3 ? "LARGE" : "%d")), val);
            else if (i == 3) std::snprintf(vbuf, sizeof(vbuf), val == 0 ? "DEFAULT" : (val == 1 ? "ALT" : "%d"), val);
            else std::snprintf(vbuf, sizeof(vbuf), "%d", val);
            sb_detail::DrawCenteredText(dl, wf, 13.0f * s, ImVec2((minusX1 + plusX0) * 0.5f, yc), (val >= 0) ? kWhite : kMuted, vbuf);

            dl->AddRectFilled(ImVec2(plusX0, by0), ImVec2(plusX1, by1), IM_COL32(42, 50, 64, 255), 4.0f * s);
            dl->AddRect(ImVec2(plusX0, by0), ImVec2(plusX1, by1), kBorder, 4.0f * s, 0, 1.0f);
            sb_detail::DrawCenteredText(dl, wf, 17.0f * s, ImVec2((plusX0 + plusX1) * 0.5f, yc - 1.0f * s), kWhite, ">");
        }
    }

    // Bottom-left RESUME (or BACK) pill button (1000025952.png style)
    const bool showBack = (g_pauseMenu.inAudio || g_pauseMenu.inController || g_pauseMenu.inOptions || g_pauseMenu.showStats);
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