#pragma once

#include "imgui.h"
#include "player_wipe.h"
#include "scorebug.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

// Option A3-V2: Flat 2D NBA 2K27 MyNBA Pause Menu
// - Angled matte graphite left panel + bold diagonal crimson divider (100% covers stock sidebar)
// - Quarter line score box (1ST-4TH + TOT, NO duplicate scoreboard!) + mode badge
// - 3x2 bold-font flat touch tiles + crimson active tile + wide red RESUME pill
// - In-house OPTIONS sub-panel (Game Settings / Controller / Controls / Camera / Presentation / Back)
// - Full DOWN/UP/MOVE touch eating so hidden stock UI never receives stray taps
// Zero blur, zero FBOs, 720p/1080p/20:9 ready.
struct PauseMenuCallbacks {
    void (*onResume)();
    void (*onTimeout)();
    void (*onOpenSubs)();
    void (*onOptionItem)(int optIdx); // 0=Game Settings, 1=Controller, 2=Controls, 3=Camera, 4=Presentation
    void (*onOpenCamera)();
    void (*onQuit)();
};

struct PauseMenuState {
    bool   open       = false;
    bool   dismissed  = false;
    bool   touchDown  = false;
    int    activeTile = 3;     // 0=Timeout, 1=Game Stats, 2=Subs, 3=Options, 4=Camera, 5=Quit
    bool   showStats  = false;
    bool   inOptions  = false; // true = showing in-house OPTIONS sub-panel inside A3-V2 left panel
    double openedAt   = 0.0;
    // Tracked per-quarter scores (auto-updated from live g_sb scores)
    int    qAway[4]   = {0, 0, 0, 0};
    int    qHome[4]   = {0, 0, 0, 0};
    int    lastTotalA = -1;
    int    lastTotalH = -1;
    int    lastQtr    = 1;
};

inline PauseMenuState g_pauseMenu = {};

inline void PauseMenu_ResetDismiss() {
    g_pauseMenu.dismissed = false;
    g_pauseMenu.showStats = false;
    g_pauseMenu.inOptions = false;
    g_pauseMenu.touchDown = false;
}

