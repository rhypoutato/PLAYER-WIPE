#pragma once
// mod_hub.h — Standalone flat 2D PLAYER-WIPE 2K27 Hub (Broadcast Control Room layout)
// Hosted cleanly via the native CREDITS screen (zero collision with SEB MODS / 2K Beats).
// Flat 2D ImGui only: zero blur, zero FBOs, 720p-scaled, touch-first.

#include "imgui.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>

struct ModHubState {
    bool open           = false;
    bool closeRequested = false;
    bool showGear       = true;   // Persisted to /sdcard/Download/pwipe_hub.cfg
    bool cfgLoaded      = false;
    int  tab            = 0;      // 0 = SCOREBUG, 1 = PRESENTATION, 2 = HUD & MENUS
    ImVec2 lastTapDown  = ImVec2(-1.0f, -1.0f);
    bool   touchDown    = false;
};

static ModHubState g_modHub;

static inline void ModHub_LoadCfg() {
    if (g_modHub.cfgLoaded) return;
    g_modHub.cfgLoaded = true;
    FILE* fp = std::fopen("/sdcard/Download/pwipe_hub.cfg", "r");
    if (!fp) return;
    char line[128];
    while (std::fgets(line, sizeof(line), fp)) {
        int v = 1;
        if (std::sscanf(line, "showGear=%d", &v) == 1) {
            g_modHub.showGear = (v != 0);
        }
    }
    std::fclose(fp);
}

static inline void ModHub_SaveCfg() {
    FILE* fp = std::fopen("/sdcard/Download/pwipe_hub.cfg", "w");
    if (!fp) return;
    std::fprintf(fp, "showGear=%d\n", g_modHub.showGear ? 1 : 0);
    std::fclose(fp);
}

static inline void ModHub_Reset() {
    g_modHub.open = false;
    g_modHub.closeRequested = false;
    g_modHub.touchDown = false;
}

static inline bool ModHub_Hit(float x, float y, const ImVec2& a, const ImVec2& b) {
    return x >= a.x && x <= b.x && y >= a.y && y <= b.y;
}

// Color palette — Broadcast Control Room (Obsidian Slate + Crimson + Warm Gold)
namespace hub_col {
    static constexpr ImU32 kBg        = IM_COL32(14, 17, 23, 250);
    static constexpr ImU32 kTopBar    = IM_COL32(18, 22, 30, 255);
    static constexpr ImU32 kCard      = IM_COL32(23, 28, 38, 255);
    static constexpr ImU32 kCardAlt   = IM_COL32(30, 36, 48, 255);
    static constexpr ImU32 kBorder    = IM_COL32(48, 56, 72, 255);
    static constexpr ImU32 kCrimson   = IM_COL32(225, 29, 72, 255);
    static constexpr ImU32 kCrimsonBg = IM_COL32(225, 29, 72, 34);
    static constexpr ImU32 kGold      = IM_COL32(245, 158, 11, 255);
    static constexpr ImU32 kText      = IM_COL32(244, 246, 250, 255);
    static constexpr ImU32 kMuted     = IM_COL32(142, 152, 170, 255);
    static constexpr ImU32 kDim       = IM_COL32(84, 92, 108, 255);
}

struct HubLayout {
    float W, H, s;
    float topH;
    ImVec2 exitA, exitB;
    ImVec2 doneA, doneB;
    ImVec2 tabA[3], tabB[3];
    float contentY0, contentY1;
    // Tab 0: 5-card carousel
    ImVec2 cardA[5], cardB[5];
    // Tab 1 (6 toggles: 3x2) & Tab 2 (4 toggles: 2x2)
    ImVec2 pTileA[6], pTileB[6];
    ImVec2 hTileA[4], hTileB[4];
};

