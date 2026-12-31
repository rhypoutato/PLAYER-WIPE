#pragma once
// mod_hub.h — Pass 3: Flat 2D "PATATAS MODS" Hub (2-tab vertical list layout)
// Hosted cleanly via the native CREDITS screen (zero collision with SEB MODS / 2K Beats).
// Verified exit state from pwipe_credits_dis.txt: *(uint32_t*)(gameBase + 0x26848a0) = 6u (DONE).
// Flat 2D ImGui only: zero blur, zero FBOs, 720p-scaled, Eurostile/Barlow/Bold TTF fonts.

#include "imgui.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>

struct ModHubState {
    bool   open           = false;
    bool   closeRequested = false;
    double closeUntilSec  = -1.0;
    bool   showGear       = true;   // Persisted to /sdcard/Download/pwipe_hub.cfg
    bool   cfgLoaded      = false;
    int    tab            = 0;      // 0 = SCOREBUG & HUD, 1 = PRESENTATION
    bool   touchDown      = false;
};

static ModHubState g_modHub;

static inline double ModHub_MonoSec() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<double>(ts.tv_sec) + static_cast<double>(ts.tv_nsec) * 1e-9;
}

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

static inline void ModHub_RequestClose() {
    ModHub_SaveCfg();
    g_modHub.open = false;
    g_modHub.closeRequested = true;
    g_modHub.closeUntilSec = ModHub_MonoSec() + 2.50;
    g_modHub.touchDown = false;
}

static inline void ModHub_Reset() {
    g_modHub.open = false;
    g_modHub.closeRequested = false;
    g_modHub.touchDown = false;
}

static inline bool ModHub_Hit(float x, float y, const ImVec2& a, const ImVec2& b, float pad = 0.0f) {
    return x >= (a.x - pad) && x <= (b.x + pad) && y >= (a.y - pad) && y <= (b.y + pad);
}

namespace hub_col {
    static constexpr ImU32 kBg        = IM_COL32(12, 15, 21, 252);
    static constexpr ImU32 kTopBar    = IM_COL32(17, 21, 30, 255);
    static constexpr ImU32 kCard      = IM_COL32(21, 26, 36, 255);
    static constexpr ImU32 kCardSub   = IM_COL32(18, 22, 31, 255);
    static constexpr ImU32 kCardAct   = IM_COL32(27, 31, 44, 255);
    static constexpr ImU32 kCardAlt   = IM_COL32(31, 37, 50, 255);
    static constexpr ImU32 kBorder    = IM_COL32(48, 57, 74, 255);
    static constexpr ImU32 kBorderHi  = IM_COL32(82, 95, 120, 255);
    static constexpr ImU32 kCrimson   = IM_COL32(225, 29, 72, 255);
    static constexpr ImU32 kCrimsonDm = IM_COL32(225, 29, 72, 110);
    static constexpr ImU32 kText      = IM_COL32(246, 248, 252, 255);
    static constexpr ImU32 kMuted     = IM_COL32(150, 160, 180, 255);
    static constexpr ImU32 kDim       = IM_COL32(94, 104, 122, 255);
}

struct HubLayout {
    float W, H, s;
    float topH;
    ImVec2 exitA, exitB;
    ImVec2 doneA, doneB;
    ImVec2 tabA[2], tabB[2];
    float contentY0, contentY1;
    // Tab 0: Scorebug master + 5 indented theme rows + 3 HUD/menu rows
    ImVec2 sbMasterA, sbMasterB;
    ImVec2 sbSubA[5], sbSubB[5];
    ImVec2 hudRowA[3], hudRowB[3];
    // Tab 1: 6 Presentation rows
    ImVec2 pRowA[6], pRowB[6];
};