inline void PauseMenu_TrackQuarterScores() {
    const int q = std::clamp(g_sb.quarter, 1, 4);
    const int a = std::max(0, g_sb.away.score);
    const int h = std::max(0, g_sb.home.score);
    // New game reset detection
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

struct A3V2Layout {
    float sw = 0, sh = 0, s = 1;
    float topH = 64, topW = 540, botW = 480;
    float padX = 24, boxY0 = 86, boxH = 148;
    float gridY0 = 256, gridW = 420, gap = 12;
    float tileW = 132, tileH = 126;
    float resY0 = 640, resH = 54;
    float qgW = 370, qgH = 88;
};

inline A3V2Layout ComputeA3V2(float sw, float sh) {
    A3V2Layout L{};
    L.sw = sw; L.sh = sh;
    L.s = std::clamp(sh / 720.0f, 0.55f, 1.85f);
    const float s = L.s;
    L.topH  = 66.0f * s;
    L.topW  = std::min(sw * 0.44f, 540.0f * s);
    L.botW  = std::min(sw * 0.39f, 482.0f * s);
    L.padX  = 22.0f * s;
    L.gridW = L.botW - L.padX * 2.0f - 10.0f * s;
    L.gap   = 12.0f * s;
    L.boxY0 = L.topH + 20.0f * s;
    L.boxH  = 152.0f * s;
    L.resH  = 54.0f * s;
    L.resY0 = sh - 24.0f * s - L.resH;
    L.gridY0 = L.boxY0 + L.boxH + 22.0f * s;
    const float availH = L.resY0 - 22.0f * s - L.gridY0;
    L.tileW = (L.gridW - L.gap * 2.0f) / 3.0f; // 3x2 grid
    L.tileH = std::max(84.0f * s, (availH - L.gap) * 0.5f);
    L.qgW   = 372.0f * s;
    L.qgH   = 88.0f * s;
    return L;
}

inline bool InLeftPanel(const A3V2Layout& L, float tx, float ty) {
    if (ty <= L.topH) return true;
    const float t = std::clamp((ty - L.topH) / std::max(1.0f, L.sh - L.topH), 0.0f, 1.0f);
    const float edgeX = L.topW + (L.botW - L.topW) * t + 10.0f * L.s;
    return tx <= edgeX;
}

inline bool InQuitBadge(const A3V2Layout& L, float tx, float ty) {
    return tx >= L.sw - L.qgW && ty >= L.sh - L.qgH;
}

inline void DrawTileIcon(ImDrawList* dl, int idx, ImVec2 c, float r, ImU32 col, float th) {
    switch (idx) {
        case 0: // Timeout (chunky stopwatch)
            dl->AddCircle(ImVec2(c.x, c.y + r * 0.08f), r * 0.68f, col, 24, th);
            dl->AddLine(ImVec2(c.x - r * 0.28f, c.y - r * 0.72f), ImVec2(c.x + r * 0.28f, c.y - r * 0.72f), col, th * 1.25f);
            dl->AddLine(ImVec2(c.x, c.y - r * 0.58f), ImVec2(c.x, c.y - r * 0.72f), col, th * 1.1f);
            dl->AddLine(ImVec2(c.x, c.y + r * 0.08f), ImVec2(c.x, c.y - r * 0.34f), col, th * 1.1f);
            dl->AddLine(ImVec2(c.x, c.y + r * 0.08f), ImVec2(c.x + r * 0.30f, c.y + r * 0.24f), col, th * 1.1f);
            break;
        case 1: // Game Stats (bold bar chart)
            dl->AddRectFilled(ImVec2(c.x - r * 0.58f, c.y + r * 0.12f), ImVec2(c.x - r * 0.24f, c.y + r * 0.64f), col, 2.0f);
            dl->AddRectFilled(ImVec2(c.x - r * 0.16f, c.y - r * 0.24f), ImVec2(c.x + r * 0.18f, c.y + r * 0.64f), col, 2.0f);
            dl->AddRectFilled(ImVec2(c.x + r * 0.26f, c.y - r * 0.58f), ImVec2(c.x + r * 0.60f, c.y + r * 0.64f), col, 2.0f);
            dl->AddLine(ImVec2(c.x - r * 0.70f, c.y + r * 0.68f), ImVec2(c.x + r * 0.70f, c.y + r * 0.68f), col, th);
            break;
        case 2: // Subs (bold swap arrows)
            dl->AddLine(ImVec2(c.x - r * 0.60f, c.y - r * 0.24f), ImVec2(c.x + r * 0.56f, c.y - r * 0.24f), col, th * 1.2f);
            dl->AddLine(ImVec2(c.x + r * 0.24f, c.y - r * 0.52f), ImVec2(c.x + r * 0.58f, c.y - r * 0.24f), col, th * 1.2f);
            dl->AddLine(ImVec2(c.x + r * 0.24f, c.y + r * 0.04f), ImVec2(c.x + r * 0.58f, c.y - r * 0.24f), col, th * 1.2f);
            dl->AddLine(ImVec2(c.x + r * 0.60f, c.y + r * 0.24f), ImVec2(c.x - r * 0.56f, c.y + r * 0.24f), col, th * 1.2f);
            dl->AddLine(ImVec2(c.x - r * 0.24f, c.y - r * 0.04f), ImVec2(c.x - r * 0.58f, c.y + r * 0.24f), col, th * 1.2f);
            dl->AddLine(ImVec2(c.x - r * 0.24f, c.y + r * 0.52f), ImVec2(c.x - r * 0.58f, c.y + r * 0.24f), col, th * 1.2f);
            break;
        case 3: // Options (solid chunky gear)
            dl->AddCircle(c, r * 0.50f, col, 16, th * 1.35f);
            dl->AddCircle(c, r * 0.22f, col, 16, th * 0.9f);
            for (int k = 0; k < 8; ++k) {
                const float a = k * 0.785398f;
                dl->AddLine(ImVec2(c.x + std::cos(a) * r * 0.48f, c.y + std::sin(a) * r * 0.48f),
                            ImVec2(c.x + std::cos(a) * r * 0.76f, c.y + std::sin(a) * r * 0.76f), col, th * 1.45f);
            }
            break;
        case 4: // Camera (clean movie camera body + lens)
            dl->AddRectFilled(ImVec2(c.x - r * 0.64f, c.y - r * 0.30f), ImVec2(c.x + r * 0.26f, c.y + r * 0.42f), col, 4.0f);
            dl->AddTriangleFilled(ImVec2(c.x + r * 0.26f, c.y + r * 0.06f), ImVec2(c.x + r * 0.68f, c.y - r * 0.26f),
                                  ImVec2(c.x + r * 0.68f, c.y + r * 0.38f), col);
            dl->AddCircleFilled(ImVec2(c.x - r * 0.34f, c.y - r * 0.48f), r * 0.22f, col, 14);
            dl->AddCircleFilled(ImVec2(c.x + r * 0.04f, c.y - r * 0.48f), r * 0.18f, col, 14);
            break;
        default: // Quit (bold door + arrow)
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
        return false;
    }

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    if (sz.x <= 10.0f || sz.y <= 10.0f) return false;
    const pause_detail::A3V2Layout L = pause_detail::ComputeA3V2(sz.x, sz.y);

    const bool insideCover = pause_detail::InLeftPanel(L, tx, ty) || pause_detail::InQuitBadge(L, tx, ty);

    // Eat ALL touches while 2K27 PAUSE is open (prevents stray taps from opening the stock red/white menu underneath)
    if (action == 1 || action == 3) {
        g_pauseMenu.touchDown = false;
        return (action == 3) ? false : true;
    }
    if (action == 2) {
        return true;
    }
    if (action != 0) return false;

    g_pauseMenu.touchDown = true;
    if (!insideCover) return true;

    // RESUME pill button (or BACK when inside in-house OPTIONS sub-panel)
    if (tx >= L.padX && tx <= L.padX + L.gridW && ty >= L.resY0 && ty <= L.resY0 + L.resH) {
        if (g_pauseMenu.inOptions) {
            g_pauseMenu.inOptions = false;
            return true;
        }
        g_pauseMenu.showStats = false;
        g_pauseMenu.dismissed = true;
        if (cb.onResume) cb.onResume();
        return true;
    }

    // In-house OPTIONS sub-panel rows (6 clean buttons, NO white-and-red stock bar)
    if (g_pauseMenu.inOptions) {
        const float rowGap = 8.0f * L.s;
        const float availH = (L.resY0 - 16.0f * L.s) - L.gridY0;
        const float rowH = (availH - rowGap * 5.0f) / 6.0f;
        for (int i = 0; i < 6; ++i) {
            const float y0 = L.gridY0 + i * (rowH + rowGap);
            if (tx >= L.padX && tx <= L.padX + L.gridW && ty >= y0 && ty <= y0 + rowH) {
                if (i == 5) {
                    g_pauseMenu.inOptions = false;
                } else {
                    g_pauseMenu.showStats = false;
                    if (cb.onOptionItem) cb.onOptionItem(i);
                }
                return true;
            }
        }
        return true;
    }

    // Main 3x2 tile grid
    for (int i = 0; i < 6; ++i) {
        const int col = i % 3;
        const int row = i / 3;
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
                g_pauseMenu.inOptions = true;
            } else if (i == 4) {
                g_pauseMenu.showStats = false;
                if (cb.onOpenCamera) cb.onOpenCamera();
            } else if (i == 5) {
                g_pauseMenu.showStats = false;
                g_pauseMenu.dismissed = true;
                if (cb.onQuit) cb.onQuit();
            }
            return true;
        }
    }

    return true;
}