static inline HubLayout ModHub_ComputeLayout(float W, float H) {
    HubLayout L{};
    L.W = W; L.H = H;
    L.s = std::min(W / 1280.0f, H / 720.0f);
    const float s = L.s;
    L.topH = 74.0f * s;

    L.exitA = ImVec2(28.0f * s, 16.0f * s);
    L.exitB = ImVec2(142.0f * s, 58.0f * s);

    L.doneA = ImVec2(W - 154.0f * s, 16.0f * s);
    L.doneB = ImVec2(W - 28.0f * s, 58.0f * s);

    const float tabW = 166.0f * s;
    const float tabGap = 12.0f * s;
    const float totalTabW = tabW * 3.0f + tabGap * 2.0f;
    const float tabX0 = (W - totalTabW) * 0.5f;
    for (int i = 0; i < 3; ++i) {
        L.tabA[i] = ImVec2(tabX0 + i * (tabW + tabGap), 16.0f * s);
        L.tabB[i] = ImVec2(L.tabA[i].x + tabW, 58.0f * s);
    }

    L.contentY0 = L.topH + 44.0f * s;
    L.contentY1 = H - 54.0f * s;

    // 5-card horizontal Scorebug carousel
    const float padX = 30.0f * s;
    const float gap = 16.0f * s;
    const float cW = (W - padX * 2.0f - gap * 4.0f) / 5.0f;
    const float cY0 = L.contentY0 + 14.0f * s;
    const float cY1 = L.contentY1 - 14.0f * s;
    for (int i = 0; i < 5; ++i) {
        L.cardA[i] = ImVec2(padX + i * (cW + gap), cY0);
        L.cardB[i] = ImVec2(L.cardA[i].x + cW, cY1);
    }

    // Tab 1: PRESENTATION (3x2 grid)
    {
        const float gx = 40.0f * s, gy = L.contentY0 + 20.0f * s;
        const float gGapX = 20.0f * s, gGapY = 20.0f * s;
        const float tw = (W - gx * 2.0f - gGapX * 2.0f) / 3.0f;
        const float th = (L.contentY1 - gy - 32.0f * s - gGapY) / 2.0f;
        for (int i = 0; i < 6; ++i) {
            const int r = i / 3, c = i % 3;
            L.pTileA[i] = ImVec2(gx + c * (tw + gGapX), gy + r * (th + gGapY));
            L.pTileB[i] = ImVec2(L.pTileA[i].x + tw, L.pTileA[i].y + th);
        }
    }

    // Tab 2: HUD & MENUS (2x2 grid)
    {
        const float gx = 64.0f * s, gy = L.contentY0 + 28.0f * s;
        const float gGapX = 26.0f * s, gGapY = 22.0f * s;
        const float tw = (W - gx * 2.0f - gGapX) / 2.0f;
        const float th = (L.contentY1 - gy - 44.0f * s - gGapY) / 2.0f;
        for (int i = 0; i < 4; ++i) {
            const int r = i / 2, c = i % 2;
            L.hTileA[i] = ImVec2(gx + c * (tw + gGapX), gy + r * (th + gGapY));
            L.hTileB[i] = ImVec2(L.hTileA[i].x + tw, L.hTileA[i].y + th);
        }
    }
    return L;
}

static inline void ModHub_DrawTextCentered(ImDrawList* dl, float cx, float cy, float size, ImU32 col, const char* txt) {
    ImFont* f = ImGui::GetFont();
    const ImVec2 ts = f->CalcTextSizeA(size, 10000.0f, 0.0f, txt);
    dl->AddText(f, size, ImVec2(cx - ts.x * 0.5f, cy - ts.y * 0.5f), col, txt);
}

