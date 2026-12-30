#pragma once
// mod_hub.h — Pass 2: Flat 2D PLAYER-WIPE 2K27 Hub ("PATATAS MODS")
// Hosted cleanly via the native CREDITS screen (zero collision with SEB MODS / 2K Beats).
// Flat 2D ImGui only: zero blur, zero FBOs, 720p-scaled, high-res custom TTF fonts.

#include "imgui.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>

struct ModHubState {
    bool   open           = false;
    bool   closeRequested = false;
    double closeUntilSec  = -1.0;
    bool   showGear       = true;   // Persisted to /sdcard/Download/pwipe_hub.cfg
    bool   cfgLoaded      = false;
    int    tab            = 0;      // 0 = SCOREBUG, 1 = PRESENTATION, 2 = HUD & MENUS
    ImVec2 lastTapDown    = ImVec2(-1.0f, -1.0f);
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
    g_modHub.closeUntilSec = ModHub_MonoSec() + 0.65;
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
    static constexpr ImU32 kCardAct   = IM_COL32(27, 30, 44, 255);
    static constexpr ImU32 kCardAlt   = IM_COL32(31, 37, 50, 255);
    static constexpr ImU32 kBorder    = IM_COL32(50, 59, 76, 255);
    static constexpr ImU32 kBorderHi  = IM_COL32(82, 94, 118, 255);
    static constexpr ImU32 kCrimson   = IM_COL32(225, 29, 72, 255);
    static constexpr ImU32 kGold      = IM_COL32(245, 172, 32, 255);
    static constexpr ImU32 kText      = IM_COL32(246, 248, 252, 255);
    static constexpr ImU32 kMuted     = IM_COL32(150, 160, 180, 255);
    static constexpr ImU32 kDim       = IM_COL32(92, 102, 120, 255);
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
    // Tab 1: vertical list (6 rows)
    ImVec2 pRowA[6], pRowB[6];
    // Tab 2: clean 2x2 grid (4 tiles)
    ImVec2 hTileA[4], hTileB[4];
};