template <typename CfgT>
static inline HubLayout ModHub_ComputeLayout(float W, float H, const CfgT& cfg) {
    HubLayout L{};
    L.W = W; L.H = H;
    L.s = std::min(W / 1280.0f, H / 720.0f);
    const float s = L.s;
    L.topH = 76.0f * s;

    L.exitA = ImVec2(28.0f * s, 16.0f * s);
    L.exitB = ImVec2(150.0f * s, 60.0f * s);

    L.doneA = ImVec2(W - 156.0f * s, 16.0f * s);
    L.doneB = ImVec2(W - 28.0f * s, 60.0f * s);

    const float tabW = 224.0f * s;
    const float tabGap = 14.0f * s;
    const float tabX0 = (W - (tabW * 2.0f + tabGap)) * 0.5f;
    for (int i = 0; i < 2; ++i) {
        L.tabA[i] = ImVec2(tabX0 + i * (tabW + tabGap), 15.0f * s);
        L.tabB[i] = ImVec2(L.tabA[i].x + tabW, 61.0f * s);
    }

    L.contentY0 = L.topH + 46.0f * s;
    L.contentY1 = H - 52.0f * s;

    // Tab 0: SCOREBUG & HUD (single clean vertical list, Scorebug styles nested under master row)
    {
        const float rx0 = 56.0f * s;
        const float rx1 = W - 56.0f * s;
        const float subX0 = rx0 + 44.0f * s;
        float y = L.contentY0 + 6.0f * s;
        const float avail = (L.contentY1 - 6.0f * s) - y;

        const bool expanded = cfg.scorebug;
        const float mH = expanded ? 60.0f * s : 72.0f * s;
        const float subH = 40.0f * s;
        const float subGap = 5.0f * s;
        const float rowGap = expanded ? 9.0f * s : 14.0f * s;
        const float hH = expanded
            ? std::clamp((avail - mH - 5.0f * (subH + subGap) - 3.0f * rowGap - 8.0f * s) / 3.0f, 48.0f * s, 64.0f * s)
            : 72.0f * s;

        L.sbMasterA = ImVec2(rx0, y);
        L.sbMasterB = ImVec2(rx1, y + mH);
        y += mH + (expanded ? 8.0f * s : rowGap);

        for (int i = 0; i < 5; ++i) {
            if (expanded) {
                L.sbSubA[i] = ImVec2(subX0, y);
                L.sbSubB[i] = ImVec2(rx1, y + subH);
                y += subH + subGap;
            } else {
                L.sbSubA[i] = ImVec2(-10.0f, -10.0f);
                L.sbSubB[i] = ImVec2(-10.0f, -10.0f);
            }
        }
        if (expanded) y += 6.0f * s;

        for (int i = 0; i < 3; ++i) {
            L.hudRowA[i] = ImVec2(rx0, y);
            L.hudRowB[i] = ImVec2(rx1, y + hH);
            y += hH + rowGap;
        }
    }

    // Tab 1: PRESENTATION vertical list (6 crisp rows)
    {
        const float rx0 = 56.0f * s;
        const float rx1 = W - 56.0f * s;
        const float rGap = 10.0f * s;
        const float availH = (L.contentY1 - 8.0f * s) - (L.contentY0 + 8.0f * s);
        const float rh = (availH - rGap * 5.0f) / 6.0f;
        for (int i = 0; i < 6; ++i) {
            const float y0 = L.contentY0 + 8.0f * s + i * (rh + rGap);
            L.pRowA[i] = ImVec2(rx0, y0);
            L.pRowB[i] = ImVec2(rx1, y0 + rh);
        }
    }
    return L;
}

static inline ImFont* ModHub_PickFont(ImFont* preferred) {
    return preferred ? preferred : ImGui::GetFont();
}

static inline void ModHub_DrawTextCentered(ImDrawList* dl, ImFont* font, float cx, float cy,
                                           float size, ImU32 col, const char* txt) {
    ImFont* f = ModHub_PickFont(font);
    const ImVec2 ts = f->CalcTextSizeA(size, 10000.0f, 0.0f, txt);
    dl->AddText(f, size, ImVec2(cx - ts.x * 0.5f, cy - ts.y * 0.5f), col, txt);
}

