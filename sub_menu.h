#pragma once
// Compact 2K27 Quick-Sub Card (top-left SUBS pill during live gameplay)
// Flat 2D ImGui matching approved mockup. Zero blur, zero FBOs.
#include <algorithm>
#include <cmath>
#include <vector>
#include <cstdio>
#include <cstring>
#include "imgui.h"
#include "player_wipe.h"

static constexpr int kSubMaxCourt = 5;
// Bench is dynamically sized via std::vector (no player limit)

struct SubPlayerRow {
    const void* pd = nullptr;
    char        lastName[32]{};
    char        portraitKey[64]{};
    uint32_t portraitId = 0;
    char        pos[8]{};
    int         jersey = 0;
    int         fouls  = 0;
    float       energy = 1.0f; // normalized 0..1
    bool        valid  = false;
};

struct SubMenuState {
    bool open      = false;
    bool pillShown = false;
    bool touchDown = false;
    float benchScrollY = 0.0f;
    float benchMaxScroll = 0.0f;
    bool  draggingBench = false;
    float dragLastY = 0.0f;
    float dragTotal = 0.0f;
    float benchClipX0 = 0, benchClipY0 = 0, benchClipX1 = 0, benchClipY1 = 0;
    char  statusMsg[48] = "TAP OUT + IN";
    double statusUntil = 0.0;
    const void* highlightInPd = nullptr;
    double highlightUntil = 0.0;
    char highlightName[32]{};
    bool autoSubs  = true;
    int  teamIdx   = 0; // 0 = home, 1 = away
    int  selOut    = -1;
    int  selIn     = -1;
    int  benchCount = 0;
    bool canSubNow = false;
    SubPlayerRow court[kSubMaxCourt]{};
    std::vector<SubPlayerRow> bench;
    // Cached hit-boxes in screen pixels
    float pillX0 = 0, pillY0 = 0, pillX1 = 0, pillY1 = 0;
    float panX0  = 0, panY0  = 0, panX1  = 0, panY1  = 0;
    float closeX0 = 0, closeY0 = 0, closeX1 = 0, closeY1 = 0;
    float autoX0  = 0, autoY0  = 0, autoX1  = 0, autoY1  = 0;
    float cRowX0[kSubMaxCourt]{}, cRowY0[kSubMaxCourt]{}, cRowX1[kSubMaxCourt]{}, cRowY1[kSubMaxCourt]{};
    std::vector<float> bRowX0, bRowY0, bRowX1, bRowY1;
    float cfmX0 = 0, cfmY0 = 0, cfmX1 = 0, cfmY1 = 0;
    float clrX0 = 0, clrY0 = 0, clrX1 = 0, clrY1 = 0;
    double lastRefreshAt = 0.0;
};

struct SubMenuCallbacks {
    void (*refresh)(SubMenuState& st) = nullptr;
    void (*applySwap)(int teamIdx, const SubPlayerRow& outP, const SubPlayerRow& inP, SubMenuState& st) = nullptr;
    void (*setAutoSubs)(int teamIdx, bool on) = nullptr;
};

inline SubMenuState g_subMenu = {};

namespace submenu_detail {
inline bool Hit(float x, float y, float x0, float y0, float x1, float y1) {
    return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}
inline ImU32 EnergyColor(float e) {
    if (e >= 0.65f) return IM_COL32(34, 197, 94, 255);
    if (e >= 0.35f) return IM_COL32(245, 158, 11, 255);
    return IM_COL32(239, 68, 68, 255);
}
} // namespace submenu_detail