static inline void ModHub_DrawMiniScorebug(ImDrawList* dl, const ImVec2& a, const ImVec2& b, float s, int styleIdx) {
    const float w = b.x - a.x;
    const float cx = (a.x + b.x) * 0.5f;
    const float cy = (a.y + b.y) * 0.5f;
    ImFont* f = ImGui::GetFont();

    if (styleIdx == 4) {
        // OFF card: subtle crossed-out screen icon
        const float bw = 56.0f * s, bh = 38.0f * s;
        dl->AddRect(ImVec2(cx - bw * 0.5f, cy - bh * 0.5f - 10.0f * s),
                    ImVec2(cx + bw * 0.5f, cy + bh * 0.5f - 10.0f * s), hub_col::kDim, 6.0f * s, 0, 2.5f * s);
        dl->AddLine(ImVec2(cx - bw * 0.55f, cy - bh * 0.6f - 10.0f * s),
                    ImVec2(cx + bw * 0.55f, cy + bh * 0.4f - 10.0f * s), hub_col::kDim, 2.5f * s);
        ModHub_DrawTextCentered(dl, cx, cy + 28.0f * s, 14.0f * s, hub_col::kMuted, "DEFAULT");
        ModHub_DrawTextCentered(dl, cx, cy + 48.0f * s, 11.5f * s, hub_col::kDim, "(NO SCOREBUG)");
        return;
    }

    const float barW = std::min(w - 22.0f * s, 210.0f * s);
    const float barH = 44.0f * s;
    const float x0 = cx - barW * 0.5f;
    const float y0 = cy - barH * 0.5f;
    const float x1 = x0 + barW;
    const float y1 = y0 + barH;

    if (styleIdx == 0) {
        // PRIME (2K27): sleek dark bar with symmetric team panels & glossy sheen
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(20, 24, 34, 255), 7.0f * s);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + barW * 0.34f, y1), IM_COL32(24, 72, 148, 255), 7.0f * s, ImDrawFlags_RoundCornersLeft);
        dl->AddRectFilled(ImVec2(x0 + barW * 0.34f, y0), ImVec2(x0 + barW * 0.68f, y1), IM_COL32(180, 32, 50, 255));
        // Glossy top sheen (top 36%, alpha 38 -> 0)
        dl->AddRectFilledMultiColor(ImVec2(x0 + 2.0f * s, y0 + 1.0f * s),
                                    ImVec2(x1 - 2.0f * s, y0 + barH * 0.36f),
                                    IM_COL32(255, 255, 255, 38), IM_COL32(255, 255, 255, 38),
                                    IM_COL32(255, 255, 255, 0), IM_COL32(255, 255, 255, 0));
        dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(90, 102, 124, 180), 7.0f * s, 0, 1.2f * s);
        ModHub_DrawTextCentered(dl, x0 + barW * 0.17f, cy, 13.0f * s, hub_col::kText, "GSW 84");
        ModHub_DrawTextCentered(dl, x0 + barW * 0.51f, cy, 13.0f * s, hub_col::kText, "TOR 82");
        ModHub_DrawTextCentered(dl, x0 + barW * 0.84f, cy - 6.0f * s, 10.5f * s, hub_col::kText, "4TH 2:14");
        ModHub_DrawTextCentered(dl, x0 + barW * 0.84f, cy + 9.0f * s, 10.5f * s, hub_col::kGold, "14");
    } else if (styleIdx == 1) {
        // NBC: crisp light/white bar with blue & red panels
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(238, 241, 246, 255), 5.0f * s);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + barW * 0.34f, y1), IM_COL32(18, 66, 138, 255), 5.0f * s, ImDrawFlags_RoundCornersLeft);
        dl->AddRectFilled(ImVec2(x0 + barW * 0.34f, y0), ImVec2(x0 + barW * 0.68f, y1), IM_COL32(170, 26, 44, 255));
        ModHub_DrawTextCentered(dl, x0 + barW * 0.17f, cy, 13.0f * s, hub_col::kText, "GSW 84");
        ModHub_DrawTextCentered(dl, x0 + barW * 0.51f, cy, 13.0f * s, hub_col::kText, "TOR 82");
        ModHub_DrawTextCentered(dl, x0 + barW * 0.84f, cy, 11.0f * s, IM_COL32(22, 26, 34, 255), "4TH 2:14");
    } else if (styleIdx == 2) {
        // FANDUEL: bold blue accent broadcast strip
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(18, 92, 212, 255), 6.0f * s);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + barW * 0.34f, y1 - 12.0f * s), IM_COL32(84, 42, 138, 255), 6.0f * s, ImDrawFlags_RoundCornersTopLeft);
        dl->AddRectFilled(ImVec2(x0 + barW * 0.34f, y0), ImVec2(x0 + barW * 0.68f, y1 - 12.0f * s), IM_COL32(12, 122, 74, 255));
        ModHub_DrawTextCentered(dl, x0 + barW * 0.17f, y0 + 16.0f * s, 12.5f * s, hub_col::kText, "LAL 71");
        ModHub_DrawTextCentered(dl, x0 + barW * 0.51f, y0 + 16.0f * s, 12.5f * s, hub_col::kText, "BOS 68");
        ModHub_DrawTextCentered(dl, x0 + barW * 0.84f, y0 + 16.0f * s, 10.5f * s, hub_col::kText, "2ND");
        dl->AddText(f, 10.0f * s, ImVec2(cx - 26.0f * s, y1 - 13.0f * s), IM_COL32(220, 236, 255, 255), "LIVE  •  4:02");
    } else {
        // 2K25: minimal dark-slate + crimson bottom line
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(26, 28, 34, 255), 4.0f * s);
        dl->AddRectFilled(ImVec2(x0, y1 - 5.0f * s), ImVec2(x1, y1), IM_COL32(185, 28, 52, 255), 2.0f * s);
        ModHub_DrawTextCentered(dl, x0 + barW * 0.22f, cy - 2.0f * s, 12.5f * s, hub_col::kText, "MIL 55");
        ModHub_DrawTextCentered(dl, x0 + barW * 0.54f, cy - 2.0f * s, 12.5f * s, hub_col::kText, "PHX 52");
        ModHub_DrawTextCentered(dl, x0 + barW * 0.84f, cy - 2.0f * s, 10.5f * s, hub_col::kMuted, "1ST 5:09");
    }
}