static inline HubLayout ModHub_ComputeLayout(float W, float H) {
    HubLayout L{};
    L.W = W; L.H = H;
    L.s = std::min(W / 1280.0f, H / 720.0f);
    const float s = L.s;
    L.topH = 76.0f * s;

    L.exitA = ImVec2(28.0f * s, 16.0f * s);
    L.exitB = ImVec2(148.0f * s, 60.0f * s);

    L.doneA = ImVec2(W - 156.0f * s, 16.0f * s);
    L.doneB = ImVec2(W - 28.0f * s, 60.0f * s);

    const float tabW = 180.0f * s;
    const float tabGap = 12.0f * s;
    const float totalTabW = tabW * 3.0f + tabGap * 2.0f;
    const float tabX0 = (W - totalTabW) * 0.5f;
    for (int i = 0; i < 3; ++i) {
        L.tabA[i] = ImVec2(tabX0 + i * (tabW + tabGap), 15.0f * s);
        L.tabB[i] = ImVec2(L.tabA[i].x + tabW, 61.0f * s);
    }

    L.contentY0 = L.topH + 46.0f * s;
    L.contentY1 = H - 52.0f * s;

    // Tab 0: 5-card horizontal Scorebug carousel
    const float padX = 28.0f * s;
    const float gap = 14.0f * s;
    const float cW = (W - padX * 2.0f - gap * 4.0f) / 5.0f;
    const float cY0 = L.contentY0 + 10.0f * s;
    const float cY1 = L.contentY1 - 12.0f * s;
    for (int i = 0; i < 5; ++i) {
        L.cardA[i] = ImVec2(padX + i * (cW + gap), cY0);
        L.cardB[i] = ImVec2(L.cardA[i].x + cW, cY1);
    }

    // Tab 1: PRESENTATION vertical list (6 crisp rows)
    {
        const float rx0 = 52.0f * s;
        const float rx1 = W - 52.0f * s;
        const float rGap = 10.0f * s;
        const float availH = (L.contentY1 - 10.0f * s) - (L.contentY0 + 8.0f * s);
        const float rh = (availH - rGap * 5.0f) / 6.0f;
        for (int i = 0; i < 6; ++i) {
            const float y0 = L.contentY0 + 8.0f * s + i * (rh + rGap);
            L.pRowA[i] = ImVec2(rx0, y0);
            L.pRowB[i] = ImVec2(rx1, y0 + rh);
        }
    }

    // Tab 2: HUD & MENUS (2x2 grid)
    {
        const float gx = 56.0f * s, gy = L.contentY0 + 22.0f * s;
        const float gGapX = 24.0f * s, gGapY = 20.0f * s;
        const float tw = (W - gx * 2.0f - gGapX) / 2.0f;
        const float th = (L.contentY1 - gy - 30.0f * s - gGapY) / 2.0f;
        for (int i = 0; i < 4; ++i) {
            const int r = i / 2, c = i % 2;
            L.hTileA[i] = ImVec2(gx + c * (tw + gGapX), gy + r * (th + gGapY));
            L.hTileB[i] = ImVec2(L.hTileA[i].x + tw, L.hTileA[i].y + th);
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
                            (sa.y + sb.y) * 0.5f, 12.5f * s,
                            on ? hub_col::kText : hub_col::kMuted, on ? "ON" : "OFF");
}

// High-craft flat 2D mini in-game scorebug preview inside each theme card
static inline void ModHub_DrawMiniScorebug(ImDrawList* dl, const ImVec2& a, const ImVec2& b, float s,
                                           int styleIdx, ImFont* boldF, ImFont* condF) {
    ImFont* fB = ModHub_PickFont(boldF);
    ImFont* fC = ModHub_PickFont(condF);
    const float w = b.x - a.x;
    const float h = b.y - a.y;
    const float cx = (a.x + b.x) * 0.5f;
    const float cy = (a.y + b.y) * 0.5f;

    // Subtle dark hardwood-style court background band behind the scorebug (flat 2D)
    if (styleIdx != 4) {
        dl->AddRectFilled(ImVec2(a.x + 4.0f * s, cy - h * 0.36f),
                          ImVec2(b.x - 4.0f * s, cy + h * 0.36f), IM_COL32(28, 26, 24, 255), 6.0f * s);
        dl->AddLine(ImVec2(a.x + 6.0f * s, cy), ImVec2(b.x - 6.0f * s, cy), IM_COL32(255, 255, 255, 16), 1.0f * s);
        dl->AddCircle(ImVec2(cx, cy), 18.0f * s, IM_COL32(255, 255, 255, 16), 24, 1.0f * s);
    }

    if (styleIdx == 4) {
        const float bw = 58.0f * s, bh = 38.0f * s;
        dl->AddRect(ImVec2(cx - bw * 0.5f, cy - bh * 0.5f - 10.0f * s),
                    ImVec2(cx + bw * 0.5f, cy + bh * 0.5f - 10.0f * s), hub_col::kDim, 6.0f * s, 0, 2.5f * s);
        dl->AddLine(ImVec2(cx - bw * 0.58f, cy - bh * 0.62f - 10.0f * s),
                    ImVec2(cx + bw * 0.58f, cy + bh * 0.42f - 10.0f * s), hub_col::kDim, 2.5f * s);
        ModHub_DrawTextCentered(dl, fB, cx, cy + 28.0f * s, 15.0f * s, hub_col::kMuted, "DEFAULT");
        ModHub_DrawTextCentered(dl, fC, cx, cy + 48.0f * s, 12.0f * s, hub_col::kDim, "NO CUSTOM BUG");
        return;
    }

    const float barW = std::min(w - 14.0f * s, 214.0f * s);
    const float barH = 54.0f * s;
    const float x0 = cx - barW * 0.5f;
    const float y0 = cy - barH * 0.5f;
    const float x1 = x0 + barW;
    const float y1 = y0 + barH;

    if (styleIdx == 0) {
        // PRIME (2K27): symmetric OKC/SAS-style panels + lower score baseline + glossy top sheen + shot clock
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(18, 22, 30, 255), 7.0f * s);
        // Left Away panel (OKC blue)
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + barW * 0.35f, y1), IM_COL32(0, 102, 179, 255), 7.0f * s, ImDrawFlags_RoundCornersLeft);
        // Right Home panel (SAS dark charcoal)
        dl->AddRectFilled(ImVec2(x0 + barW * 0.35f, y0), ImVec2(x0 + barW * 0.70f, y1), IM_COL32(34, 38, 46, 255));
        // Glossy white top sheen (top 36%, alpha 38 -> 0)
        dl->AddRectFilledMultiColor(ImVec2(x0 + 2.0f * s, y0 + 1.0f * s),
                                    ImVec2(x1 - 2.0f * s, y0 + barH * 0.36f),
                                    IM_COL32(255, 255, 255, 42), IM_COL32(255, 255, 255, 42),
                                    IM_COL32(255, 255, 255, 0), IM_COL32(255, 255, 255, 0));
        // Timeout pips
        for (int p = 0; p < 3; ++p) {
            dl->AddRectFilled(ImVec2(x0 + 10.0f * s + p * 11.0f * s, y1 - 7.0f * s),
                              ImVec2(x0 + 18.0f * s + p * 11.0f * s, y1 - 4.0f * s), hub_col::kGold, 1.0f * s);
            dl->AddRectFilled(ImVec2(x0 + barW * 0.35f + 10.0f * s + p * 11.0f * s, y1 - 7.0f * s),
                              ImVec2(x0 + barW * 0.35f + 18.0f * s + p * 11.0f * s, y1 - 4.0f * s), IM_COL32(220, 224, 232, 220), 1.0f * s);
        }
        dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), IM_COL32(110, 122, 146, 200), 7.0f * s, 0, 1.3f * s);
        ModHub_DrawTextCentered(dl, fC, x0 + barW * 0.14f, y0 + 19.0f * s, 13.0f * s, IM_COL32(235, 242, 255, 255), "OKC");
        ModHub_DrawTextCentered(dl, fB, x0 + barW * 0.25f, y0 + 30.0f * s, 19.0f * s, hub_col::kText, "92");
        ModHub_DrawTextCentered(dl, fC, x0 + barW * 0.49f, y0 + 19.0f * s, 13.0f * s, IM_COL32(220, 224, 232, 255), "SAS");
        ModHub_DrawTextCentered(dl, fB, x0 + barW * 0.60f, y0 + 30.0f * s, 19.0f * s, hub_col::kText, "89");
        ModHub_DrawTextCentered(dl, fC, x0 + barW * 0.85f, y0 + 16.0f * s, 11.5f * s, hub_col::kMuted, "4TH 2:14");
        ModHub_DrawTextCentered(dl, fB, x0 + barW * 0.85f, y0 + 37.0f * s, 14.5f * s, hub_col::kGold, "14");
    } else if (styleIdx == 1) {
        // NBC: clean crisp white + navy/red team boxes
        dl->AddRectFilled(ImVec2(x0, y0 + 4.0f * s), ImVec2(x1, y1 - 4.0f * s), IM_COL32(240, 243, 248, 255), 5.0f * s);
        dl->AddRectFilled(ImVec2(x0, y0 + 4.0f * s), ImVec2(x0 + barW * 0.34f, y1 - 4.0f * s), IM_COL32(20, 68, 142, 255), 5.0f * s, ImDrawFlags_RoundCornersLeft);
        dl->AddRectFilled(ImVec2(x0 + barW * 0.34f, y0 + 4.0f * s), ImVec2(x0 + barW * 0.68f, y1 - 4.0f * s), IM_COL32(176, 26, 44, 255));
        dl->AddRectFilled(ImVec2(x0, y1 - 7.0f * s), ImVec2(x1, y1 - 4.0f * s), IM_COL32(18, 24, 34, 60));
        ModHub_DrawTextCentered(dl, fC, x0 + barW * 0.12f, cy, 13.0f * s, hub_col::kText, "GSW");
        ModHub_DrawTextCentered(dl, fB, x0 + barW * 0.26f, cy, 17.5f * s, hub_col::kText, "84");
        ModHub_DrawTextCentered(dl, fC, x0 + barW * 0.46f, cy, 13.0f * s, hub_col::kText, "TOR");
        ModHub_DrawTextCentered(dl, fB, x0 + barW * 0.60f, cy, 17.5f * s, hub_col::kText, "82");
        ModHub_DrawTextCentered(dl, fC, x0 + barW * 0.84f, cy - 7.0f * s, 11.5f * s, IM_COL32(20, 26, 36, 255), "3RD 4:12");
        ModHub_DrawTextCentered(dl, fB, x0 + barW * 0.84f, cy + 9.0f * s, 12.0f * s, IM_COL32(18, 68, 142, 255), "14");
    } else if (styleIdx == 2) {
        // FANDUEL: vibrant blue bottom strip + purple/green team blocks
        dl->AddRectFilled(ImVec2(x0, y0 + 2.0f * s), ImVec2(x1, y1 - 2.0f * s), IM_COL32(16, 88, 206, 255), 6.0f * s);
        dl->AddRectFilled(ImVec2(x0, y0 + 2.0f * s), ImVec2(x0 + barW * 0.35f, y1 - 18.0f * s), IM_COL32(84, 38, 142, 255), 6.0f * s, ImDrawFlags_RoundCornersTopLeft);
        dl->AddRectFilled(ImVec2(x0 + barW * 0.35f, y0 + 2.0f * s), ImVec2(x0 + barW * 0.70f, y1 - 18.0f * s), IM_COL32(12, 122, 74, 255));
        ModHub_DrawTextCentered(dl, fC, x0 + barW * 0.12f, y0 + 19.0f * s, 12.5f * s, hub_col::kText, "LAL");
        ModHub_DrawTextCentered(dl, fB, x0 + barW * 0.27f, y0 + 19.0f * s, 17.0f * s, hub_col::kText, "71");
        ModHub_DrawTextCentered(dl, fC, x0 + barW * 0.47f, y0 + 19.0f * s, 12.5f * s, hub_col::kText, "BOS");
        ModHub_DrawTextCentered(dl, fB, x0 + barW * 0.62f, y0 + 19.0f * s, 17.0f * s, hub_col::kText, "68");
        ModHub_DrawTextCentered(dl, fB, x0 + barW * 0.85f, y0 + 19.0f * s, 12.0f * s, hub_col::kText, "2ND");
        ModHub_DrawTextCentered(dl, fC, cx, y1 - 10.0f * s, 11.0f * s, IM_COL32(230, 240, 255, 255), "LIVE  •  4:02  •  SC 18");
    } else {
        // 2K25: clean minimal slate bar + crimson bottom trim
        dl->AddRectFilled(ImVec2(x0, y0 + 6.0f * s), ImVec2(x1, y1 - 6.0f * s), IM_COL32(24, 27, 34, 255), 5.0f * s);
        dl->AddRectFilled(ImVec2(x0, y1 - 10.0f * s), ImVec2(x1, y1 - 6.0f * s), IM_COL32(205, 32, 58, 255), 2.0f * s);
        dl->AddRect(ImVec2(x0, y0 + 6.0f * s), ImVec2(x1, y1 - 6.0f * s), IM_COL32(72, 80, 96, 200), 5.0f * s, 0, 1.0f * s);
        ModHub_DrawTextCentered(dl, fC, x0 + barW * 0.14f, cy - 2.0f * s, 12.5f * s, hub_col::kMuted, "MIL");
        ModHub_DrawTextCentered(dl, fB, x0 + barW * 0.27f, cy - 2.0f * s, 17.5f * s, hub_col::kText, "55");
        ModHub_DrawTextCentered(dl, fC, x0 + barW * 0.48f, cy - 2.0f * s, 12.5f * s, hub_col::kMuted, "PHX");
        ModHub_DrawTextCentered(dl, fB, x0 + barW * 0.61f, cy - 2.0f * s, 17.5f * s, hub_col::kText, "52");
        ModHub_DrawTextCentered(dl, fC, x0 + barW * 0.84f, cy - 2.0f * s, 11.5f * s, hub_col::kText, "1ST 5:09");
    }
}