// action: 0 = DOWN, 1 = UP, 2 = MOVE. Returns true if event should be consumed.
inline bool SubMenu_HandleTouch(float x, float y, int action, const SubMenuCallbacks& cb) {
    if (!g_subMenu.pillShown && !g_subMenu.open) return false;
    const bool inPill  = g_subMenu.pillShown &&
                         submenu_detail::Hit(x, y, g_subMenu.pillX0, g_subMenu.pillY0, g_subMenu.pillX1, g_subMenu.pillY1);
    const bool inPanel = g_subMenu.open &&
                         submenu_detail::Hit(x, y, g_subMenu.panX0, g_subMenu.panY0, g_subMenu.panX1, g_subMenu.panY1);
    const bool inBench = g_subMenu.open &&
                         submenu_detail::Hit(x, y, g_subMenu.benchClipX0, g_subMenu.benchClipY0, g_subMenu.benchClipX1, g_subMenu.benchClipY1);

    if (action == 0) { // DOWN
        if (inPill) {
            g_subMenu.open = !g_subMenu.open;
            g_subMenu.touchDown = true;
            g_subMenu.draggingBench = false;
            if (g_subMenu.open && cb.refresh) cb.refresh(g_subMenu);
            return true;
        }
        if (inPanel) {
            g_subMenu.touchDown = true;
            g_subMenu.draggingBench = false;
            if (inBench) {
                g_subMenu.draggingBench = true;
                g_subMenu.dragLastY = y;
                g_subMenu.dragTotal = 0.0f;
                return true;
            }
            if (submenu_detail::Hit(x, y, g_subMenu.closeX0, g_subMenu.closeY0, g_subMenu.closeX1, g_subMenu.closeY1)) {
                g_subMenu.open = false;
                return true;
            }
            if (submenu_detail::Hit(x, y, g_subMenu.autoX0, g_subMenu.autoY0, g_subMenu.autoX1, g_subMenu.autoY1)) {
                g_subMenu.autoSubs = !g_subMenu.autoSubs;
                if (cb.setAutoSubs) cb.setAutoSubs(g_subMenu.teamIdx, g_subMenu.autoSubs);
                return true;
            }
            for (int i = 0; i < kSubMaxCourt; ++i) {
                if (g_subMenu.court[i].valid &&
                    submenu_detail::Hit(x, y, g_subMenu.cRowX0[i], g_subMenu.cRowY0[i], g_subMenu.cRowX1[i], g_subMenu.cRowY1[i])) {
                    g_subMenu.selOut = (g_subMenu.selOut == i) ? -1 : i;
                    return true;
                }
            }
            if (submenu_detail::Hit(x, y, g_subMenu.clrX0, g_subMenu.clrY0, g_subMenu.clrX1, g_subMenu.clrY1)) {
                g_subMenu.selOut = -1;
                g_subMenu.selIn  = -1;
                return true;
            }
            if (submenu_detail::Hit(x, y, g_subMenu.cfmX0, g_subMenu.cfmY0, g_subMenu.cfmX1, g_subMenu.cfmY1)) {
                if (g_subMenu.selOut >= 0 && g_subMenu.selIn >= 0 && g_subMenu.selIn < static_cast<int>(g_subMenu.bench.size()) && cb.applySwap) {
                    cb.applySwap(g_subMenu.teamIdx, g_subMenu.court[g_subMenu.selOut], g_subMenu.bench[g_subMenu.selIn], g_subMenu);
                    std::snprintf(g_subMenu.statusMsg, sizeof(g_subMenu.statusMsg),
                                  g_subMenu.canSubNow ? "SUB APPLIED" : "QUEUED FOR NEXT WHISTLE");
                    g_subMenu.statusUntil = ImGui::GetTime() + 3.0;
                    g_subMenu.selOut = -1;
                    g_subMenu.selIn  = -1;
                }
                return true;
            }
            return true;
        }
        g_subMenu.touchDown = false;
        g_subMenu.draggingBench = false;
        return false;
    }
    if (action == 2) { // MOVE
        if (g_subMenu.draggingBench) {
            const float dy = y - g_subMenu.dragLastY;
            g_subMenu.dragLastY = y;
            g_subMenu.dragTotal += std::fabs(dy);
            g_subMenu.benchScrollY = std::clamp(g_subMenu.benchScrollY - dy, 0.0f, g_subMenu.benchMaxScroll);
            return true;
        }
        return g_subMenu.touchDown || inPanel;
    }
    if (action == 1 || action == 3) { // UP or CANCEL
        const bool wasDrag = g_subMenu.draggingBench;
        const float dragged = g_subMenu.dragTotal;
        const bool eat = g_subMenu.touchDown;
        g_subMenu.touchDown = false;
        g_subMenu.draggingBench = false;
        if (action == 3) return false;
        if (wasDrag && dragged < 28.0f && inBench) {
            for (int i = 0; i < static_cast<int>(g_subMenu.bench.size()) && i < static_cast<int>(g_subMenu.bRowY0.size()); ++i) {
                if (g_subMenu.bench[i].valid &&
                    g_subMenu.bRowY1[i] > g_subMenu.bRowY0[i] &&
                    submenu_detail::Hit(x, y, g_subMenu.bRowX0[i], g_subMenu.bRowY0[i], g_subMenu.bRowX1[i], g_subMenu.bRowY1[i])) {
                    g_subMenu.selIn = (g_subMenu.selIn == i) ? -1 : i;
                    break;
                }
            }
        }
        return eat;
    }
    return false;
}

