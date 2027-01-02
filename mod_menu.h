#pragma once
// Compact 2K27 Mod Settings Drawer (top-left gear button in Pause / Main Menu only)
// Persists toggles to pwipe_cfg.txt. Flat 2D ImGui, zero blur, zero FBOs.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "imgui.h"
#include "player_wipe.h"

struct ModConfig {
    bool scorebug    = true;
    bool shotClock   = true;
    bool insights    = true;
    bool tipOffBar   = true;
    bool lineup      = true;
    bool qtrBanners  = true;
    bool halftime    = true;
    bool playerWipe  = true;
    bool subMenu     = true;
    bool pauseMenu   = true;
    bool compactMode = false;
    int  scorebugStyle = 0; // 0 = 2K27, 1 = NBC Peacock, 2 = Sportsnet, 3 = 2K25 Ribbon, 4 = NBC V2
};

struct ModMenuState {
    bool open      = false;
    bool gearShown = false;
    bool touchDown = false;
    // Cached hit-boxes in screen pixels
    float gearX0 = 0, gearY0 = 0, gearX1 = 0, gearY1 = 0;
    float panX0  = 0, panY0  = 0, panX1  = 0, panY1  = 0;
    float closeX0 = 0, closeY0 = 0, closeX1 = 0, closeY1 = 0;
    float rowX0[10]{}, rowY0[10]{}, rowX1[10]{}, rowY1[10]{};
    float styX0 = 0, styY0 = 0, styX1 = 0, styY1 = 0;
    float rstX0 = 0, rstY0 = 0, rstX1 = 0, rstY1 = 0;
    float savX0 = 0, savY0 = 0, savX1 = 0, savY1 = 0;
};

inline ModConfig    g_cfg     = {};
inline ModMenuState g_modMenu = {};

inline const char* ModCfg_Path(int idx) {
    return (idx == 0)
        ? "/sdcard/Android/data/com.t2ksports.nba2k20and/files/pwipe_cfg.txt"
        : "/sdcard/pwipe_cfg.txt";
}

inline void ModCfg_ResetDefaults() {
    g_cfg = ModConfig{};
}

inline void ModCfg_Save() {
    for (int i = 0; i < 2; ++i) {
        FILE* f = std::fopen(ModCfg_Path(i), "w");
        if (!f) continue;
        std::fprintf(f,
            "scorebug=%d\n"
            "shotClock=%d\n"
            "insights=%d\n"
            "tipOffBar=%d\n"
            "lineup=%d\n"
            "qtrBanners=%d\n"
            "halftime=%d\n"
            "playerWipe=%d\n"
            "subMenu=%d\n"
            "pauseMenu=%d\n"
            "compactMode=%d\n"
            "scorebugStyle=%d\n",
            g_cfg.scorebug ? 1 : 0,
            g_cfg.shotClock ? 1 : 0,
            g_cfg.insights ? 1 : 0,
            g_cfg.tipOffBar ? 1 : 0,
            g_cfg.lineup ? 1 : 0,
            g_cfg.qtrBanners ? 1 : 0,
            g_cfg.halftime ? 1 : 0,
            g_cfg.playerWipe ? 1 : 0,
            g_cfg.subMenu ? 1 : 0,
            g_cfg.pauseMenu ? 1 : 0,
            g_cfg.compactMode ? 1 : 0,
            std::clamp(g_cfg.scorebugStyle, 0, 4));
        std::fclose(f);
        return;
    }
}