static inline void ModHub_DrawListRow(ImDrawList* dl, const ImVec2& a, const ImVec2& b, float s,
                                      int idx, const char* title, const char* desc, bool on,
                                      ImFont* boldF, ImFont* condF) {
    ImFont* fB = ModHub_PickFont(boldF);
    ImFont* fC = ModHub_PickFont(condF);
    dl->AddRectFilled(a, b, on ? IM_COL32(25, 30, 42, 255) : hub_col::kCard, 10.0f * s);
    if (on) {
        dl->AddRectFilled(a, ImVec2(a.x + 5.0f * s, b.y), hub_col::kCrimson, 10.0f * s, ImDrawFlags_RoundCornersLeft);
    }
    dl->AddRect(a, b, on ? hub_col::kBorderHi : hub_col::kBorder, 10.0f * s, 0, 1.2f * s);

    char numBuf[8];
    std::snprintf(numBuf, sizeof(numBuf), "%02d", idx + 1);
    const float cy = (a.y + b.y) * 0.5f;
    ModHub_DrawTextCentered(dl, fC, a.x + 34.0f * s, cy, 18.0f * s, on ? hub_col::kCrimson : hub_col::kDim, numBuf);
    dl->AddText(fB, 21.0f * s, ImVec2(a.x + 64.0f * s, cy - 19.0f * s), hub_col::kText, title);
    dl->AddText(fC, 14.5f * s, ImVec2(a.x + 64.0f * s, cy + 5.0f * s), hub_col::kMuted, desc);

    const float sw = 78.0f * s, sh = 32.0f * s;
    const ImVec2 sa(b.x - 24.0f * s - sw, cy - sh * 0.5f);
    const ImVec2 sb(sa.x + sw, sa.y + sh);
    ModHub_DrawPillSwitch(dl, fB, sa, sb, s, on);
}