static inline void ModHub_DrawPillSwitch(ImDrawList* dl, ImFont* font, const ImVec2& sa, const ImVec2& sb,
                                         float s, bool on) {
    const float sh = sb.y - sa.y;
    dl->AddRectFilled(sa, sb, on ? hub_col::kCrimson : IM_COL32(52, 59, 74, 255), sh * 0.5f);
    const float knobX = on ? (sb.x - sh * 0.5f) : (sa.x + sh * 0.5f);
    dl->AddCircleFilled(ImVec2(knobX, (sa.y + sb.y) * 0.5f), sh * 0.36f, hub_col::kText);
    ModHub_DrawTextCentered(dl, font, on ? (sa.x + 25.0f * s) : (sb.x - 25.0f * s),
                            (sa.y + sb.y) * 0.5f, 12.0f * s,
                            on ? hub_col::kText : hub_col::kMuted, on ? "ON" : "OFF");
}

static inline void ModHub_DrawListRow(ImDrawList* dl, const ImVec2& a, const ImVec2& b, float s,
                                      int idx, const char* title, const char* desc, bool on,
                                      ImFont* boldF, ImFont* condF) {
    ImFont* fB = ModHub_PickFont(boldF);
    ImFont* fC = ModHub_PickFont(condF);
    dl->AddRectFilled(a, b, on ? hub_col::kCardAct : hub_col::kCard, 10.0f * s);
    if (on) {
        dl->AddRectFilled(a, ImVec2(a.x + 5.0f * s, b.y), hub_col::kCrimson, 10.0f * s, ImDrawFlags_RoundCornersLeft);
    }
    dl->AddRect(a, b, on ? hub_col::kBorderHi : hub_col::kBorder, 10.0f * s, 0, 1.2f * s);

    char numBuf[8];
    std::snprintf(numBuf, sizeof(numBuf), "%02d", idx + 1);
    const float cy = (a.y + b.y) * 0.5f;
    const float h = b.y - a.y;
    ModHub_DrawTextCentered(dl, fC, a.x + 34.0f * s, cy, 17.5f * s, on ? hub_col::kCrimson : hub_col::kDim, numBuf);
    dl->AddText(fB, (h < 58.0f * s ? 18.5f : 20.5f) * s, ImVec2(a.x + 64.0f * s, cy - 19.0f * s), hub_col::kText, title);
    dl->AddText(fC, 14.0f * s, ImVec2(a.x + 64.0f * s, cy + 4.0f * s), hub_col::kMuted, desc);

    const float sw = 76.0f * s, sh = 30.0f * s;
    const ImVec2 sa(b.x - 22.0f * s - sw, cy - sh * 0.5f);
    const ImVec2 sb(sa.x + sw, sa.y + sh);
    ModHub_DrawPillSwitch(dl, fB, sa, sb, s, on);
}