static inline void ModHub_DrawToggleTile(ImDrawList* dl, const ImVec2& a, const ImVec2& b, float s,
                                         const char* title, const char* desc, bool on) {
    dl->AddRectFilled(a, b, on ? IM_COL32(28, 32, 44, 255) : hub_col::kCard, 12.0f * s);
    dl->AddRect(a, b, on ? hub_col::kCrimson : hub_col::kBorder, 12.0f * s, 0, on ? 2.0f * s : 1.2f * s);
    ImFont* f = ImGui::GetFont();
    dl->AddText(f, 19.0f * s, ImVec2(a.x + 22.0f * s, a.y + 22.0f * s), hub_col::kText, title);
    dl->AddText(f, 13.0f * s, ImVec2(a.x + 22.0f * s, a.y + 50.0f * s), hub_col::kMuted, desc);

    // Pill switch bottom-right
    const float sw = 74.0f * s, sh = 30.0f * s;
    const ImVec2 sa(b.x - 22.0f * s - sw, b.y - 20.0f * s - sh);
    const ImVec2 sb(sa.x + sw, sa.y + sh);
    dl->AddRectFilled(sa, sb, on ? hub_col::kCrimson : IM_COL32(52, 58, 72, 255), sh * 0.5f);
    const float knobX = on ? (sb.x - sh * 0.5f) : (sa.x + sh * 0.5f);
    dl->AddCircleFilled(ImVec2(knobX, (sa.y + sb.y) * 0.5f), sh * 0.36f, hub_col::kText);
    ModHub_DrawTextCentered(dl, on ? (sa.x + 26.0f * s) : (sb.x - 26.0f * s),
                            (sa.y + sb.y) * 0.5f, 11.5f * s,
                            on ? hub_col::kText : hub_col::kMuted, on ? "ON" : "OFF");
}

template <typename CfgT>
static inline bool ModHub_HandleTouch(float x, float y, int action, CfgT& cfg) {
    if (!g_modHub.open) return false;
    ModHub_LoadCfg();
    if (action == 0) {
        g_modHub.touchDown = true;
        g_modHub.lastTapDown = ImVec2(x, y);
        return true;
    }
    if (action != 1 || !g_modHub.touchDown) return true;
    g_modHub.touchDown = false;

    const ImVec2 dsz = ImGui::GetIO().DisplaySize;
    if (dsz.x <= 1.0f || dsz.y <= 1.0f) return true;
    const HubLayout L = ModHub_ComputeLayout(dsz.x, dsz.y);

    // EXIT / APPLY
    if (ModHub_Hit(x, y, L.exitA, L.exitB) || ModHub_Hit(x, y, L.doneA, L.doneB)) {
        ModHub_SaveCfg();
        g_modHub.open = false;
        g_modHub.closeRequested = true;
        return true;
    }

    // Tabs
    for (int i = 0; i < 3; ++i) {
        if (ModHub_Hit(x, y, L.tabA[i], L.tabB[i])) {
            g_modHub.tab = i;
            return true;
        }
    }

    // Tab 0: Scorebug 5-card carousel
    if (g_modHub.tab == 0) {
        for (int i = 0; i < 5; ++i) {
            if (ModHub_Hit(x, y, L.cardA[i], L.cardB[i])) {
                if (i == 4) {
                    cfg.scorebug = false;
                } else {
                    cfg.scorebug = true;
                    cfg.scorebugStyle = i;
                }
                return true;
            }
        }
    } else if (g_modHub.tab == 1) {
        // Tab 1: Presentation
        if (ModHub_Hit(x, y, L.pTileA[0], L.pTileB[0])) cfg.playerWipe = !cfg.playerWipe;
        else if (ModHub_Hit(x, y, L.pTileA[1], L.pTileB[1])) cfg.lineup = !cfg.lineup;
        else if (ModHub_Hit(x, y, L.pTileA[2], L.pTileB[2])) cfg.tipOffBar = !cfg.tipOffBar;
        else if (ModHub_Hit(x, y, L.pTileA[3], L.pTileB[3])) cfg.halftime = !cfg.halftime;
        else if (ModHub_Hit(x, y, L.pTileA[4], L.pTileB[4])) cfg.qtrBanners = !cfg.qtrBanners;
        else if (ModHub_Hit(x, y, L.pTileA[5], L.pTileB[5])) cfg.insights = !cfg.insights;
    } else {
        // Tab 2: HUD & Menus
        if (ModHub_Hit(x, y, L.hTileA[0], L.hTileB[0])) cfg.pauseMenu = !cfg.pauseMenu;
        else if (ModHub_Hit(x, y, L.hTileA[1], L.hTileB[1])) cfg.subMenu = !cfg.subMenu;
        else if (ModHub_Hit(x, y, L.hTileA[2], L.hTileB[2])) {
            g_modHub.showGear = !g_modHub.showGear;
            ModHub_SaveCfg();
        } else if (ModHub_Hit(x, y, L.hTileA[3], L.hTileB[3])) cfg.scorebug = !cfg.scorebug;
    }
    return true;
}