inline void SubMenu_DrawRow(ImDrawList* dl, ImFont* font, ImFont* bold,
                            const SubPlayerRow& p, float x0, float y0, float w, float h, float s,
                            bool selected, bool isOut, bool isIn, bool highlightNew = false) {
    ImU32 bg = IM_COL32(24, 28, 36, 248);
    ImU32 bd = IM_COL32(255, 255, 255, 30);
    if (selected && isOut) { bg = IM_COL32(58, 24, 28, 250); bd = IM_COL32(239, 68, 68, 240); }
    if (selected && isIn)  { bg = IM_COL32(18, 52, 42, 250); bd = IM_COL32(16, 185, 129, 240); }
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h), bg, 6.0f * s);
    if (highlightNew) {
        // Layered flat 2D red glow outline (zero blur)
        dl->AddRect(ImVec2(x0 - 3.0f * s, y0 - 3.0f * s), ImVec2(x0 + w + 3.0f * s, y0 + h + 3.0f * s),
                    IM_COL32(239, 68, 68, 55), 8.0f * s, 0, 4.0f * s);
        dl->AddRect(ImVec2(x0 - 1.5f * s, y0 - 1.5f * s), ImVec2(x0 + w + 1.5f * s, y0 + h + 1.5f * s),
                    IM_COL32(239, 68, 68, 120), 7.0f * s, 0, 2.2f * s);
        bd = IM_COL32(248, 113, 113, 255);
    }
    dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + w, y0 + h), bd, 6.0f * s, 0, (selected || highlightNew) ? 2.0f * s : 1.0f * s);

    if (!p.valid) return;
    // Mini circular portrait or fallback initials
    const float pr = (h - 10.0f * s) * 0.5f;
    const float pcx = x0 + 8.0f * s + pr;
    const float pcy = y0 + h * 0.5f;
    CachedTexture tex = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, p.portraitKey, "s5");
    if (tex.id == 0 && p.portraitId != 0) {
        char idKey[16];
        std::snprintf(idKey, sizeof(idKey), "%u", static_cast<unsigned>(p.portraitId));
        tex = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, idKey, "s5id");
    }
    if (tex.id == 0) tex = Wipe_GetPortrait(kPortraitDir, kPortraitDirAlt, p.portraitKey, "port");
    if (tex.id != 0) {
        dl->AddImageRounded((ImTextureID)(uintptr_t)tex.id,
                            ImVec2(pcx - pr, pcy - pr), ImVec2(pcx + pr, pcy + pr),
                            ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 255), pr);
    } else {
        dl->AddCircleFilled(ImVec2(pcx, pcy), pr, IM_COL32(44, 50, 62, 255), 20);
        dl->AddCircle(ImVec2(pcx, pcy), pr, IM_COL32(255, 255, 255, 60), 20, 1.0f * s);
        char init[2] = { p.lastName[0] ? p.lastName[0] : '?', '\0' };
        const float initSz = 16.0f * s;
        const ImVec2 isz = bold->CalcTextSizeA(initSz, FLT_MAX, 0.0f, init);
        dl->AddText(bold, initSz, ImVec2(std::floor((pcx - isz.x * 0.5f) + 0.5f), std::floor((pcy - isz.y * 0.5f) + 0.5f)),
                    IM_COL32(226, 232, 240, 255), init);
    }

    char meta[24];
    std::snprintf(meta, sizeof(meta), "%s #%d", p.pos[0] ? p.pos : "F", p.jersey);
    dl->AddText(font, 12.5f * s, ImVec2(std::floor((pcx + pr + 8.0f * s) + 0.5f), std::floor((y0 + 6.0f * s) + 0.5f)), IM_COL32(180, 190, 206, 255), meta);
    dl->AddText(bold, 16.5f * s, ImVec2(std::floor((pcx + pr + 8.0f * s) + 0.5f), std::floor((y0 + 21.0f * s) + 0.5f)), IM_COL32(255, 255, 255, 255), p.lastName);

    if (highlightNew) {
        const float bw = 28.0f * s, bh = 16.0f * s;
        const float bx = x0 + w - bw - 8.0f * s, by = y0 + 5.0f * s;
        dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), IM_COL32(220, 38, 38, 255), 3.0f * s);
        const ImVec2 isz = bold->CalcTextSizeA(10.5f * s, FLT_MAX, 0.0f, "IN");
        dl->AddText(bold, 10.5f * s, ImVec2(std::floor((bx + (bw - isz.x) * 0.5f) + 0.5f), std::floor((by + (bh - isz.y) * 0.5f) + 0.5f)),
                    IM_COL32(255, 255, 255, 255), "IN");
    }
    // Right side: PF badge + stamina bar
    char pf[16];
    std::snprintf(pf, sizeof(pf), "F:%d", p.fouls);
    if (!highlightNew) dl->AddText(font, 12.5f * s, ImVec2(std::floor((x0 + w - 48.0f * s) + 0.5f), std::floor((y0 + 7.0f * s) + 0.5f)), IM_COL32(215, 222, 232, 255), pf);
    const float barW = 58.0f * s, barH = 5.0f * s;
    const float bx0 = x0 + w - barW - 8.0f * s, by0 = y0 + h - 12.0f * s;
    dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + barW, by0 + barH), IM_COL32(46, 52, 64, 255), 2.5f * s);
    const float fill = std::clamp(p.energy, 0.0f, 1.0f);
    dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx0 + barW * fill, by0 + barH), submenu_detail::EnergyColor(fill), 2.5f * s);
}