static inline void ModHub_DrawToggleTile(ImDrawList* dl, const ImVec2& a, const ImVec2& b, float s,
                                         const char* title, const char* desc, bool on,
                                         ImFont* boldF, ImFont* condF) {
    ImFont* fB = ModHub_PickFont(boldF);
    ImFont* fC = ModHub_PickFont(condF);
    dl->AddRectFilled(a, b, on ? hub_col::kCardAct : hub_col::kCard, 12.0f * s);
    dl->AddRect(a, b, on ? hub_col::kCrimson : hub_col::kBorder, 12.0f * s, 0, on ? 2.0f * s : 1.2f * s);
    dl->AddText(fB, 23.0f * s, ImVec2(a.x + 24.0f * s, a.y + 24.0f * s), hub_col::kText, title);
    dl->AddText(fC, 15.5f * s, ImVec2(a.x + 24.0f * s, a.y + 56.0f * s), hub_col::kMuted, desc);

    const float sw = 80.0f * s, sh = 34.0f * s;
    const ImVec2 sa(b.x - 24.0f * s - sw, b.y - 22.0f * s - sh);
    const ImVec2 sb(sa.x + sw, sa.y + sh);
    ModHub_DrawPillSwitch(dl, fB, sa, sb, s, on);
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

    // EXIT / DONE (extra generous touch padding for mobile thumbs)
    if (ModHub_Hit(x, y, L.exitA, L.exitB, 14.0f * L.s) ||
        ModHub_Hit(x, y, L.doneA, L.doneB, 14.0f * L.s)) {
        ModHub_RequestClose();
        return true;
    }

    // Tabs
    for (int i = 0; i < 3; ++i) {
        if (ModHub_Hit(x, y, L.tabA[i], L.tabB[i], 6.0f * L.s)) {
            g_modHub.tab = i;
            return true;
        }
    }

    if (g_modHub.tab == 0) {
        for (int i = 0; i < 5; ++i) {
            if (ModHub_Hit(x, y, L.cardA[i], L.cardB[i])) {
                if (i == 4) cfg.scorebug = false;
                else { cfg.scorebug = true; cfg.scorebugStyle = i; }
                return true;
            }
        }
    } else if (g_modHub.tab == 1) {
        if (ModHub_Hit(x, y, L.pRowA[0], L.pRowB[0])) cfg.playerWipe = !cfg.playerWipe;
        else if (ModHub_Hit(x, y, L.pRowA[1], L.pRowB[1])) cfg.lineup = !cfg.lineup;
        else if (ModHub_Hit(x, y, L.pRowA[2], L.pRowB[2])) cfg.tipOffBar = !cfg.tipOffBar;
        else if (ModHub_Hit(x, y, L.pRowA[3], L.pRowB[3])) cfg.halftime = !cfg.halftime;
        else if (ModHub_Hit(x, y, L.pRowA[4], L.pRowB[4])) cfg.qtrBanners = !cfg.qtrBanners;
        else if (ModHub_Hit(x, y, L.pRowA[5], L.pRowB[5])) cfg.insights = !cfg.insights;
    } else {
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
static inline void ModHub_Draw(const CfgT& cfg, ImFont* boldFont = nullptr, ImFont* condFont = nullptr, ImFont* wideFont = nullptr) {
    if (!g_modHub.open) return;
    ModHub_LoadCfg();

    ImFont* fB = ModHub_PickFont(boldFont);
    ImFont* fC = ModHub_PickFont(condFont);
    ImFont* fW = ModHub_PickFont(wideFont ? wideFont : boldFont);

    const ImVec2 dsz = ImGui::GetIO().DisplaySize;
    if (dsz.x <= 1.0f || dsz.y <= 1.0f) return;
    const HubLayout L = ModHub_ComputeLayout(dsz.x, dsz.y);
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
    ModHub_DrawTextCentered(dl, fB, (L.exitA.x + L.exitB.x) * 0.5f, (L.exitA.y + L.exitB.y) * 0.5f,
                            17.0f * s, hub_col::kText, "< EXIT");

    // DONE pill
    dl->AddRectFilled(L.doneA, L.doneB, hub_col::kCrimson, 8.0f * s);
    ModHub_DrawTextCentered(dl, fB, (L.doneA.x + L.doneB.x) * 0.5f, (L.doneA.y + L.doneB.y) * 0.5f,
                            17.5f * s, hub_col::kText, "DONE");

    // Center tabs
    static const char* kTabs[3] = { "SCOREBUG", "PRESENTATION", "HUD & MENUS" };
    for (int i = 0; i < 3; ++i) {
        const bool act = (g_modHub.tab == i);
        if (act) {
            dl->AddRectFilled(L.tabA[i], L.tabB[i], hub_col::kCard, 7.0f * s);
            dl->AddRectFilled(ImVec2(L.tabA[i].x + 14.0f * s, L.tabB[i].y - 3.5f * s),
                              ImVec2(L.tabB[i].x - 14.0f * s, L.tabB[i].y), hub_col::kCrimson, 2.0f * s);
        }
        ModHub_DrawTextCentered(dl, fW, (L.tabA[i].x + L.tabB[i].x) * 0.5f,
                                (L.tabA[i].y + L.tabB[i].y) * 0.5f - 1.0f * s,
                                16.5f * s, act ? hub_col::kText : hub_col::kMuted, kTabs[i]);
    }

    // Section heading
    static const char* kSecTitle[3] = {
        "PATATAS MODS  •  SELECT BROADCAST SCOREBUG THEME",
        "PATATAS MODS  •  PRESENTATION & OVERLAYS",
        "PATATAS MODS  •  HUD, MENUS & IN-GAME GEAR"
    };
    dl->AddText(fC, 16.5f * s, ImVec2(32.0f * s, L.topH + 15.0f * s), hub_col::kMuted, kSecTitle[g_modHub.tab]);

    if (g_modHub.tab == 0) {
        static const char* kNames[5] = { "PRIME 2K27", "NBC", "FANDUEL", "2K25", "OFF" };
        static const char* kDesc[5]  = {
            "Dark glossy • shot clock",
            "Clean white NBC broadcast",
            "Blue live strip • FanDuel",
            "Minimal slate + crimson",
            "Default / no custom bug"
        };
        const int activeIdx = cfg.scorebug ? std::clamp(cfg.scorebugStyle, 0, 3) : 4;
        for (int i = 0; i < 5; ++i) {
            const bool act = (i == activeIdx);
            const ImVec2 a = L.cardA[i], b = L.cardB[i];
            dl->AddRectFilled(a, b, act ? hub_col::kCardAct : hub_col::kCard, 12.0f * s);
            if (act) {
                dl->AddRectFilled(a, ImVec2(b.x, a.y + 6.0f * s), hub_col::kCrimson, 12.0f * s, ImDrawFlags_RoundCornersTop);
            }
            dl->AddRect(a, b, act ? hub_col::kCrimson : hub_col::kBorder, 12.0f * s, 0, act ? 2.5f * s : 1.2f * s);

            // Preview stage
            const ImVec2 pA(a.x + 10.0f * s, a.y + 42.0f * s);
            const ImVec2 pB(b.x - 10.0f * s, b.y - 102.0f * s);
            dl->AddRectFilled(pA, pB, IM_COL32(13, 16, 22, 255), 8.0f * s);
            ModHub_DrawMiniScorebug(dl, pA, pB, s, i, fB, fC);

            if (act) {
                const ImVec2 ba(b.x - 80.0f * s, a.y + 12.0f * s);
                const ImVec2 bb(b.x - 12.0f * s, a.y + 34.0f * s);
                dl->AddRectFilled(ba, bb, hub_col::kCrimson, 10.0f * s);
                ModHub_DrawTextCentered(dl, fB, (ba.x + bb.x) * 0.5f, (ba.y + bb.y) * 0.5f, 11.5f * s, hub_col::kText, "ACTIVE");
            }

            // Title + short description
            ModHub_DrawTextCentered(dl, fB, (a.x + b.x) * 0.5f, b.y - 68.0f * s,
                                    20.0f * s, act ? hub_col::kText : hub_col::kMuted, kNames[i]);
            ModHub_DrawTextCentered(dl, fC, (a.x + b.x) * 0.5f, b.y - 38.0f * s,
                                    13.5f * s, hub_col::kDim, kDesc[i]);
        }
    } else if (g_modHub.tab == 1) {
        ModHub_DrawListRow(dl, L.pRowA[0], L.pRowB[0], s, 0, "PLAYER WIPE",     "Animated star player replay transition card", cfg.playerWipe, fB, fC);
        ModHub_DrawListRow(dl, L.pRowA[1], L.pRowB[1], s, 1, "STARTING LINEUP", "Pregame starting 5 broadcast graphic",       cfg.lineup,     fB, fC);
        ModHub_DrawListRow(dl, L.pRowA[2], L.pRowB[2], s, 2, "TIP-OFF BAR",     "Opening matchup strip before tip-off",       cfg.tipOffBar,  fB, fC);
        ModHub_DrawListRow(dl, L.pRowA[3], L.pRowB[3], s, 3, "HALFTIME REPORT", "Custom halftime team & player summary",      cfg.halftime,   fB, fC);
        ModHub_DrawListRow(dl, L.pRowA[4], L.pRowB[4], s, 4, "QUARTER BANNERS", "Custom end & start of quarter banners",      cfg.qtrBanners, fB, fC);
        ModHub_DrawListRow(dl, L.pRowA[5], L.pRowB[5], s, 5, "INSIGHTS",        "Live broadcast stats & matchup trivia",      cfg.insights,   fB, fC);
    } else {
        ModHub_DrawToggleTile(dl, L.hTileA[0], L.hTileB[0], s, "CUSTOM PAUSE MENU",   "Replace stock pause screen with 2K27 UI", cfg.pauseMenu, fB, fC);
        ModHub_DrawToggleTile(dl, L.hTileA[1], L.hTileB[1], s, "SUB MENU PILL",       "Quick on-court substitution drawer",      cfg.subMenu,   fB, fC);
        ModHub_DrawToggleTile(dl, L.hTileA[2], L.hTileB[2], s, "IN-GAME GEAR BUTTON", "Show or hide floating gear during play",  g_modHub.showGear, fB, fC);
        ModHub_DrawToggleTile(dl, L.hTileA[3], L.hTileB[3], s, "SCOREBUG OVERLAY",    "Master switch for custom scoreboard",     cfg.scorebug,  fB, fC);
    }

    // Bottom status bar
    dl->AddLine(ImVec2(0.0f, L.H - 42.0f * s), ImVec2(L.W, L.H - 42.0f * s), hub_col::kBorder, 1.0f * s);
    char foot[128];
    std::snprintf(foot, sizeof(foot),
                  "PATATAS MODS  •  Tap a card to apply  •  In-game gear: %s",
                  g_modHub.showGear ? "ON" : "OFF");
    ModHub_DrawTextCentered(dl, fC, L.W * 0.5f, L.H - 21.0f * s, 14.5f * s, hub_col::kMuted, foot);
}