template <typename CfgT>
static inline void ModHub_Draw(const CfgT& cfg) {
    if (!g_modHub.open) return;
    ModHub_LoadCfg();

    const ImVec2 dsz = ImGui::GetIO().DisplaySize;
    if (dsz.x <= 1.0f || dsz.y <= 1.0f) return;
    const HubLayout L = ModHub_ComputeLayout(dsz.x, dsz.y);
    const float s = L.s;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* f = ImGui::GetFont();

    // Full-screen obsidian backdrop
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), dsz, hub_col::kBg);

    // Top bar
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(L.W, L.topH), hub_col::kTopBar);
    dl->AddLine(ImVec2(0.0f, L.topH), ImVec2(L.W, L.topH), hub_col::kBorder, 1.5f * s);
    // Subtle crimson top accent line
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(L.W, 3.0f * s), hub_col::kCrimson);

    // < EXIT pill
    dl->AddRectFilled(L.exitA, L.exitB, hub_col::kCardAlt, 8.0f * s);
    dl->AddRect(L.exitA, L.exitB, hub_col::kBorder, 8.0f * s, 0, 1.2f * s);
    ModHub_DrawTextCentered(dl, (L.exitA.x + L.exitB.x) * 0.5f, (L.exitA.y + L.exitB.y) * 0.5f,
                            14.5f * s, hub_col::kText, "<  EXIT");

    // DONE / APPLY pill
    dl->AddRectFilled(L.doneA, L.doneB, hub_col::kCrimson, 8.0f * s);
    ModHub_DrawTextCentered(dl, (L.doneA.x + L.doneB.x) * 0.5f, (L.doneA.y + L.doneB.y) * 0.5f,
                            14.5f * s, hub_col::kText, "DONE");

    // Center tabs
    static const char* kTabs[3] = { "SCOREBUG", "PRESENTATION", "HUD & MENUS" };
    for (int i = 0; i < 3; ++i) {
        const bool act = (g_modHub.tab == i);
        if (act) {
            dl->AddRectFilled(L.tabA[i], L.tabB[i], hub_col::kCard, 6.0f * s);
            dl->AddRectFilled(ImVec2(L.tabA[i].x + 12.0f * s, L.tabB[i].y - 3.5f * s),
                              ImVec2(L.tabB[i].x - 12.0f * s, L.tabB[i].y), hub_col::kCrimson, 2.0f * s);
        }
        ModHub_DrawTextCentered(dl, (L.tabA[i].x + L.tabB[i].x) * 0.5f,
                                (L.tabA[i].y + L.tabB[i].y) * 0.5f - 1.0f * s,
                                14.5f * s, act ? hub_col::kText : hub_col::kMuted, kTabs[i]);
    }

    // Section header
    static const char* kSecTitle[3] = {
        "SELECT BROADCAST THEME  •  SCOREBUG",
        "PRESENTATION & OVERLAYS",
        "HUD, MENUS & IN-GAME GEAR"
    };
    dl->AddText(f, 14.0f * s, ImVec2(32.0f * s, L.topH + 16.0f * s), hub_col::kMuted, kSecTitle[g_modHub.tab]);

    if (g_modHub.tab == 0) {
        // 5-Card Horizontal Scorebug Carousel
        static const char* kNames[5] = { "PRIME 2K27", "NBC", "FANDUEL", "2K25", "OFF" };
        const int activeIdx = cfg.scorebug ? std::clamp(cfg.scorebugStyle, 0, 3) : 4;
        for (int i = 0; i < 5; ++i) {
            const bool act = (i == activeIdx);
            const ImVec2 a = L.cardA[i], b = L.cardB[i];
            dl->AddRectFilled(a, b, act ? IM_COL32(28, 30, 42, 255) : hub_col::kCard, 12.0f * s);
            if (act) {
                dl->AddRectFilled(a, ImVec2(b.x, a.y + 6.0f * s), hub_col::kCrimson, 12.0f * s, ImDrawFlags_RoundCornersTop);
            }
            dl->AddRect(a, b, act ? hub_col::kCrimson : hub_col::kBorder, 12.0f * s, 0, act ? 2.5f * s : 1.2f * s);

            // Preview box area (upper 65%)
            const ImVec2 pA(a.x + 10.0f * s, a.y + 38.0f * s);
            const ImVec2 pB(b.x - 10.0f * s, b.y - 78.0f * s);
            dl->AddRectFilled(pA, pB, IM_COL32(14, 17, 24, 255), 8.0f * s);
            ModHub_DrawMiniScorebug(dl, pA, pB, s, i);

            // ACTIVE pill top-right
            if (act) {
                const ImVec2 ba(b.x - 76.0f * s, a.y + 12.0f * s);
                const ImVec2 bb(b.x - 12.0f * s, a.y + 32.0f * s);
                dl->AddRectFilled(ba, bb, hub_col::kCrimson, 10.0f * s);
                ModHub_DrawTextCentered(dl, (ba.x + bb.x) * 0.5f, (ba.y + bb.y) * 0.5f, 10.5f * s, hub_col::kText, "ACTIVE");
            }

            // Label bottom
            ModHub_DrawTextCentered(dl, (a.x + b.x) * 0.5f, b.y - 38.0f * s,
                                    16.5f * s, act ? hub_col::kText : hub_col::kMuted, kNames[i]);
        }
    } else if (g_modHub.tab == 1) {
        ModHub_DrawToggleTile(dl, L.pTileA[0], L.pTileB[0], s, "PLAYER WIPE", "Animated star replay card", cfg.playerWipe);
        ModHub_DrawToggleTile(dl, L.pTileA[1], L.pTileB[1], s, "STARTING LINEUP", "Pregame starting 5 graphic", cfg.lineup);
        ModHub_DrawToggleTile(dl, L.pTileA[2], L.pTileB[2], s, "TIP-OFF BAR", "Opening matchup banner", cfg.tipOffBar);
        ModHub_DrawToggleTile(dl, L.pTileA[3], L.pTileB[3], s, "HALFTIME REPORT", "Custom halftime summary", cfg.halftime);
        ModHub_DrawToggleTile(dl, L.pTileA[4], L.pTileB[4], s, "QUARTER BANNERS", "End & start of quarter cards", cfg.qtrBanners);
        ModHub_DrawToggleTile(dl, L.pTileA[5], L.pTileB[5], s, "INSIGHTS", "Broadcast stats & trivia", cfg.insights);
    } else {
        ModHub_DrawToggleTile(dl, L.hTileA[0], L.hTileB[0], s, "CUSTOM PAUSE MENU", "Replace stock pause UI", cfg.pauseMenu);
        ModHub_DrawToggleTile(dl, L.hTileA[1], L.hTileB[1], s, "SUB MENU PILL", "Quick on-court substitution bar", cfg.subMenu);
        ModHub_DrawToggleTile(dl, L.hTileA[2], L.hTileB[2], s, "IN-GAME GEAR BUTTON", "Show floating gear during play", g_modHub.showGear);
        ModHub_DrawToggleTile(dl, L.hTileA[3], L.hTileB[3], s, "SCOREBUG OVERLAY", "Master scorebug on/off switch", cfg.scorebug);
    }

    // Bottom status bar
    dl->AddLine(ImVec2(0.0f, L.H - 42.0f * s), ImVec2(L.W, L.H - 42.0f * s), hub_col::kBorder, 1.0f * s);
    char foot[128];
    std::snprintf(foot, sizeof(foot),
                  "PLAYER-WIPE 2K27  •  Tap a card to apply  •  In-game gear: %s",
                  g_modHub.showGear ? "ON" : "OFF");
    ModHub_DrawTextCentered(dl, L.W * 0.5f, L.H - 21.0f * s, 12.5f * s, hub_col::kMuted, foot);
}