inline void SubMenu_Draw(bool allowPill, const SubMenuCallbacks& cb, const CachedTexture& teamLogo, ImU32 teamCol, float pauseTop = 0.0f) {
    g_subMenu.pillShown = allowPill;
    if (!allowPill && !g_subMenu.open) return;
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    if (sz.x <= 1.0f || sz.y <= 1.0f) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    float s = std::clamp(std::min(sz.x / 1344.0f, sz.y / 756.0f), 0.55f, 2.20f);
    const float margin = 20.0f * s;
    ImFont* font  = g_hudSmallFont ? g_hudSmallFont : (ImGui::GetIO().FontDefault ? ImGui::GetIO().FontDefault : ImGui::GetFont());
    ImFont* bold  = g_wipeNameFont ? g_wipeNameFont : font;

    // Upper-right compact SUBS pill (live gameplay only, clear of top-left 2K27 watermark)
    const float pw = 98.0f * s, ph = 34.0f * s;
    const float px0 = sz.x - margin - pw, py0 = margin;
    if (allowPill) {
        g_subMenu.pillX0 = px0; g_subMenu.pillY0 = py0;
        g_subMenu.pillX1 = px0 + pw; g_subMenu.pillY1 = py0 + ph;
        dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + ph), IM_COL32(20, 23, 30, 232), ph * 0.5f);
        dl->AddRect(ImVec2(px0, py0), ImVec2(px0 + pw, py0 + ph),
                    g_subMenu.open ? IM_COL32(224, 52, 62, 255) : IM_COL32(255, 255, 255, 96), ph * 0.5f, 0, 1.3f * s);
        const ImVec2 pillTxtSz = bold->CalcTextSizeA(15.0f * s, FLT_MAX, 0.0f, "SUBS");
        dl->AddText(bold, 15.0f * s, ImVec2(std::floor((px0 + (pw - pillTxtSz.x) * 0.5f) + 0.5f), std::floor((py0 + (ph - pillTxtSz.y) * 0.5f) + 0.5f)), IM_COL32(255, 255, 255, 255), "SUBS");
    } else {
        g_subMenu.pillX0 = g_subMenu.pillY0 = g_subMenu.pillX1 = g_subMenu.pillY1 = 0.0f;
    }

    if (!g_subMenu.open) return;

    const double now = ImGui::GetTime();
    if (cb.refresh && (now - g_subMenu.lastRefreshAt) >= 1.00) {
        g_subMenu.lastRefreshAt = now;
        cb.refresh(g_subMenu);
    }

    // Upper-right compact floating card (shifted down cleanly below stock top-right gear icon)
    const float topClearY = py0 + ph + 46.0f * s;
    float cw = std::min(640.0f * s, sz.x * 0.62f);
    float ch = std::min(346.0f * s, sz.y - topClearY - 24.0f * s);
    float x0 = std::max(margin, sz.x - margin - cw);
    float y0 = topClearY;
    if (pauseTop > 0.0f) { // bigger, centred under the pause tiles; pill and in-game size unchanged
        s  = std::min((sz.y - pauseTop - 12.0f) / 346.0f, sz.x * 0.9f / 640.0f);
        cw = 640.0f * s;
        ch = 346.0f * s;
        x0 = (sz.x - cw) * 0.5f;
        y0 = pauseTop;
    }
    g_subMenu.panX0 = x0; g_subMenu.panY0 = y0; g_subMenu.panX1 = x0 + cw; g_subMenu.panY1 = y0 + ch;

    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + cw, y0 + ch), IM_COL32(16, 19, 25, 246), 10.0f * s);
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + cw, y0 + 3.0f * s), teamCol ? teamCol : IM_COL32(224, 52, 62, 255), 10.0f * s, ImDrawFlags_RoundCornersTop);
    dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + cw, y0 + ch), IM_COL32(255, 255, 255, 90), 10.0f * s, 0, 1.3f * s);

    // Header
    float hx = x0 + 14.0f * s;
    if (teamLogo.id != 0) {
        dl->AddImage((ImTextureID)(uintptr_t)teamLogo.id, ImVec2(hx, y0 + 9.0f * s), ImVec2(hx + 26.0f * s, y0 + 35.0f * s));
        hx += 34.0f * s;
    }
    dl->AddText(bold, 22.0f * s, ImVec2(std::floor((hx) + 0.5f), std::floor((y0 + 10.0f * s) + 0.5f)), IM_COL32(255, 255, 255, 255), "SUBS");

    // AUTO toggle pill
    const float ax1 = x0 + cw - 44.0f * s, ax0 = ax1 - 88.0f * s, ay0 = y0 + 10.0f * s, ay1 = ay0 + 26.0f * s;
    g_subMenu.autoX0 = ax0; g_subMenu.autoY0 = ay0; g_subMenu.autoX1 = ax1; g_subMenu.autoY1 = ay1;
    dl->AddRectFilled(ImVec2(ax0, ay0), ImVec2(ax1, ay1), g_subMenu.autoSubs ? IM_COL32(16, 185, 129, 255) : IM_COL32(58, 64, 78, 255), 13.0f * s);
    const char* autoTxt = g_subMenu.autoSubs ? "AUTO ON" : "AUTO OFF";
    const ImVec2 aTxtSz = bold->CalcTextSizeA(13.0f * s, FLT_MAX, 0.0f, autoTxt);
    dl->AddText(bold, 13.0f * s, ImVec2(std::floor((ax0 + (ax1 - ax0 - aTxtSz.x) * 0.5f) + 0.5f), std::floor((ay0 + (ay1 - ay0 - aTxtSz.y) * 0.5f) + 0.5f)), IM_COL32(255, 255, 255, 255), autoTxt);

    // Close X
    const float cx = x0 + cw - 22.0f * s, cy = y0 + 23.0f * s;
    g_subMenu.closeX0 = cx - 16.0f * s; g_subMenu.closeY0 = cy - 16.0f * s;
    g_subMenu.closeX1 = cx + 16.0f * s; g_subMenu.closeY1 = cy + 16.0f * s;
    dl->AddLine(ImVec2(cx - 5.5f * s, cy - 5.5f * s), ImVec2(cx + 5.5f * s, cy + 5.5f * s), IM_COL32(220, 226, 236, 255), 1.8f * s);
    dl->AddLine(ImVec2(cx + 5.5f * s, cy - 5.5f * s), ImVec2(cx - 5.5f * s, cy + 5.5f * s), IM_COL32(220, 226, 236, 255), 1.8f * s);

    // Column headers
    const float pad = 12.0f * s, gap = 10.0f * s;
    const float colW = (cw - pad * 2.0f - gap) * 0.5f;
    const float lx = x0 + pad, rx = lx + colW + gap;
    const float ly = y0 + 48.0f * s;
    dl->AddText(font, 12.5f * s, ImVec2(std::floor((lx + 4.0f * s) + 0.5f), std::floor((ly) + 0.5f)), IM_COL32(180, 190, 206, 255), "ON COURT (5)");
    char bHdr[24]; std::snprintf(bHdr, sizeof(bHdr), "BENCH (%d)", static_cast<int>(g_subMenu.bench.size()));
    dl->AddText(font, 12.5f * s, ImVec2(std::floor((rx + 4.0f * s) + 0.5f), std::floor((ly) + 0.5f)), IM_COL32(180, 190, 206, 255), bHdr);

    const float rowH = 44.0f * s, rowGap = 5.0f * s;
    float ry = ly + 18.0f * s;
    for (int i = 0; i < kSubMaxCourt; ++i) {
        g_subMenu.cRowX0[i] = lx; g_subMenu.cRowY0[i] = ry; g_subMenu.cRowX1[i] = lx + colW; g_subMenu.cRowY1[i] = ry + rowH;
        const bool isNewIn = (g_subMenu.highlightInPd && g_subMenu.court[i].pd == g_subMenu.highlightInPd && now < g_subMenu.highlightUntil);
        SubMenu_DrawRow(dl, font, bold, g_subMenu.court[i], lx, ry, colW, rowH, s, g_subMenu.selOut == i, true, false, isNewIn);
        ry += rowH + rowGap;
    }
    // Scrollable, scissor-clipped BENCH column (fixes dead touch + exposes all rotation players)
    const float benchTop = ly + 18.0f * s;
    const float benchH   = kSubMaxCourt * rowH + (kSubMaxCourt - 1) * rowGap;
    const float benchBot = benchTop + benchH;
    g_subMenu.benchClipX0 = rx;
    g_subMenu.benchClipY0 = benchTop;
    g_subMenu.benchClipX1 = rx + colW;
    g_subMenu.benchClipY1 = benchBot;

    const int benchN = static_cast<int>(g_subMenu.bench.size());
    g_subMenu.benchCount = benchN;
    const float totalBenchH = (benchN > 0)
        ? (benchN * rowH + (benchN - 1) * rowGap)
        : 0.0f;
    g_subMenu.benchMaxScroll = std::max(0.0f, totalBenchH - benchH);
    g_subMenu.benchScrollY   = std::clamp(g_subMenu.benchScrollY, 0.0f, g_subMenu.benchMaxScroll);

    const bool hasScroll = g_subMenu.benchMaxScroll > 1.0f;
    const float bRowW    = hasScroll ? (colW - 6.0f * s) : colW;

    dl->PushClipRect(ImVec2(rx, benchTop), ImVec2(rx + colW, benchBot), true);
    ry = benchTop - g_subMenu.benchScrollY;
    const int bTotal = static_cast<int>(g_subMenu.bench.size());
    g_subMenu.benchCount = bTotal;
    if (static_cast<int>(g_subMenu.bRowX0.size()) != bTotal) {
        g_subMenu.bRowX0.assign(bTotal, 0.0f);
        g_subMenu.bRowY0.assign(bTotal, 0.0f);
        g_subMenu.bRowX1.assign(bTotal, 0.0f);
        g_subMenu.bRowY1.assign(bTotal, 0.0f);
    }
    for (int i = 0; i < bTotal; ++i) {
        g_subMenu.bRowX0[i] = rx;
        g_subMenu.bRowY0[i] = std::max(ry, benchTop);
        g_subMenu.bRowX1[i] = rx + bRowW;
        g_subMenu.bRowY1[i] = std::min(ry + rowH, benchBot);
        if (ry + rowH >= benchTop && ry <= benchBot) {
            SubMenu_DrawRow(dl, font, bold, g_subMenu.bench[i], rx, ry, bRowW, rowH, s,
                            g_subMenu.selIn == i, false, true);
        }
        ry += rowH + rowGap;
    }
    dl->PopClipRect();

    if (hasScroll) {
        const float trackX = rx + colW - 3.5f * s;
        dl->AddRectFilled(ImVec2(trackX, benchTop), ImVec2(trackX + 3.0f * s, benchBot),
                          IM_COL32(255, 255, 255, 28), 1.5f * s);
        const float thumbH = std::max(24.0f * s, benchH * (benchH / totalBenchH));
        const float tFrac  = g_subMenu.benchScrollY / g_subMenu.benchMaxScroll;
        const float thumbY = benchTop + (benchH - thumbH) * tFrac;
        dl->AddRectFilled(ImVec2(trackX, thumbY), ImVec2(trackX + 3.0f * s, thumbY + thumbH),
                          IM_COL32(255, 255, 255, 130), 1.5f * s);
    }

    // Footer
    const float fy = y0 + ch - 42.0f * s;
    char status[64];
    if (now < g_subMenu.highlightUntil && g_subMenu.highlightName[0] && g_subMenu.selOut < 0 && g_subMenu.selIn < 0) {
        std::snprintf(status, sizeof(status), "LINEUP UPDATED • %s IN", g_subMenu.highlightName);
    } else if (g_subMenu.selOut >= 0 && g_subMenu.selIn >= 0 && g_subMenu.selIn < static_cast<int>(g_subMenu.bench.size())) {
        std::snprintf(status, sizeof(status), "#%d %s  ->  #%d %s",
                      g_subMenu.court[g_subMenu.selOut].jersey, g_subMenu.court[g_subMenu.selOut].lastName,
                      g_subMenu.bench[g_subMenu.selIn].jersey, g_subMenu.bench[g_subMenu.selIn].lastName);
    } else if (now < g_subMenu.statusUntil && g_subMenu.statusMsg[0]) {
        std::snprintf(status, sizeof(status), "%s", g_subMenu.statusMsg);
    } else if (g_subMenu.canSubNow) {
        std::snprintf(status, sizeof(status), "TAP OUT + IN  (LIVE SWAP)");
    } else {
        std::snprintf(status, sizeof(status), "TAP OUT + IN  (NEXT WHISTLE)");
    }
    const ImU32 statusCol = (now < g_subMenu.statusUntil && g_subMenu.selOut < 0 && g_subMenu.selIn < 0)
        ? IM_COL32(52, 211, 153, 255) : IM_COL32(215, 222, 232, 255);
    dl->AddText(font, 14.0f * s, ImVec2(std::floor((lx + 4.0f * s) + 0.5f), std::floor((fy + 8.0f * s) + 0.5f)), statusCol, status);

    g_subMenu.cfmX1 = x0 + cw - pad; g_subMenu.cfmX0 = g_subMenu.cfmX1 - 96.0f * s;
    g_subMenu.cfmY0 = fy; g_subMenu.cfmY1 = fy + 30.0f * s;
    g_subMenu.clrX1 = g_subMenu.cfmX0 - 8.0f * s; g_subMenu.clrX0 = g_subMenu.clrX1 - 68.0f * s;
    g_subMenu.clrY0 = fy; g_subMenu.clrY1 = fy + 30.0f * s;

    dl->AddRectFilled(ImVec2(g_subMenu.clrX0, fy), ImVec2(g_subMenu.clrX1, fy + 30.0f * s), IM_COL32(34, 39, 49, 255), 5.0f * s);
    const ImVec2 clrSz = font->CalcTextSizeA(13.5f * s, FLT_MAX, 0.0f, "CLEAR");
    dl->AddText(font, 13.5f * s, ImVec2(std::floor((g_subMenu.clrX0 + (68.0f * s - clrSz.x) * 0.5f) + 0.5f), std::floor((fy + (30.0f * s - clrSz.y) * 0.5f) + 0.5f)),
                IM_COL32(205, 212, 224, 255), "CLEAR");

    const bool ready = (g_subMenu.selOut >= 0 && g_subMenu.selIn >= 0);
    dl->AddRectFilled(ImVec2(g_subMenu.cfmX0, fy), ImVec2(g_subMenu.cfmX1, fy + 30.0f * s),
                      ready ? IM_COL32(224, 52, 62, 255) : IM_COL32(58, 64, 78, 255), 5.0f * s);
    const ImVec2 cfmSz = bold->CalcTextSizeA(13.5f * s, FLT_MAX, 0.0f, "CONFIRM");
    dl->AddText(bold, 13.5f * s, ImVec2(std::floor((g_subMenu.cfmX0 + (96.0f * s - cfmSz.x) * 0.5f) + 0.5f), std::floor((fy + (30.0f * s - cfmSz.y) * 0.5f) + 0.5f)),
                IM_COL32(255, 255, 255, ready ? 255 : 150), "CONFIRM");
}