static inline void ModHub_DrawSubStyleRow(ImDrawList* dl, const ImVec2& a, const ImVec2& b, float s,
                                          const char* title, const char* desc, bool selected,
                                          ImFont* boldF, ImFont* condF) {
    ImFont* fB = ModHub_PickFont(boldF);
    ImFont* fC = ModHub_PickFont(condF);
    dl->AddRectFilled(a, b, selected ? IM_COL32(34, 24, 34, 255) : hub_col::kCardSub, 8.0f * s);
    dl->AddRect(a, b, selected ? hub_col::kCrimson : hub_col::kBorder, 8.0f * s, 0, selected ? 1.8f * s : 1.0f * s);

    // Connector tick from parent spine
    const float cy = (a.y + b.y) * 0.5f;
    dl->AddLine(ImVec2(a.x - 22.0f * s, cy), ImVec2(a.x - 2.0f * s, cy),
                selected ? hub_col::kCrimson : hub_col::kCrimsonDm, 1.8f * s);

    // Radio indicator circle
    dl->AddCircle(ImVec2(a.x + 22.0f * s, cy), 8.0f * s, selected ? hub_col::kCrimson : hub_col::kDim, 16, 1.8f * s);
    if (selected) dl->AddCircleFilled(ImVec2(a.x + 22.0f * s, cy), 4.5f * s, hub_col::kCrimson, 16);

    dl->AddText(fB, 16.5f * s, ImVec2(a.x + 42.0f * s, cy - 10.5f * s), selected ? hub_col::kText : hub_col::kMuted, title);
    dl->AddText(fC, 13.8f * s, ImVec2(a.x + 198.0f * s, cy - 8.5f * s), selected ? hub_col::kMuted : hub_col::kDim, desc);

    if (selected) {
        const ImVec2 ba(b.x - 94.0f * s, cy - 11.5f * s);
        const ImVec2 bb(b.x - 16.0f * s, cy + 11.5f * s);
        dl->AddRectFilled(ba, bb, hub_col::kCrimson, 11.0f * s);
        ModHub_DrawTextCentered(dl, fB, (ba.x + bb.x) * 0.5f, (ba.y + bb.y) * 0.5f, 11.0f * s, hub_col::kText, "ACTIVE");
    }
}

template <typename CfgT>
static inline bool ModHub_HandleTouch(float x, float y, int action, CfgT& cfg) {
    if (!g_modHub.open) return false;
    ModHub_LoadCfg();
    if (action == 0) {
        g_modHub.touchDown = true;
        return true;
    }
    if (action != 1 || !g_modHub.touchDown) return true;
    g_modHub.touchDown = false;

    const ImVec2 dsz = ImGui::GetIO().DisplaySize;
    if (dsz.x <= 1.0f || dsz.y <= 1.0f) return true;
    const HubLayout L = ModHub_ComputeLayout(dsz.x, dsz.y, cfg);

    if (ModHub_Hit(x, y, L.exitA, L.exitB, 16.0f * L.s) ||
        ModHub_Hit(x, y, L.doneA, L.doneB, 16.0f * L.s)) {
        ModHub_RequestClose();
        return true;
    }

    for (int i = 0; i < 2; ++i) {
        if (ModHub_Hit(x, y, L.tabA[i], L.tabB[i], 8.0f * L.s)) {
            g_modHub.tab = i;
            return true;
        }
    }

    if (g_modHub.tab == 0) {
        if (ModHub_Hit(x, y, L.sbMasterA, L.sbMasterB)) {
            cfg.scorebug = !cfg.scorebug;
            return true;
        }
        if (cfg.scorebug) {
            for (int i = 0; i < 5; ++i) {
                if (ModHub_Hit(x, y, L.sbSubA[i], L.sbSubB[i])) {
                    cfg.scorebugStyle = i;
                    return true;
                }
            }
        }
        if (ModHub_Hit(x, y, L.hudRowA[0], L.hudRowB[0])) cfg.pauseMenu = !cfg.pauseMenu;
        else if (ModHub_Hit(x, y, L.hudRowA[1], L.hudRowB[1])) cfg.subMenu = !cfg.subMenu;
        else if (ModHub_Hit(x, y, L.hudRowA[2], L.hudRowB[2])) {
            g_modHub.showGear = !g_modHub.showGear;
            ModHub_SaveCfg();
        }
    } else {
        if (ModHub_Hit(x, y, L.pRowA[0], L.pRowB[0])) cfg.playerWipe = !cfg.playerWipe;
        else if (ModHub_Hit(x, y, L.pRowA[1], L.pRowB[1])) cfg.lineup = !cfg.lineup;
        else if (ModHub_Hit(x, y, L.pRowA[2], L.pRowB[2])) cfg.tipOffBar = !cfg.tipOffBar;
        else if (ModHub_Hit(x, y, L.pRowA[3], L.pRowB[3])) cfg.halftime = !cfg.halftime;
        else if (ModHub_Hit(x, y, L.pRowA[4], L.pRowB[4])) cfg.qtrBanners = !cfg.qtrBanners;
        else if (ModHub_Hit(x, y, L.pRowA[5], L.pRowB[5])) cfg.insights = !cfg.insights;
    }
    return true;
}