inline void ModCfg_Load() {
    FILE* f = nullptr;
    for (int i = 0; i < 2 && !f; ++i) f = std::fopen(ModCfg_Path(i), "r");
    if (!f) return;
    char line[128];
    while (std::fgets(line, sizeof(line), f)) {
        char k[64];
        int v = 0;
        if (std::sscanf(line, "%63[^=]=%d", k, &v) != 2) continue;
        const bool b = (v != 0);
        if      (std::strcmp(k, "scorebug") == 0)    g_cfg.scorebug = b;
        else if (std::strcmp(k, "shotClock") == 0)   g_cfg.shotClock = b;
        else if (std::strcmp(k, "insights") == 0)    g_cfg.insights = b;
        else if (std::strcmp(k, "tipOffBar") == 0)   g_cfg.tipOffBar = b;
        else if (std::strcmp(k, "lineup") == 0)      g_cfg.lineup = b;
        else if (std::strcmp(k, "qtrBanners") == 0)  g_cfg.qtrBanners = b;
        else if (std::strcmp(k, "halftime") == 0)    g_cfg.halftime = b;
        else if (std::strcmp(k, "playerWipe") == 0)  g_cfg.playerWipe = b;
        else if (std::strcmp(k, "subMenu") == 0)     g_cfg.subMenu = b;
        else if (std::strcmp(k, "pauseMenu") == 0)   g_cfg.pauseMenu = b;
        else if (std::strcmp(k, "compactMode") == 0) g_cfg.compactMode = b;
        else if (std::strcmp(k, "scorebugStyle") == 0) g_cfg.scorebugStyle = std::clamp(v, 0, 4);
    }
    std::fclose(f);
}

inline bool* ModMenu_FieldPtr(int idx) {
    switch (idx) {
        case 0: return &g_cfg.scorebug;
        case 1: return &g_cfg.shotClock;
        case 2: return &g_cfg.insights;
        case 3: return &g_cfg.tipOffBar;
        case 4: return &g_cfg.lineup;
        case 5: return &g_cfg.qtrBanners;
        case 6: return &g_cfg.halftime;
        case 7: return &g_cfg.playerWipe;
        case 8: return &g_cfg.subMenu;
        case 9: return &g_cfg.pauseMenu;
        default: return nullptr;
    }
}

namespace modmenu_detail {
inline bool Hit(float x, float y, float x0, float y0, float x1, float y1) {
    return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}
inline void DrawGearIcon(ImDrawList* dl, ImVec2 c, float r, ImU32 col) {
    dl->AddCircle(c, r * 0.58f, col, 16, std::max(1.5f, r * 0.16f));
    dl->AddCircle(c, r * 0.24f, col, 12, std::max(1.3f, r * 0.13f));
    for (int i = 0; i < 8; ++i) {
        const float a = i * (3.14159265f * 0.25f);
        const float ca = std::cos(a), sa = std::sin(a);
        dl->AddLine(ImVec2(c.x + ca * r * 0.62f, c.y + sa * r * 0.62f),
                    ImVec2(c.x + ca * r * 0.96f, c.y + sa * r * 0.96f),
                    col, std::max(2.0f, r * 0.22f));
    }
}
} // namespace modmenu_detail