inline void PauseMenu_Draw(const CachedTexture& awayLogo, const CachedTexture& homeLogo) {
    PauseMenu_TrackQuarterScores();
    if (!g_sb.isPaused) {
        g_pauseMenu.open = false;
        g_pauseMenu.dismissed = false;
        g_pauseMenu.showStats = false;
        g_pauseMenu.inOptions = false;
        g_pauseMenu.touchDown = false;
        return;
    }
    if (g_pauseMenu.dismissed) return;

    g_pauseMenu.open = true;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    if (!dl) return;
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    if (sz.x <= 10.0f || sz.y <= 10.0f) return;

    const pause_detail::A3V2Layout L = pause_detail::ComputeA3V2(sz.x, sz.y);
    const float s = L.s;
    ImFont* cf = g_sbCondFont ? g_sbCondFont : ImGui::GetFont();
    ImFont* wf = g_sbWideFont ? g_sbWideFont : cf;

    const ImU32 kRed    = IM_COL32(224, 52, 62, 255);
    const ImU32 kWhite  = IM_COL32(250, 252, 255, 255);
    const ImU32 kMuted  = IM_COL32(182, 192, 210, 255);
    const ImU32 kPanel  = IM_COL32(16, 20, 27, 253);
    const ImU32 kTileBg = IM_COL32(28, 34, 44, 252);
    const ImU32 kBoxBg  = IM_COL32(22, 27, 36, 252);
    const ImU32 kBorder = IM_COL32(255, 255, 255, 52);

    // Subtle matte scrim over the live frozen 3D court on the right
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(L.sw, L.sh), IM_COL32(8, 10, 14, 114));

    // Angled matte graphite left panel (completely hides stock 2K20 sidebar)
    dl->AddQuadFilled(ImVec2(0, L.topH), ImVec2(L.topW, L.topH),
                      ImVec2(L.botW, L.sh), ImVec2(0, L.sh), kPanel);
    const float stW = 9.0f * s;
    dl->AddQuadFilled(ImVec2(L.topW, L.topH), ImVec2(L.topW + stW, L.topH),
                      ImVec2(L.botW + stW, L.sh), ImVec2(L.botW, L.sh), kRed);

    // Full-width top header bar (hides stock VC bar completely)
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(L.sw, L.topH), IM_COL32(18, 22, 30, 254));
    dl->AddRectFilled(ImVec2(0, L.topH - 3.0f * s), ImVec2(L.sw, L.topH), IM_COL32(255, 255, 255, 34));
    dl->AddRectFilled(ImVec2(0, L.topH - 3.0f * s), ImVec2(L.topW + stW, L.topH), kRed);

    // Bold MyNBA header
    const float tagFs = 29.0f * s;
    dl->AddText(wf, tagFs, ImVec2(L.padX, (L.topH - tagFs) * 0.5f), kWhite, "MyNBA");

    // Team-colored score blocks + QTR / TIME in top bar (ONLY scoreboard on screen!)
    char aSc[12], hSc[12], qStr[8], clkStr[16];
    std::snprintf(aSc, sizeof(aSc), "%d", g_sb.away.score);
    std::snprintf(hSc, sizeof(hSc), "%d", g_sb.home.score);
    sb_detail::FormatQuarter(g_sb.quarter, qStr, sizeof(qStr));
    if (g_sb.hasClock) sb_detail::FormatClock(g_sb.clockSec, clkStr, sizeof(clkStr));
    else std::snprintf(clkStr, sizeof(clkStr), "0:00");

    const float blkH = L.topH - 12.0f * s;
    const float blkY = 6.0f * s;
    const float blkW = 166.0f * s;
    const float lSz  = 38.0f * s;
    const float scoreX0 = L.padX + 148.0f * s;
    const ImU32 awayCol = (g_sb.away.primary & 0x00FFFFFFu) ? (g_sb.away.primary | 0xFF000000u) : IM_COL32(60, 42, 118, 255);
    const ImU32 homeCol = (g_sb.home.primary & 0x00FFFFFFu) ? (g_sb.home.primary | 0xFF000000u) : IM_COL32(178, 34, 48, 255);
    char aAbBuf[8] = "", hAbBuf[8] = "";
    const char* aNameFb = g_lineup.data.away.teamName[0] ? g_lineup.data.away.teamName : g_title.lineupData.away.teamName;
    const char* aKeyFb  = g_sb.away.logoKey[0] ? g_sb.away.logoKey : (g_lineup.data.away.logoKey[0] ? g_lineup.data.away.logoKey : g_title.lineupData.away.logoKey);
    const char* hNameFb = g_lineup.data.home.teamName[0] ? g_lineup.data.home.teamName : g_title.lineupData.home.teamName;
    const char* hKeyFb  = g_sb.home.logoKey[0] ? g_sb.home.logoKey : (g_lineup.data.home.logoKey[0] ? g_lineup.data.home.logoKey : g_title.lineupData.home.logoKey);
    const char* aAb = pause_detail::ResolvePauseAbbrev(g_sb.away.abbrev, aNameFb, aKeyFb, "AWY", aAbBuf);
    const char* hAb = pause_detail::ResolvePauseAbbrev(g_sb.home.abbrev, hNameFb, hKeyFb, "HME", hAbBuf);

    // Away block
    dl->AddRectFilled(ImVec2(scoreX0, blkY), ImVec2(scoreX0 + blkW, blkY + blkH), awayCol, 3.0f * s);
    if (awayLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, awayLogo, scoreX0 + 26.0f * s, L.topH * 0.5f, lSz, 1.0f);
    dl->AddText(wf, 20.0f * s, ImVec2(scoreX0 + 52.0f * s, (L.topH - 20.0f * s) * 0.5f), kWhite, aAb);
    sb_detail::DrawCenteredText(dl, wf, 28.0f * s, ImVec2(scoreX0 + blkW - 26.0f * s, L.topH * 0.5f), kWhite, aSc);

    // Home block
    const float hX0 = scoreX0 + blkW + 6.0f * s;
    dl->AddRectFilled(ImVec2(hX0, blkY), ImVec2(hX0 + blkW, blkY + blkH), homeCol, 3.0f * s);
    if (homeLogo.id != 0) wipe_detail::DrawLogoNormalized(dl, homeLogo, hX0 + 26.0f * s, L.topH * 0.5f, lSz, 1.0f);
    dl->AddText(wf, 20.0f * s, ImVec2(hX0 + 52.0f * s, (L.topH - 20.0f * s) * 0.5f), kWhite, hAb);
    sb_detail::DrawCenteredText(dl, wf, 28.0f * s, ImVec2(hX0 + blkW - 26.0f * s, L.topH * 0.5f), kWhite, hSc);

    // QTR & TIME
    const float ix = hX0 + blkW + 24.0f * s;
    dl->AddText(wf, 12.0f * s, ImVec2(ix, 12.0f * s), kMuted, "QTR");
    dl->AddText(wf, 24.0f * s, ImVec2(ix, 28.0f * s), kWhite, qStr);
    dl->AddText(wf, 12.0f * s, ImVec2(ix + 78.0f * s, 12.0f * s), kMuted, "TIME");
    dl->AddText(wf, 24.0f * s, ImVec2(ix + 78.0f * s, 28.0f * s), kWhite, clkStr);

    // Right side of top bar label
    const char* modeTitle = g_pauseMenu.inOptions ? "OPTIONS" : "PAUSE MENU";
    const float mtW = wf->CalcTextSizeA(20.0f * s, FLT_MAX, 0.0f, modeTitle).x;
    dl->AddText(wf, 20.0f * s, ImVec2(L.sw - L.padX - mtW, (L.topH - 20.0f * s) * 0.5f), kWhite, modeTitle);

    // Quarter line score box (replaces duplicate scoreboard!)
    dl->AddRectFilled(ImVec2(L.padX, L.boxY0), ImVec2(L.padX + L.gridW, L.boxY0 + L.boxH), kBoxBg, 7.0f * s);
    dl->AddRect(ImVec2(L.padX, L.boxY0), ImVec2(L.padX + L.gridW, L.boxY0 + L.boxH), kBorder, 7.0f * s, 0, 1.2f);

    const char* modeBadge = g_assoc.valid ? (g_assoc.isPlayoff ? "PLAYOFFS" : "ASSOCIATION") : "QUICK PLAY";
    const float mbW = wf->CalcTextSizeA(12.5f * s, FLT_MAX, 0.0f, modeBadge).x + 18.0f * s;
    const float mbX0 = L.padX + L.gridW - 12.0f * s - mbW;
    dl->AddRectFilled(ImVec2(mbX0, L.boxY0 + 8.0f * s), ImVec2(mbX0 + mbW, L.boxY0 + 30.0f * s), IM_COL32(38, 46, 58, 255), 4.0f * s);
    sb_detail::DrawCenteredText(dl, wf, 12.5f * s, ImVec2(mbX0 + mbW * 0.5f, L.boxY0 + 19.0f * s), kWhite, modeBadge);

    const float hdrY = L.boxY0 + 42.0f * s;
    const float r1Y  = L.boxY0 + 82.0f * s;
    const float r2Y  = L.boxY0 + 122.0f * s;
    const float colTeam = L.padX + 18.0f * s;
    const float colQ[5] = {
        L.padX + L.gridW * 0.30f, L.padX + L.gridW * 0.45f,
        L.padX + L.gridW * 0.60f, L.padX + L.gridW * 0.75f,
        L.padX + L.gridW * 0.90f
    };
    static const char* kHdrs[5] = { "1ST", "2ND", "3RD", "4TH", "TOT" };
    dl->AddText(wf, 14.0f * s, ImVec2(colTeam, hdrY), kMuted, "TEAM");
    for (int c = 0; c < 5; ++c) {
        sb_detail::DrawCenteredText(dl, wf, 14.0f * s, ImVec2(colQ[c], hdrY + 7.0f * s), kMuted, kHdrs[c]);
    }
    dl->AddLine(ImVec2(L.padX + 10.0f * s, hdrY + 24.0f * s), ImVec2(L.padX + L.gridW - 10.0f * s, hdrY + 24.0f * s), kBorder, 1.0f);

    const int curQ = std::clamp(g_sb.quarter, 1, 4);
    auto drawRow = [&](float ry, const char* ab, const int qArr[4], int tot) {
        dl->AddText(wf, 18.0f * s, ImVec2(colTeam, ry - 9.0f * s), kWhite, ab);
        for (int c = 0; c < 4; ++c) {
            char buf[8];
            if (c + 1 <= curQ) std::snprintf(buf, sizeof(buf), "%d", qArr[c]);
            else std::snprintf(buf, sizeof(buf), "-");
            sb_detail::DrawCenteredText(dl, wf, 18.0f * s, ImVec2(colQ[c], ry), (c + 1 <= curQ) ? kWhite : kMuted, buf);
        }
        char tbuf[8];
        std::snprintf(tbuf, sizeof(tbuf), "%d", tot);
        sb_detail::DrawCenteredText(dl, wf, 20.0f * s, ImVec2(colQ[4], ry), kWhite, tbuf);
    };
    drawRow(r1Y, aAb, g_pauseMenu.qAway, g_sb.away.score);
    dl->AddLine(ImVec2(L.padX + 10.0f * s, r1Y + 20.0f * s), ImVec2(L.padX + L.gridW - 10.0f * s, r1Y + 20.0f * s), IM_COL32(255, 255, 255, 22), 1.0f);
    drawRow(r2Y, hAb, g_pauseMenu.qHome, g_sb.home.score);

    // Body: either in-house OPTIONS sub-panel OR main 3x2 tile grid
    if (g_pauseMenu.inOptions) {
        static const char* kOptLabels[6] = {
            "GAME SETTINGS", "CONTROLLER", "ADVANCED CONTROLS",
            "CAMERA", "PRESENTATION", "BACK TO PAUSE"
        };
        const float rowGap = 8.0f * s;
        const float availH = (L.resY0 - 16.0f * s) - L.gridY0;
        const float rowH = (availH - rowGap * 5.0f) / 6.0f;
        for (int i = 0; i < 6; ++i) {
            const float y0 = L.gridY0 + i * (rowH + rowGap);
            const bool isFirst = (i == 0);
            const bool isBack  = (i == 5);
            dl->AddRectFilled(ImVec2(L.padX, y0), ImVec2(L.padX + L.gridW, y0 + rowH),
                              isFirst ? kRed : (isBack ? IM_COL32(36, 42, 54, 252) : kTileBg), 6.0f * s);
            dl->AddRect(ImVec2(L.padX, y0), ImVec2(L.padX + L.gridW, y0 + rowH), kBorder, 6.0f * s, 0, 1.1f);
            dl->AddText(wf, 18.0f * s, ImVec2(L.padX + 18.0f * s, y0 + (rowH - 18.0f * s) * 0.5f), kWhite, kOptLabels[i]);
            if (!isBack) {
                dl->AddText(wf, 18.0f * s, ImVec2(L.padX + L.gridW - 28.0f * s, y0 + (rowH - 18.0f * s) * 0.5f), kWhite, ">");
            }
        }
    } else {
        static const char* kLabels[6] = { "TIMEOUT", "GAME STATS", "SUBS", "OPTIONS", "CAMERA", "QUIT GAME" };
        for (int i = 0; i < 6; ++i) {
            const int col = i % 3;
            const int row = i / 3;
            const bool act = (i == g_pauseMenu.activeTile);
            const float x0 = L.padX + col * (L.tileW + L.gap);
            const float y0 = L.gridY0 + row * (L.tileH + L.gap);
            const float x1 = x0 + L.tileW;
            const float y1 = y0 + L.tileH;
            dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), act ? kRed : kTileBg, 8.0f * s);
            dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), act ? IM_COL32(255, 255, 255, 130) : kBorder, 8.0f * s, 0, 1.3f);
            pause_detail::DrawTileIcon(dl, i, ImVec2((x0 + x1) * 0.5f, y0 + L.tileH * 0.40f), L.tileH * 0.24f, kWhite, 3.0f * s);
            const float lFs = sb_detail::FitFontSize(wf, 16.5f * s, 11.5f * s, kLabels[i], L.tileW - 10.0f * s);
            sb_detail::DrawCenteredText(dl, wf, lFs, ImVec2((x0 + x1) * 0.5f, y1 - 22.0f * s), kWhite, kLabels[i]);
        }
    }

    // Wide bold crimson RESUME (or BACK) pill at bottom of left panel
    dl->AddRectFilled(ImVec2(L.padX, L.resY0), ImVec2(L.padX + L.gridW, L.resY0 + L.resH), kRed, 7.0f * s);
    sb_detail::DrawCenteredText(dl, wf, 22.0f * s, ImVec2(L.padX + L.gridW * 0.5f, L.resY0 + L.resH * 0.5f),
                                kWhite, g_pauseMenu.inOptions ? "BACK" : "RESUME");

    // Live Team / Assoc Stats card on open right arena when Game Stats is toggled
    if (g_pauseMenu.showStats) {
        const float px0 = L.topW + 34.0f * s;
        const float pw  = std::min(L.sw - px0 - 30.0f * s, 600.0f * s);
        const float ph  = 176.0f * s;
        const float py0 = (L.sh - L.qgH - L.topH - ph) * 0.5f + L.topH;
        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + ph), IM_COL32(16, 20, 27, 244), 8.0f * s);
        dl->AddRect(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + ph), IM_COL32(255, 255, 255, 70), 8.0f * s, 0, 1.2f);
        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + 3.5f * s), kRed);

        char row1[96], row2[96], row3[96];
        std::snprintf(row1, sizeof(row1), "%s  %d - %d  %s   |   FOULS: %d-%d   |   TO: %d-%d",
                      aAb, g_sb.away.score, g_sb.home.score, hAb,
                      g_sb.away.fouls, g_sb.home.fouls, g_sb.away.timeoutsLeft, g_sb.home.timeoutsLeft);
        if (g_assoc.valid) {
            std::snprintf(row2, sizeof(row2), "%s", g_assoc.footerBanner);
            std::snprintf(row3, sizeof(row3), "%s L5: %.1f / %.1f   |   %s L5: %.1f / %.1f",
                          aAb, g_assoc.away.l5Ppg, g_assoc.away.l5OppPpg,
                          hAb, g_assoc.home.l5Ppg, g_assoc.home.l5OppPpg);
        } else {
            std::snprintf(row2, sizeof(row2), "QUICK PLAY / EXHIBITION");
            std::snprintf(row3, sizeof(row3), "TAP SUBS OR OPTIONS FOR LIVE CONTROLS");
        }
        sb_detail::DrawCenteredText(dl, wf, 20.0f * s, ImVec2(px0 + pw * 0.5f, py0 + 48.0f * s), kWhite, row1);
        sb_detail::DrawCenteredText(dl, wf, 18.0f * s, ImVec2(px0 + pw * 0.5f, py0 + 96.0f * s), kRed, row2);
        sb_detail::DrawCenteredText(dl, wf, 16.0f * s, ImVec2(px0 + pw * 0.5f, py0 + 140.0f * s), kMuted, row3);
    }

    // Bottom-right matte angled badge covering stock QUIT GAME button completely
    dl->AddRectFilled(ImVec2(L.sw - L.qgW, L.sh - L.qgH), ImVec2(L.sw, L.sh), IM_COL32(14, 18, 25, 253), 6.0f * s, ImDrawFlags_RoundCornersTopLeft);
    dl->AddLine(ImVec2(L.sw - L.qgW, L.sh - L.qgH), ImVec2(L.sw, L.sh - L.qgH), kRed, 2.5f * s);
    sb_detail::DrawCenteredText(dl, wf, 22.0f * s, ImVec2(L.sw - L.qgW * 0.5f, L.sh - L.qgH * 0.5f), kWhite, "2K27 PAUSE");
}