template <typename CfgT>
static inline void ModHub_Draw(const CfgT& cfg, ImFont* boldFont = nullptr, ImFont* condFont = nullptr, ImFont* headerFont = nullptr) {
    if (!g_modHub.open) return;
    ModHub_LoadCfg();

    ImFont* fB = ModHub_PickFont(boldFont);
    ImFont* fC = ModHub_PickFont(condFont);
    ImFont* fH = ModHub_PickFont(headerFont ? headerFont : boldFont); // Eurostile header font

    const ImVec2 dsz = ImGui::GetIO().DisplaySize;
    if (dsz.x <= 1.0f || dsz.y <= 1.0f) return;
    const HubLayout L = ModHub_ComputeLayout(dsz.x, dsz.y, cfg);
    const float s = L.s;
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    // Backdrop + top bar
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), dsz, hub_col::kBg);
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(L.W, L.topH), hub_col::kTopBar);
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(L.W, 3.0f * s), hub_col::kCrimson);
    dl->AddLine(ImVec2(0.0f, L.topH), ImVec2(L.W, L.topH), hub_col::kBorder, 1.5f * s);

    // < EXIT pill
    dl->AddRectFilled(L.exitA, L.exitB, hub_col::kCardAlt, 8.0f * s);
    dl->AddRect(L.exitA, L.exitB, hub_col::kBorderHi, 8.0f * s, 0, 1.3f * s);
    ModHub_DrawTextCentered(dl, fH, (L.exitA.x + L.exitB.x) * 0.5f, (L.exitA.y + L.exitB.y) * 0.5f,
                            15.5f * s, hub_col::kText, "< EXIT");

    // DONE pill
    dl->AddRectFilled(L.doneA, L.doneB, hub_col::kCrimson, 8.0f * s);
    ModHub_DrawTextCentered(dl, fH, (L.doneA.x + L.doneB.x) * 0.5f, (L.doneA.y + L.doneB.y) * 0.5f,
                            16.0f * s, hub_col::kText, "DONE");

    // 2 clean Eurostile tabs
    static const char* kTabs[2] = { "SCOREBUG & HUD", "PRESENTATION" };
    for (int i = 0; i < 2; ++i) {
        const bool act = (g_modHub.tab == i);
        if (act) {
            dl->AddRectFilled(L.tabA[i], L.tabB[i], hub_col::kCard, 7.0f * s);
            dl->AddRectFilled(ImVec2(L.tabA[i].x + 14.0f * s, L.tabB[i].y - 3.5f * s),
                              ImVec2(L.tabB[i].x - 14.0f * s, L.tabB[i].y), hub_col::kCrimson, 2.0f * s);
        }
        ModHub_DrawTextCentered(dl, fH, (L.tabA[i].x + L.tabB[i].x) * 0.5f,
                                (L.tabA[i].y + L.tabB[i].y) * 0.5f - 1.0f * s,
                                15.5f * s, act ? hub_col::kText : hub_col::kMuted, kTabs[i]);
    }

    // Section heading in Eurostile
    dl->AddText(fH, 14.5f * s, ImVec2(56.0f * s, L.topH + 15.0f * s), hub_col::kMuted,
                g_modHub.tab == 0 ? "PATATAS MODS  •  SCOREBUG, HUD & MENUS" : "PATATAS MODS  •  PRESENTATION & OVERLAYS");

    if (g_modHub.tab == 0) {
        ModHub_DrawListRow(dl, L.sbMasterA, L.sbMasterB, s, 0, "SCOREBUG OVERLAY",
                           cfg.scorebug ? "Active — choose a broadcast style below" : "Off — using default / hidden scoreboard",
                           cfg.scorebug, fB, fC);

        if (cfg.scorebug) {
            // Vertical crimson spine connecting sub-menu rows to SCOREBUG OVERLAY
            const float spineX = L.sbSubA[0].x - 22.0f * s;
            dl->AddLine(ImVec2(spineX, L.sbMasterB.y), ImVec2(spineX, (L.sbSubA[4].y + L.sbSubB[4].y) * 0.5f),
                        hub_col::kCrimsonDm, 1.8f * s);

            static const char* kNames[5] = { "PRIME 2K27", "NBC", "FANDUEL", "2K25", "NBC V2" };
            static const char* kDescs[5] = {
                "Dark glossy bar, symmetric team panels, lower score font & shot clock",
                "Clean white broadcast bar with navy/red team boxes & compact clock",
                "Vibrant blue live broadcast strip with team blocks & status row",
                "Minimal dark slate bar with sleek crimson bottom accent trim",
                "Stacked 2-column NBC V2 card with context bar, fouls, red clock & side flyouts"
            };
            const int cur = std::clamp(cfg.scorebugStyle, 0, 4);
            for (int i = 0; i < 5; ++i) {
                ModHub_DrawSubStyleRow(dl, L.sbSubA[i], L.sbSubB[i], s, kNames[i], kDescs[i], i == cur, fB, fC);
            }
        }

        ModHub_DrawListRow(dl, L.hudRowA[0], L.hudRowB[0], s, 1, "CUSTOM PAUSE MENU",
                           "Replace the stock pause screen with the custom 2K27 pause UI", cfg.pauseMenu, fB, fC);
        ModHub_DrawListRow(dl, L.hudRowA[1], L.hudRowB[1], s, 2, "SUB MENU PILL",
                           "Quick live on-court substitution bar during gameplay", cfg.subMenu, fB, fC);
        ModHub_DrawListRow(dl, L.hudRowA[2], L.hudRowB[2], s, 3, "IN-GAME GEAR BUTTON",
                           "Show or hide the floating quick-settings gear icon in matches", g_modHub.showGear, fB, fC);
    } else {
        ModHub_DrawListRow(dl, L.pRowA[0], L.pRowB[0], s, 0, "PLAYER WIPE",
                           "Animated star player replay transition card between plays", cfg.playerWipe, fB, fC);
        ModHub_DrawListRow(dl, L.pRowA[1], L.pRowB[1], s, 1, "STARTING LINEUP",
                           "Custom pregame starting 5 broadcast graphic", cfg.lineup, fB, fC);
        ModHub_DrawListRow(dl, L.pRowA[2], L.pRowB[2], s, 2, "TIP-OFF BAR",
                           "Opening matchup banner right before tip-off", cfg.tipOffBar, fB, fC);
        ModHub_DrawListRow(dl, L.pRowA[3], L.pRowB[3], s, 3, "HALFTIME REPORT",
                           "Custom halftime team comparison & box-score summary", cfg.halftime, fB, fC);
        ModHub_DrawListRow(dl, L.pRowA[4], L.pRowB[4], s, 4, "QUARTER BANNERS",
                           "Custom end & start of quarter broadcast banners", cfg.qtrBanners, fB, fC);
        ModHub_DrawListRow(dl, L.pRowA[5], L.pRowB[5], s, 5, "INSIGHTS",
                           "Live broadcast stats & matchup trivia popups", cfg.insights, fB, fC);
    }

    // Bottom status bar
    dl->AddLine(ImVec2(0.0f, L.H - 42.0f * s), ImVec2(L.W, L.H - 42.0f * s), hub_col::kBorder, 1.0f * s);
    char foot[128];
    std::snprintf(foot, sizeof(foot),
                  "PATATAS MODS  •  Tap any row to toggle  •  In-game gear: %s",
                  g_modHub.showGear ? "ON" : "OFF");
    ModHub_DrawTextCentered(dl, fC, L.W * 0.5f, L.H - 21.0f * s, 14.5f * s, hub_col::kMuted, foot);
}