// action: 0 = DOWN, 1 = UP, 2 = MOVE. Returns true if event should be consumed.
inline bool ModMenu_HandleTouch(float x, float y, int action) {
    if (!g_modMenu.gearShown && !g_modMenu.open) return false;
    const bool inGear  = g_modMenu.gearShown &&
                         modmenu_detail::Hit(x, y, g_modMenu.gearX0, g_modMenu.gearY0, g_modMenu.gearX1, g_modMenu.gearY1);
    const bool inPanel = g_modMenu.open &&
                         modmenu_detail::Hit(x, y, g_modMenu.panX0, g_modMenu.panY0, g_modMenu.panX1, g_modMenu.panY1);
    if (action == 0) { // DOWN
        if (inGear) {
            g_modMenu.open = !g_modMenu.open;
            g_modMenu.touchDown = true;
            return true;
        }
        if (inPanel) {
            g_modMenu.touchDown = true;
            if (modmenu_detail::Hit(x, y, g_modMenu.closeX0, g_modMenu.closeY0, g_modMenu.closeX1, g_modMenu.closeY1)) {
                g_modMenu.open = false;
                return true;
            }
            if (modmenu_detail::Hit(x, y, g_modMenu.styX0, g_modMenu.styY0, g_modMenu.styX1, g_modMenu.styY1)) {
                g_cfg.scorebugStyle = (g_cfg.scorebugStyle + 1) % 5;
                return true;
            }
            for (int i = 0; i < 10; ++i) {
                if (modmenu_detail::Hit(x, y, g_modMenu.rowX0[i], g_modMenu.rowY0[i], g_modMenu.rowX1[i], g_modMenu.rowY1[i])) {
                    if (bool* p = ModMenu_FieldPtr(i)) *p = !(*p);
                    return true;
                }
            }
            if (modmenu_detail::Hit(x, y, g_modMenu.rstX0, g_modMenu.rstY0, g_modMenu.rstX1, g_modMenu.rstY1)) {
                ModCfg_ResetDefaults();
                return true;
            }
            if (modmenu_detail::Hit(x, y, g_modMenu.savX0, g_modMenu.savY0, g_modMenu.savX1, g_modMenu.savY1)) {
                ModCfg_Save();
                g_modMenu.open = false;
                return true;
            }
            return true;
        }
        g_modMenu.touchDown = false;
        return false;
    }
    if (action == 1 || action == 3) { // UP or CANCEL
        const bool eat = g_modMenu.touchDown;
        g_modMenu.touchDown = false;
        return (action == 3) ? false : eat;
    }
    if (action == 2) { // MOVE
        return g_modMenu.touchDown || inPanel;
    }
    return false;
}

