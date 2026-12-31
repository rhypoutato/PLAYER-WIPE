#pragma once
// mod_hub.h — Split-View Studio Redesign ("PATATAS MODS" Hub)
// Hosted cleanly via the native CREDITS screen (zero collision with SEB MODS / 2K Beats).
// Flat 2D ImGui only: zero blur, zero FBOs, 720p-scaled, bold high-contrast typography.
// Loads real PNG previews from /sdcard/Download/patatasportraits/scoreboards/ (lazy, cached once).

#include "imgui.h"
#include <GLES3/gl3.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>

#ifndef PWIPE_SB_PREVIEW_DIR
#define PWIPE_SB_PREVIEW_DIR "/sdcard/PatatasPortraits/scoreboards"
#endif

struct ModHubPreviewTex {
    GLuint id     = 0;
    int    w      = 0;
    int    h      = 0;
    bool   tried  = false;
    bool   loaded = false;
};

struct ModHubState {
    bool   open           = false;
    bool   closeRequested = false;
    double closeUntilSec  = -1.0;
    bool   showGear       = true;   // Persisted to /sdcard/Download/pwipe_hub.cfg
    int    scorebugPos    = 0;      // 0=BotCtr, 1=TopCtr, 2=TopL, 3=TopR, 4=BotL, 5=BotR
    bool   cfgLoaded      = false;
    int    tab            = 0;      // 0 = SCOREBUG & HUD, 1 = PRESENTATION
    bool   touchDown      = false;
    bool   downOnExit     = false;  // EXIT touch passes through to the game's BACK underneath
    ModHubPreviewTex previews[5]{};
};

static ModHubState g_modHub;

static const char* kModHubStyleNames[5] = { "PRIME 2K27", "NBC", "FANDUEL", "2K25", "NBC V2" };
static const char* kModHubPreviewFiles[5] = {
    "prime_2k27.png",
    "nbc.png",
    "fanduel.png",
    "2k25.png",
    "nbc_v2.png"
};
static const char* kModHubPosNames[6] = {
    "BOTTOM CENTER",
    "TOP CENTER",
    "TOP LEFT",
    "TOP RIGHT",
    "BOTTOM LEFT",
    "BOTTOM RIGHT"
};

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
        int v = 0;
        if (std::sscanf(line, "showGear=%d", &v) == 1) {
            g_modHub.showGear = (v != 0);
        } else if (std::sscanf(line, "scorebugPos=%d", &v) == 1) {
            g_modHub.scorebugPos = std::clamp(v, 0, 5);
        }
    }
    std::fclose(fp);
}

static inline void ModHub_SaveCfg() {
    FILE* fp = std::fopen("/sdcard/Download/pwipe_hub.cfg", "w");
    if (!fp) return;
    std::fprintf(fp, "showGear=%d\n", g_modHub.showGear ? 1 : 0);
    std::fprintf(fp, "scorebugPos=%d\n", std::clamp(g_modHub.scorebugPos, 0, 5));
    std::fclose(fp);
}