inline void ModMenu_Draw(bool allowGear) {
    g_modMenu.gearShown = allowGear;
    if (!allowGear) {
        g_modMenu.open = false;
        return;
    }
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    if (sz.x <= 1.0f || sz.y <= 1.0f) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const float s = std::clamp(std::min(sz.x / 1344.0f, sz.y / 756.0f), 0.55f, 2.20f);
    const float margin = 20.0f * s;
    ImFont* font  = g_hudSmallFont ? g_hudSmallFont : (ImGui::GetIO().FontDefault ? ImGui::GetIO().FontDefault : ImGui::GetFont());
    ImFont* bold  = g_wipeNameFont ? g_wipeNameFont : font;

    // Upper-right circular gear button (Pause / Main Menu only)
    const float gR  = 24.0f * s;
    const float gCx = sz.x - margin - gR;
    const float gCy = 72.0f * s + gR;
    g_modMenu.gearX0 = gCx - gR - 6.0f * s;
    g_modMenu.gearY0 = gCy - gR - 6.0f * s;
    g_modMenu.gearX1 = gCx + gR + 6.0f * s;
    g_modMenu.gearY1 = gCy + gR + 6.0f * s;

    dl->AddCircleFilled(ImVec2(gCx, gCy), gR, IM_COL32(20, 23, 30, 238), 24);
    dl->AddCircle(ImVec2(gCx, gCy), gR, g_modMenu.open ? IM_COL32(224, 52, 62, 255) : IM_COL32(255, 255, 255, 110), 24, 1.5f * s);
    modmenu_detail::DrawGearIcon(dl, ImVec2(gCx, gCy), gR * 0.56f, IM_COL32(242, 246, 252, 255));
    // Subtle crimson status dot on top-right of gear
    dl->AddCircleFilled(ImVec2(gCx + gR * 0.68f, gCy - gR * 0.68f), 4.5f * s, IM_COL32(224, 52, 62, 255));

    if (!g_modMenu.open) return;

    // Compact vertical drawer anchored under upper-right gear (~24% width)
    const float w  = std::min(312.0f * s, sz.x * 0.42f);
    const float x0 = std::max(margin, sz.x - margin - w);
    const float y0 = gCy + gR + 12.0f * s;
    const float rowH = 38.0f * s;
    const float hdrH = 48.0f * s;
    const float ftrH = 50.0f * s;
    const float pad  = 10.0f * s;
    const float h  = hdrH + 11.0f * rowH + 10.0f * 5.0f * s + ftrH + pad * 2.0f;
    g_modMenu.panX0 = x0; g_modMenu.panY0 = y0; g_modMenu.panX1 = x0 + w; g_modMenu.panY1 = y0 + h;

    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h), IM_COL32(16, 19, 25, 246), 10.0f * s);
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + w, y0 + 3.0f * s), IM_COL32(224, 52, 62, 255), 10.0f * s, ImDrawFlags_RoundCornersTop);
    dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h), IM_COL32(255, 255, 255, 86), 10.0f * s, 0, 1.3f * s);

    // Header: 2K27 SETTINGS + X
    dl->AddText(bold, 17.0f * s, ImVec2(std::floor((x0 + 14.0f * s) + 0.5f), std::floor((y0 + 15.0f * s) + 0.5f)), IM_COL32(224, 52, 62, 255), "2K27");
    dl->AddText(bold, 20.0f * s, ImVec2(std::floor((x0 + 66.0f * s) + 0.5f), std::floor((y0 + 13.5f * s) + 0.5f)), IM_COL32(255, 255, 255, 255), "SETTINGS");
    const float cx = x0 + w - 26.0f * s, cy = y0 + 24.0f * s;
    g_modMenu.closeX0 = cx - 18.0f * s; g_modMenu.closeY0 = cy - 18.0f * s;
    g_modMenu.closeX1 = cx + 18.0f * s; g_modMenu.closeY1 = cy + 18.0f * s;
    dl->AddLine(ImVec2(cx - 6.0f * s, cy - 6.0f * s), ImVec2(cx + 6.0f * s, cy + 6.0f * s), IM_COL32(220, 226, 236, 255), 1.8f * s);
    dl->AddLine(ImVec2(cx + 6.0f * s, cy - 6.0f * s), ImVec2(cx - 6.0f * s, cy + 6.0f * s), IM_COL32(220, 226, 236, 255), 1.8f * s);

    static const char* kLabels[10] = {
        "Scorebug", "Shot Clock", "Insights", "Tip-Off Bar", "Lineup",
        "Qtr Banners", "Halftime", "Player Wipe", "Sub Menu", "Pause Menu"
    };

    float ry = y0 + hdrH;
    for (int i = 0; i < 10; ++i) {
        const float rx0 = x0 + pad, rx1 = x0 + w - pad;
        g_modMenu.rowX0[i] = rx0; g_modMenu.rowY0[i] = ry;
        g_modMenu.rowX1[i] = rx1; g_modMenu.rowY1[i] = ry + rowH;
        const bool on = *ModMenu_FieldPtr(i);
        dl->AddRectFilled(ImVec2(rx0, ry), ImVec2(rx1, ry + rowH), IM_COL32(26, 30, 39, 255), 6.0f * s);
        dl->AddRect(ImVec2(rx0, ry), ImVec2(rx1, ry + rowH), IM_COL32(255, 255, 255, 28), 6.0f * s, 0, 1.0f * s);
        dl->AddText(font, 17.0f * s, ImVec2(std::floor((rx0 + 12.0f * s) + 0.5f), std::floor((ry + 10.0f * s) + 0.5f)), IM_COL32(242, 245, 250, 255), kLabels[i]);

        // Pill switch
        const float swW = 42.0f * s, swH = 22.0f * s;
        const float sx0 = rx1 - swW - 10.0f * s, sy0 = ry + (rowH - swH) * 0.5f;
        dl->AddRectFilled(ImVec2(sx0, sy0), ImVec2(sx0 + swW, sy0 + swH),
                          on ? IM_COL32(34, 211, 238, 255) : IM_COL32(62, 68, 82, 255), swH * 0.5f);
        const float knobX = on ? (sx0 + swW - swH * 0.5f) : (sx0 + swH * 0.5f);
        dl->AddCircleFilled(ImVec2(knobX, sy0 + swH * 0.5f), swH * 0.36f, IM_COL32(255, 255, 255, 255), 16);
        ry += rowH + 5.0f * s;
    }

    // Scorebug Style switcher row (2K27 / NBC / SPORTSNET / 2K25 / NBC V2)
    {
        const float rx0 = x0 + pad, rx1 = x0 + w - pad;
        g_modMenu.styX0 = rx0; g_modMenu.styY0 = ry;
        g_modMenu.styX1 = rx1; g_modMenu.styY1 = ry + rowH;
        dl->AddRectFilled(ImVec2(rx0, ry), ImVec2(rx1, ry + rowH), IM_COL32(28, 34, 46, 255), 6.0f * s);
        dl->AddRect(ImVec2(rx0, ry), ImVec2(rx1, ry + rowH), IM_COL32(255, 255, 255, 42), 6.0f * s, 0, 1.0f * s);
        dl->AddText(font, 17.0f * s, ImVec2(std::floor((rx0 + 12.0f * s) + 0.5f), std::floor((ry + 10.0f * s) + 0.5f)), IM_COL32(242, 245, 250, 255), "SB Style");
        const char* stName = (g_cfg.scorebugStyle == 1) ? "NBC"
                           : (g_cfg.scorebugStyle == 2) ? "SPORTSNET"
                           : (g_cfg.scorebugStyle == 3) ? "2K25"
                           : (g_cfg.scorebugStyle == 4) ? "NBC V2"
                                                        : "2K27";
        const ImU32 stCol  = (g_cfg.scorebugStyle == 1) ? IM_COL32(245, 158, 11, 255)
                           : (g_cfg.scorebugStyle == 2) ? IM_COL32(0, 168, 255, 255)
                           : (g_cfg.scorebugStyle == 3) ? IM_COL32(236, 240, 246, 255)
                           : (g_cfg.scorebugStyle == 4) ? IM_COL32(37, 99, 235, 255)
                                                        : IM_COL32(224, 52, 62, 255);
        const float bw = 78.0f * s, bh = 24.0f * s;
        const float bx0 = rx1 - bw - 10.0f * s, by0 = ry + (rowH - bh) * 0.5f;
        dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + bw, by0 + bh), stCol, 5.0f * s);
        const ImVec2 stSz = bold->CalcTextSizeA(13.5f * s, FLT_MAX, 0.0f, stName);
        dl->AddText(bold, 13.5f * s, ImVec2(std::floor((bx0 + (bw - stSz.x) * 0.5f) + 0.5f), std::floor((by0 + (bh - stSz.y) + 0.5f)) * 0.5f),
                    IM_COL32(255, 255, 255, 255), stName);
        ry += rowH + 5.0f * s;
    }

    // Footer: RESET + SAVE
    const float fy = ry + 6.0f * s;
    g_modMenu.rstX0 = x0 + pad; g_modMenu.rstY0 = fy;
    g_modMenu.rstX1 = x0 + 96.0f * s; g_modMenu.rstY1 = fy + 34.0f * s;
    dl->AddText(font, 15.5f * s, ImVec2(std::floor((x0 + 18.0f * s) + 0.5f), std::floor((fy + 9.0f * s) + 0.5f)), IM_COL32(180, 188, 204, 255), "RESET");

    g_modMenu.savX0 = x0 + w - pad - 88.0f * s; g_modMenu.savY0 = fy;
    g_modMenu.savX1 = x0 + w - pad; g_modMenu.savY1 = fy + 34.0f * s;
    dl->AddRectFilled(ImVec2(g_modMenu.savX0, g_modMenu.savY0), ImVec2(g_modMenu.savX1, g_modMenu.savY1),
                      IM_COL32(224, 52, 62, 255), 6.0f * s);
    dl->AddText(bold, 15.5f * s, ImVec2(std::floor((g_modMenu.savX0 + 22.0f * s) + 0.5f), std::floor((fy + 9.0f * s) + 0.5f)), IM_COL32(255, 255, 255, 255), "SAVE");
}