static inline void ModHub_EnsurePreviewLoaded(int idx) {
    if (idx < 0 || idx >= 5) return;
    ModHubPreviewTex& pt = g_modHub.previews[idx];
    if (pt.tried) return;
    pt.tried = true;

    static const char* kDirs[3] = {
        "/sdcard/PatatasPortraits/scoreboards",
        "/storage/emulated/0/PatatasPortraits/scoreboards",
        "/sdcard/Download/patatasportraits/scoreboards"
    };
    char path[256];
    path[0] = '\0';
    for (int d = 0; d < 3; ++d) {
        std::snprintf(path, sizeof(path), "%s/%s", kDirs[d], kModHubPreviewFiles[idx]);
        FILE* f = std::fopen(path, "rb");
        if (f) { std::fclose(f); break; }
        path[0] = '\0';
    }
    if (!path[0]) return;

    int w = 0, h = 0, ch = 0;
    unsigned char* px = stbi_load(path, &w, &h, &ch, 4);
    if (!px || w <= 0 || h <= 0) {
        if (px) stbi_image_free(px);
        return;
    }

    GLuint tid = 0;
    glGenTextures(1, &tid);
    if (tid != 0) {
        glBindTexture(GL_TEXTURE_2D, tid);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
        glBindTexture(GL_TEXTURE_2D, 0);
        pt.id = tid;
        pt.w = w;
        pt.h = h;
        pt.loaded = true;
    }
    stbi_image_free(px);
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
    static constexpr ImU32 kBg        = IM_COL32(12, 15, 21, 253);
    static constexpr ImU32 kTopBar    = IM_COL32(17, 21, 30, 255);
    static constexpr ImU32 kCard      = IM_COL32(23, 28, 39, 255);
    static constexpr ImU32 kCardSub   = IM_COL32(19, 24, 34, 255);
    static constexpr ImU32 kCardAct   = IM_COL32(36, 22, 31, 255);
    static constexpr ImU32 kCardAlt   = IM_COL32(32, 38, 52, 255);
    static constexpr ImU32 kBorder    = IM_COL32(52, 62, 82, 255);
    static constexpr ImU32 kBorderHi  = IM_COL32(94, 108, 136, 255);
    static constexpr ImU32 kCrimson   = IM_COL32(225, 29, 72, 255);
    static constexpr ImU32 kCrimsonLo = IM_COL32(225, 29, 72, 70);
    static constexpr ImU32 kText      = IM_COL32(248, 250, 253, 255);
    static constexpr ImU32 kMuted     = IM_COL32(166, 177, 198, 255);
    static constexpr ImU32 kDim       = IM_COL32(108, 120, 142, 255);
}

struct HubLayout {
    float W, H, s;
    float topH;
    ImVec2 exitA, exitB;
    ImVec2 tabA[2], tabB[2];

    // Tab 0 — Split-View Studio
    ImVec2 sbMasterA, sbMasterB;
    ImVec2 styleBtnA[5], styleBtnB[5];
    ImVec2 posBarA, posBarB;
    ImVec2 posPrevA, posPrevB;
    ImVec2 posNextA, posNextB;
    ImVec2 hudRowA[3], hudRowB[3];

    // Right column preview panel + 6-point position grid
    ImVec2 pvPanelA, pvPanelB;
    ImVec2 pvImgA, pvImgB;
    ImVec2 posDotA[6], posDotB[6];

    // Tab 1 — 2x3 large Presentation toggle grid
    ImVec2 pRowA[6], pRowB[6];
};

template <typename CfgT>
static inline HubLayout ModHub_ComputeLayout(float W, float H, const CfgT& /*cfg*/) {
    HubLayout L{};
    L.W = W; L.H = H;
    L.s = std::min(W / 1280.0f, H / 720.0f);
    const float s = L.s;
    L.topH = 112.0f * s;

    // Top bar: < EXIT on left, centered bold title, 2 bold tabs underneath
    L.exitA = ImVec2(32.0f * s, 16.0f * s);
    L.exitB = ImVec2(146.0f * s, 58.0f * s);

    const float tabW = 246.0f * s;
    const float tabGap = 14.0f * s;
    const float tabX0 = (W - (tabW * 2.0f + tabGap)) * 0.5f;
    for (int i = 0; i < 2; ++i) {
        L.tabA[i] = ImVec2(tabX0 + i * (tabW + tabGap), 66.0f * s);
        L.tabB[i] = ImVec2(L.tabA[i].x + tabW, 108.0f * s);
    }

    const float padX = 36.0f * s;
    const float bodyY0 = L.topH + 20.0f * s;
    const float bodyY1 = H - 28.0f * s;
    const float bodyH = bodyY1 - bodyY0;
    const float colGap = 24.0f * s;
    const float leftW = (W - padX * 2.0f - colGap) * 0.49f;
    const float lx0 = padX;
    const float lx1 = lx0 + leftW;
    const float rx0 = lx1 + colGap;
    const float rx1 = W - padX;

    // Tab 0 — Left controls
    {
        float y = bodyY0;
        const float masterH = 62.0f * s;
        L.sbMasterA = ImVec2(lx0, y);
        L.sbMasterB = ImVec2(lx1, y + masterH);
        y += masterH + 34.0f * s; // space for "SCOREBUG STYLE" heading

        // 2-column grid for 5 style buttons (row 2 col 0 spans full half or clean wide button)
        const float sGapX = 12.0f * s;
        const float sGapY = 10.0f * s;
        const float sW = (leftW - sGapX) * 0.5f;
        const float sH = 48.0f * s;
        for (int i = 0; i < 5; ++i) {
            const int r = i / 2;
            const int c = i % 2;
            const float bx0 = lx0 + c * (sW + sGapX);
            const float by0 = y + r * (sH + sGapY);
            const float bx1 = (i == 4) ? (lx0 + sW) : (bx0 + sW);
            L.styleBtnA[i] = ImVec2(bx0, by0);
            L.styleBtnB[i] = ImVec2(bx1, by0 + sH);
        }
        y += 3.0f * sH + 2.0f * sGapY + 18.0f * s;

        // Position selector bar: POSITION   < BOTTOM CENTER >
        const float posH = 52.0f * s;
        L.posBarA = ImVec2(lx0, y);
        L.posBarB = ImVec2(lx1, y + posH);
        L.posPrevA = ImVec2(lx1 - 246.0f * s, y);
        L.posPrevB = ImVec2(lx1 - 196.0f * s, y + posH);
        L.posNextA = ImVec2(lx1 - 54.0f * s, y);
        L.posNextB = ImVec2(lx1, y + posH);
        y += posH + 14.0f * s;

        // Remaining height split across 3 large HUD toggle rows
        const float rem = bodyY1 - y;
        const float hGap = 10.0f * s;
        const float hH = std::clamp((rem - hGap * 2.0f) / 3.0f, 48.0f * s, 60.0f * s);
        for (int i = 0; i < 3; ++i) {
            const float ry = y + i * (hH + hGap);
            L.hudRowA[i] = ImVec2(lx0, ry);
            L.hudRowB[i] = ImVec2(lx1, ry + hH);
        }
    }

    // Tab 0 — Right preview showcase panel + 6-point clickable screen grid
    {
        L.pvPanelA = ImVec2(rx0, bodyY0);
        L.pvPanelB = ImVec2(rx1, bodyY1);

        const float innerPad = 24.0f * s;
        const float imgTop = bodyY0 + 68.0f * s;
        const float imgH = bodyH * 0.50f;
        L.pvImgA = ImVec2(rx0 + innerPad, imgTop);
        L.pvImgB = ImVec2(rx1 - innerPad, imgTop + imgH);

        // 6-point screen position selector (Top L/C/R, Bottom L/C/R)
        // Maps directly to scorebugPos: 0=BotC, 1=TopC, 2=TopL, 3=TopR, 4=BotL, 5=BotR
        const float gridTop = L.pvImgB.y + 24.0f * s;
        const float gridH = bodyY1 - gridTop - 16.0f * s;
        const float cellW = (rx1 - rx0 - innerPad * 2.0f) / 3.0f;
        const float cellH = gridH * 0.5f;

        // Visual grid order: [row0: TopL(2), TopC(1), TopR(3)], [row1: BotL(4), BotC(0), BotR(5)]
        const int posOrder[6] = { 2, 1, 3, 4, 0, 5 };
        for (int g = 0; g < 6; ++g) {
            const int r = g / 3;
            const int c = g % 3;
            const int posId = posOrder[g];
            const float cx0 = rx0 + innerPad + c * cellW;
            const float cy0 = gridTop + r * cellH;
            L.posDotA[posId] = ImVec2(cx0 + 4.0f * s, cy0 + 4.0f * s);
            L.posDotB[posId] = ImVec2(cx0 + cellW - 4.0f * s, cy0 + cellH - 4.0f * s);
        }
    }

    // Tab 1 — 2 columns x 3 rows of oversized easy-to-tap Presentation cards
    {
        const float gGapX = 20.0f * s;
        const float gGapY = 18.0f * s;
        const float cW = (W - padX * 2.0f - gGapX) * 0.5f;
        const float cH = (bodyH - gGapY * 2.0f) / 3.0f;
        for (int i = 0; i < 6; ++i) {
            const int r = i / 2;
            const int c = i % 2;
            const float cx0 = padX + c * (cW + gGapX);
            const float cy0 = bodyY0 + r * (cH + gGapY);
            L.pRowA[i] = ImVec2(cx0, cy0);
            L.pRowB[i] = ImVec2(cx0 + cW, cy0 + cH);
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

static inline void ModHub_DrawPillSwitch(ImDrawList* dl, const ImVec2& sa, const ImVec2& sb, bool on) {
    const float sh = sb.y - sa.y;
    dl->AddRectFilled(sa, sb, on ? hub_col::kCrimson : IM_COL32(55, 64, 82, 255), sh * 0.5f);
    const float knobX = on ? (sb.x - sh * 0.5f) : (sa.x + sh * 0.5f);
    dl->AddCircleFilled(ImVec2(knobX, (sa.y + sb.y) * 0.5f), sh * 0.37f, hub_col::kText, 24);
}

static inline void ModHub_DrawToggleRow(ImDrawList* dl, const ImVec2& a, const ImVec2& b, float s,
                                        const char* title, bool on, ImFont* boldF, float fontSize) {
    ImFont* fB = ModHub_PickFont(boldF);
    dl->AddRectFilled(a, b, on ? hub_col::kCard : hub_col::kCardSub, 12.0f * s);
    dl->AddRect(a, b, on ? hub_col::kBorderHi : hub_col::kBorder, 12.0f * s, 0, 1.4f * s);
    const float cy = (a.y + b.y) * 0.5f;
    const ImVec2 ts = fB->CalcTextSizeA(fontSize, 10000.0f, 0.0f, title);
    dl->AddText(fB, fontSize, ImVec2(a.x + 22.0f * s, cy - ts.y * 0.5f),
                on ? hub_col::kText : hub_col::kMuted, title);

    const float sw = 66.0f * s, sh = 34.0f * s;
    const ImVec2 sa(b.x - 18.0f * s - sw, cy - sh * 0.5f);
    const ImVec2 sb(sa.x + sw, sa.y + sh);
    ModHub_DrawPillSwitch(dl, sa, sb, on);
}

template <typename CfgT>
static inline bool ModHub_HandleTouch(float x, float y, int action, CfgT& cfg) {
    if (!g_modHub.open) return false;
    ModHub_LoadCfg();
    const ImVec2 dsz = ImGui::GetIO().DisplaySize;
    if (dsz.x <= 1.0f || dsz.y <= 1.0f) return true;
    const HubLayout L = ModHub_ComputeLayout(dsz.x, dsz.y, cfg);
    const bool onExit = ModHub_Hit(x, y, L.exitA, L.exitB, 16.0f * L.s);

    if (action == 0) {
        g_modHub.touchDown = true;
        g_modHub.downOnExit = onExit;
        return !onExit;
    }
    if (action != 1 || !g_modHub.touchDown) return !g_modHub.downOnExit;
    g_modHub.touchDown = false;

    if (g_modHub.downOnExit) {
        if (onExit) ModHub_RequestClose();
        return false;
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
        for (int i = 0; i < 5; ++i) {
            if (ModHub_Hit(x, y, L.styleBtnA[i], L.styleBtnB[i], 3.0f * L.s)) {
                cfg.scorebugStyle = i;
                return true;
            }
        }
        // Position arrows or tapping the bar cycles position
        if (ModHub_Hit(x, y, L.posPrevA, L.posPrevB, 6.0f * L.s)) {
            g_modHub.scorebugPos = (g_modHub.scorebugPos + 5) % 6;
            ModHub_SaveCfg();
            return true;
        }
        if (ModHub_Hit(x, y, L.posNextA, L.posNextB, 6.0f * L.s) ||
            ModHub_Hit(x, y, L.posBarA, L.posBarB)) {
            g_modHub.scorebugPos = (g_modHub.scorebugPos + 1) % 6;
            ModHub_SaveCfg();
            return true;
        }
        // 6-point clickable position grid under preview
        for (int p = 0; p < 6; ++p) {
            if (ModHub_Hit(x, y, L.posDotA[p], L.posDotB[p])) {
                g_modHub.scorebugPos = p;
                ModHub_SaveCfg();
                return true;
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

    // Prefer crisp upright condFont / wide headerFont instead of slanted wipeNameFont
    ImFont* fB = ModHub_PickFont(condFont ? condFont : (headerFont ? headerFont : boldFont));
    ImFont* fC = ModHub_PickFont(condFont ? condFont : fB);
    ImFont* fH = ModHub_PickFont(headerFont ? headerFont : fB);

    const ImVec2 dsz = ImGui::GetIO().DisplaySize;
    if (dsz.x <= 1.0f || dsz.y <= 1.0f) return;
    const HubLayout L = ModHub_ComputeLayout(dsz.x, dsz.y, cfg);
    const float s = L.s;
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    // Matte dark backdrop + clean header
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), dsz, hub_col::kBg);
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(L.W, L.topH), hub_col::kTopBar);
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(L.W, 3.0f * s), hub_col::kCrimson);
    dl->AddLine(ImVec2(0.0f, L.topH), ImVec2(L.W, L.topH), hub_col::kBorder, 1.5f * s);

    // < EXIT pill
    dl->AddRectFilled(L.exitA, L.exitB, IM_COL32(38, 21, 29, 255), 10.0f * s);
    dl->AddRect(L.exitA, L.exitB, hub_col::kCrimson, 10.0f * s, 0, 1.5f * s);
    ModHub_DrawTextCentered(dl, fB, (L.exitA.x + L.exitB.x) * 0.5f, (L.exitA.y + L.exitB.y) * 0.5f,
                            18.5f * s, hub_col::kCrimson, "< EXIT");

    // Centered bold title
    ModHub_DrawTextCentered(dl, fB, L.W * 0.5f, 36.0f * s, 30.0f * s, hub_col::kText, "PATATAS MODS");

    // 2 bold tabs
    static const char* kTabs[2] = { "SCOREBUG & HUD", "PRESENTATION" };
    for (int i = 0; i < 2; ++i) {
        const bool act = (g_modHub.tab == i);
        dl->AddRectFilled(L.tabA[i], L.tabB[i], act ? hub_col::kCard : IM_COL32(20, 24, 34, 255), 8.0f * s);
        if (act) {
            dl->AddRectFilled(ImVec2(L.tabA[i].x, L.tabB[i].y - 4.0f * s),
                              L.tabB[i], hub_col::kCrimson, 4.0f * s);
        }
        ModHub_DrawTextCentered(dl, fB, (L.tabA[i].x + L.tabB[i].x) * 0.5f,
                                (L.tabA[i].y + L.tabB[i].y) * 0.5f - 1.0f * s,
                                18.0f * s, act ? hub_col::kCrimson : hub_col::kMuted, kTabs[i]);
    }

    if (g_modHub.tab == 0) {
        const int curStyle = std::clamp(cfg.scorebugStyle, 0, 4);
        const int curPos   = std::clamp(g_modHub.scorebugPos, 0, 5);

        // Master toggle
        ModHub_DrawToggleRow(dl, L.sbMasterA, L.sbMasterB, s, "SCOREBUG OVERLAY", cfg.scorebug, fB, 21.0f * s);

        // Section label
        dl->AddText(fB, 17.5f * s, ImVec2(L.styleBtnA[0].x + 2.0f * s, L.styleBtnA[0].y - 26.0f * s),
                    hub_col::kCrimson, "SCOREBUG STYLE");

        // 5 bold style selector buttons
        for (int i = 0; i < 5; ++i) {
            const bool sel = (i == curStyle);
            dl->AddRectFilled(L.styleBtnA[i], L.styleBtnB[i],
                              sel ? hub_col::kCardAct : hub_col::kCard, 10.0f * s);
            dl->AddRect(L.styleBtnA[i], L.styleBtnB[i],
                        sel ? hub_col::kCrimson : hub_col::kBorder, 10.0f * s, 0, sel ? 2.2f * s : 1.2f * s);
            const float cy = (L.styleBtnA[i].y + L.styleBtnB[i].y) * 0.5f;
            ModHub_DrawTextCentered(dl, fB, (L.styleBtnA[i].x + L.styleBtnB[i].x) * 0.5f, cy,
                                    18.5f * s, sel ? hub_col::kText : hub_col::kMuted, kModHubStyleNames[i]);
            if (sel) {
                const ImVec2 cc(L.styleBtnB[i].x - 22.0f * s, cy);
                dl->AddCircleFilled(cc, 10.0f * s, hub_col::kCrimson, 20);
                dl->AddLine(ImVec2(cc.x - 4.5f * s, cc.y + 0.5f * s),
                            ImVec2(cc.x - 1.0f * s, cc.y + 4.0f * s), hub_col::kText, 2.2f * s);
                dl->AddLine(ImVec2(cc.x - 1.0f * s, cc.y + 4.0f * s),
                            ImVec2(cc.x + 5.0f * s, cc.y - 3.5f * s), hub_col::kText, 2.2f * s);
            }
        }

        // Position selector bar: POSITION   < BOTTOM CENTER >
        dl->AddRectFilled(L.posBarA, L.posBarB, hub_col::kCard, 11.0f * s);
        dl->AddRect(L.posBarA, L.posBarB, hub_col::kBorderHi, 11.0f * s, 0, 1.3f * s);
        {
            const float pcy = (L.posBarA.y + L.posBarB.y) * 0.5f;
            const ImVec2 pts = fB->CalcTextSizeA(19.5f * s, 10000.0f, 0.0f, "POSITION");
            dl->AddText(fB, 19.5f * s, ImVec2(L.posBarA.x + 22.0f * s, pcy - pts.y * 0.5f),
                        hub_col::kText, "POSITION");

            const ImVec2 pillA(L.posPrevA.x, L.posBarA.y + 8.0f * s);
            const ImVec2 pillB(L.posNextB.x - 10.0f * s, L.posBarB.y - 8.0f * s);
            dl->AddRectFilled(pillA, pillB, IM_COL32(42, 22, 32, 255), 8.0f * s);
            dl->AddRect(pillA, pillB, hub_col::kCrimson, 8.0f * s, 0, 1.4f * s);
            ModHub_DrawTextCentered(dl, fB, (L.posPrevA.x + L.posPrevB.x) * 0.5f, pcy, 20.0f * s, hub_col::kCrimson, "<");
            ModHub_DrawTextCentered(dl, fB, (L.posNextA.x + L.posNextB.x) * 0.5f - 6.0f * s, pcy, 20.0f * s, hub_col::kCrimson, ">");
            ModHub_DrawTextCentered(dl, fB, (L.posPrevB.x + L.posNextA.x) * 0.5f - 3.0f * s, pcy,
                                    16.5f * s, hub_col::kText, kModHubPosNames[curPos]);
        }

        // Bottom 3 HUD toggles
        ModHub_DrawToggleRow(dl, L.hudRowA[0], L.hudRowB[0], s, "PAUSE MENU",    cfg.pauseMenu,       fB, 19.5f * s);
        ModHub_DrawToggleRow(dl, L.hudRowA[1], L.hudRowB[1], s, "SUB MENU PILL", cfg.subMenu,         fB, 19.5f * s);
        ModHub_DrawToggleRow(dl, L.hudRowA[2], L.hudRowB[2], s, "GEAR ICON",     g_modHub.showGear,   fB, 19.5f * s);

        // Right column: Preview card + real PNG from patatasportraits/scoreboards/
        dl->AddRectFilled(L.pvPanelA, L.pvPanelB, IM_COL32(18, 22, 31, 255), 14.0f * s);
        dl->AddRect(L.pvPanelA, L.pvPanelB, hub_col::kCrimson, 14.0f * s, 0, 1.8f * s);

        char pvHdr[64];
        std::snprintf(pvHdr, sizeof(pvHdr), "PREVIEW - %s", kModHubStyleNames[curStyle]);
        ModHub_DrawTextCentered(dl, fB, (L.pvPanelA.x + L.pvPanelB.x) * 0.5f,
                                L.pvPanelA.y + 36.0f * s, 21.5f * s, hub_col::kText, pvHdr);

        // Preview frame
        dl->AddRectFilled(L.pvImgA, L.pvImgB, IM_COL32(10, 13, 19, 255), 10.0f * s);
        dl->AddRect(L.pvImgA, L.pvImgB, hub_col::kBorder, 10.0f * s, 0, 1.3f * s);

        ModHub_EnsurePreviewLoaded(curStyle);
        const ModHubPreviewTex& pt = g_modHub.previews[curStyle];
        if (pt.loaded && pt.id != 0 && pt.w > 0 && pt.h > 0) {
            const float fw = (L.pvImgB.x - L.pvImgA.x) - 16.0f * s;
            const float fh = (L.pvImgB.y - L.pvImgA.y) - 16.0f * s;
            const float aspect = static_cast<float>(pt.w) / static_cast<float>(pt.h);
            float dw = fw, dh = fw / aspect;
            if (dh > fh) { dh = fh; dw = fh * aspect; }
            const float ix = (L.pvImgA.x + L.pvImgB.x - dw) * 0.5f;
            const float iy = (L.pvImgA.y + L.pvImgB.y - dh) * 0.5f;
            dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(pt.id)),
                         ImVec2(ix, iy), ImVec2(ix + dw, iy + dh));
        } else {
            const float pcx = (L.pvImgA.x + L.pvImgB.x) * 0.5f;
            const float pcy = (L.pvImgA.y + L.pvImgB.y) * 0.5f;
            ModHub_DrawTextCentered(dl, fB, pcx, pcy - 18.0f * s, 20.0f * s, hub_col::kMuted, "DROP PNG PREVIEW HERE");
            char hint[160];
            std::snprintf(hint, sizeof(hint), "PatatasPortraits/scoreboards/%s", kModHubPreviewFiles[curStyle]);
            ModHub_DrawTextCentered(dl, fC, pcx, pcy + 14.0f * s, 16.5f * s, hub_col::kDim, hint);
        }

        // 6-point clickable screen position grid
        static const char* kShortPos[6] = {
            "BOTTOM CENTER", "TOP CENTER", "TOP LEFT", "TOP RIGHT", "BOTTOM LEFT", "BOTTOM RIGHT"
        };
        for (int p = 0; p < 6; ++p) {
            const bool active = (p == curPos);
            const ImVec2 a = L.posDotA[p];
            const ImVec2 b = L.posDotB[p];
            const float cx = (a.x + b.x) * 0.5f;
            const float cy = (a.y + b.y) * 0.5f;
            if (active) {
                dl->AddRectFilled(a, b, IM_COL32(36, 20, 29, 255), 10.0f * s);
                dl->AddRect(a, b, hub_col::kCrimson, 10.0f * s, 0, 1.4f * s);
                dl->AddCircleFilled(ImVec2(cx, cy - 11.0f * s), 13.0f * s, hub_col::kCrimsonLo, 24);
                dl->AddCircleFilled(ImVec2(cx, cy - 11.0f * s), 8.0f * s, hub_col::kCrimson, 24);
            } else {
                dl->AddCircleFilled(ImVec2(cx, cy - 11.0f * s), 7.5f * s, hub_col::kDim, 20);
            }
            ModHub_DrawTextCentered(dl, fB, cx, cy + 16.0f * s, 13.8f * s,
                                    active ? hub_col::kText : hub_col::kMuted, kShortPos[p]);
        }
    } else {
        // Tab 1: Oversized Presentation toggle grid (2x3)
        static const char* kPNames[6] = {
            "PLAYER WIPE", "STARTING LINEUP", "TIP-OFF BAR",
            "HALFTIME REPORT", "QUARTER BANNERS", "INSIGHTS"
        };
        static const char* kPDescs[6] = {
            "Star player replay wipe card",
            "Pregame starting 5 graphic",
            "Opening matchup banner",
            "Halftime box-score summary",
            "Start & end of quarter banners",
            "Live stats & matchup flyouts"
        };
        const bool pVals[6] = {
            cfg.playerWipe, cfg.lineup, cfg.tipOffBar,
            cfg.halftime, cfg.qtrBanners, cfg.insights
        };
        for (int i = 0; i < 6; ++i) {
            const ImVec2 a = L.pRowA[i];
            const ImVec2 b = L.pRowB[i];
            const bool on = pVals[i];
            dl->AddRectFilled(a, b, on ? hub_col::kCard : hub_col::kCardSub, 14.0f * s);
            if (on) {
                dl->AddRectFilled(a, ImVec2(a.x + 6.0f * s, b.y), hub_col::kCrimson, 14.0f * s, ImDrawFlags_RoundCornersLeft);
            }
            dl->AddRect(a, b, on ? hub_col::kBorderHi : hub_col::kBorder, 14.0f * s, 0, 1.5f * s);

            const float cy = (a.y + b.y) * 0.5f;
            dl->AddText(fB, 23.0f * s, ImVec2(a.x + 28.0f * s, cy - 22.0f * s),
                        on ? hub_col::kText : hub_col::kMuted, kPNames[i]);
            dl->AddText(fC, 17.5f * s, ImVec2(a.x + 28.0f * s, cy + 8.0f * s),
                        hub_col::kMuted, kPDescs[i]);

            const float sw = 72.0f * s, sh = 36.0f * s;
            const ImVec2 sa(b.x - 24.0f * s - sw, cy - sh * 0.5f);
            const ImVec2 sb(sa.x + sw, sa.y + sh);
            ModHub_DrawPillSwitch(dl, sa, sb, on);
        }
    }
}