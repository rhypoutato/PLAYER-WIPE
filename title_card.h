#pragma once
// Unified 1:1 Broadcast Pre-Game Rig (matching 1000030094.png)
// Replaces BOTH the old VS Title Card and old Player Matchup card with a single
// curved lower-third gunmetal broadcast deck featuring dynamic team colors, 3D logos,
// 90 deg CCW team codes, 0 - 0 tabs, center 2k27.png module, arena sub-plate,
// angled mechanical struts, speaker pods, recessed center hub, and atmospheric blend.
#include "halftime_report.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>

extern ImFont* g_sbMontFont;

static constexpr double kTitleCardSec = 0.0;  // old player-match card removed
static constexpr double kTipOffBarSec = 8.5;  // unified broadcast rig hold over arena/jumbotron shot

// Kept strictly as minimal stubs so external references compile cleanly with zero render cost.
struct TitleCardState {
    bool       active   = false;
    bool       hold     = false;
    bool       finished = false;
    double     start    = 0.0;
    LineupData lineupData{};
};
inline TitleCardState g_title = {};
inline void TitleCard_Trigger(const LineupData&, bool) { g_title.active = false; g_title.finished = true; }
inline void TitleCard_Dismiss() { g_title.active = false; g_title.finished = false; }
inline void TitleCard_Draw() {}

namespace title_detail {

inline ImU32 WithA(ImU32 col, float a) {
    const int ai = std::clamp(static_cast<int>(((col >> IM_COL32_A_SHIFT) & 0xFF) * a), 0, 255);
    return (col & 0x00FFFFFFu) | (static_cast<ImU32>(ai) << IM_COL32_A_SHIFT);
}

inline ImU32 ScaleRgb(ImU32 col, float k) {
    const int r = std::clamp(static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * k), 0, 255);
    const int g = std::clamp(static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * k), 0, 255);
    const int b = std::clamp(static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * k), 0, 255);
    return IM_COL32(r, g, b, (col >> IM_COL32_A_SHIFT) & 0xFF);
}

inline ImU32 MixRgb(ImU32 a, ImU32 b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float r  = ((a >> IM_COL32_R_SHIFT) & 0xFF) * (1.0f - t) + ((b >> IM_COL32_R_SHIFT) & 0xFF) * t;
    const float g  = ((a >> IM_COL32_G_SHIFT) & 0xFF) * (1.0f - t) + ((b >> IM_COL32_G_SHIFT) & 0xFF) * t;
    const float bl = ((a >> IM_COL32_B_SHIFT) & 0xFF) * (1.0f - t) + ((b >> IM_COL32_B_SHIFT) & 0xFF) * t;
    return IM_COL32(static_cast<int>(r), static_cast<int>(g), static_cast<int>(bl), 255);
}

inline const char* LookupArena(const char* teamName, const char* logoKey) {
    struct Entry { const char* key; const char* arena; };
    static const Entry kArenas[] = {
        {"hawks",        "STATE FARM ARENA - ATLANTA, GA"},
        {"celtics",      "TD GARDEN - BOSTON, MA"},
        {"nets",         "BARCLAYS CENTER - BROOKLYN, NY"},
        {"hornets",      "SPECTRUM CENTER - CHARLOTTE, NC"},
        {"bulls",        "UNITED CENTER - CHICAGO, IL"},
        {"cavaliers",    "ROCKET ARENA - CLEVELAND, OH"},
        {"cavs",         "ROCKET ARENA - CLEVELAND, OH"},
        {"mavericks",    "AMERICAN AIRLINES CENTER - DALLAS, TX"},
        {"nuggets",      "BALL ARENA - DENVER, CO"},
        {"pistons",      "LITTLE CAESARS ARENA - DETROIT, MI"},
        {"warriors",     "CHASE CENTER - SAN FRANCISCO, CA"},
        {"rockets",      "TOYOTA CENTER - HOUSTON, TX"},
        {"pacers",       "GAINBRIDGE FIELDHOUSE - INDIANAPOLIS, IN"},
        {"clippers",     "INTUIT DOME - INGLEWOOD, CA"},
        {"lakers",       "CRYPTO.COM ARENA - LOS ANGELES, CA"},
        {"grizzlies",    "FEDEXFORUM - MEMPHIS, TN"},
        {"heat",         "KASEYA CENTER - MIAMI, FL"},
        {"bucks",        "FISERV FORUM - MILWAUKEE, WI"},
        {"timberwolves", "TARGET CENTER - MINNEAPOLIS, MN"},
        {"pelicans",     "SMOOTHIE KING CENTER - NEW ORLEANS, LA"},
        {"knicks",       "MADISON SQUARE GARDEN - NEW YORK, NY"},
        {"thunder",      "PAYCOM CENTER - OKLAHOMA CITY, OK"},
        {"magic",        "KIA CENTER - ORLANDO, FL"},
        {"76ers",        "WELLS FARGO CENTER - PHILADELPHIA, PA"},
        {"sixers",       "WELLS FARGO CENTER - PHILADELPHIA, PA"},
        {"suns",         "FOOTPRINT CENTER - PHOENIX, AZ"},
        {"blazers",      "MODA CENTER - PORTLAND, OR"},
        {"kings",        "GOLDEN 1 CENTER - SACRAMENTO, CA"},
        {"spurs",        "FROST BANK CENTER - SAN ANTONIO, TX"},
        {"raptors",      "SCOTIABANK ARENA - TORONTO, ON"},
        {"jazz",         "DELTA CENTER - SALT LAKE CITY, UT"},
        {"wizards",      "CAPITAL ONE ARENA - WASHINGTON, DC"},
    };
    auto match = [&](const char* src) -> const char* {
        if (!src || !src[0]) return nullptr;
        char lo[48];
        size_t n = 0;
        for (; src[n] && n + 1 < sizeof(lo); ++n)
            lo[n] = static_cast<char>(std::tolower(static_cast<unsigned char>(src[n])));
        lo[n] = '\0';
        for (const auto& e : kArenas) {
            if (std::strstr(lo, e.key)) return e.arena;
        }
        return nullptr;
    };
    const char* hit = match(teamName);
    if (!hit) hit = match(logoKey);
    return hit ? hit : "TONIGHT'S MATCHUP";
}

inline ImU32 TeamPrimaryColor(const LineupTeam& tm, bool isAway) {
    ImU32 hit = report_detail::LookupTeamMainColor(tm.logoKey, tm.teamName);
    if (hit != 0) return hit;
    if (tm.primary != 0 && ((tm.primary >> IM_COL32_A_SHIFT) & 0xFF) > 0)
        return tm.primary | IM_COL32(0, 0, 0, 255);
    return isAway ? IM_COL32(245, 189, 51, 255) : IM_COL32(0, 136, 216, 255);
}

inline ImVec2 QuadBezier(const ImVec2& p0, const ImVec2& p1, const ImVec2& p2, float t) {
    const float mt = 1.0f - t;
    return ImVec2(
        mt * mt * p0.x + 2.0f * mt * t * p1.x + t * t * p2.x,
        mt * mt * p0.y + 2.0f * mt * t * p1.y + t * t * p2.y
    );
}

inline void DrawCentered(ImDrawList* dl, ImFont* f, float cx, float cy, float fsz, ImU32 col, const char* txt) {
    const ImVec2 ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt);
    dl->AddText(f, fsz, ImVec2(cx - ts.x * 0.5f, cy - ts.y * 0.5f), col, txt);
}

inline void DrawFitCentered(ImDrawList* dl, ImFont* f, float cx, float cy, float fsz, float maxW, ImU32 col, const char* txt) {
    ImVec2 ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt);
    if (ts.x > maxW && ts.x > 1.0f) { fsz *= (maxW / ts.x); ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt); }
    dl->AddText(f, fsz, ImVec2(cx - ts.x * 0.5f, cy - ts.y * 0.5f), col, txt);
}

// Native ImGui 90 deg CCW (bottom-to-top) rotated text using atlas glyph quads
inline void AddTextRotatedCCW(ImDrawList* dl, ImFont* f, float fsz, float cx, float cy,
                              float maxLen, ImU32 col, const char* txt, float alpha) {
    if (!dl || !f || !txt || !txt[0] || !f->ContainerAtlas) return;
    const float scaleBase = fsz / f->FontSize;
    float totalAdv = 0.0f;
    for (const char* p = txt; *p; ++p) {
        const ImFontGlyph* g = f->FindGlyph(static_cast<ImWchar>(static_cast<unsigned char>(*p)));
        if (g) totalAdv += g->AdvanceX * scaleBase;
    }
    float scale = scaleBase;
    if (totalAdv > maxLen && totalAdv > 1.0f) {
        scale *= (maxLen / totalAdv);
        totalAdv = maxLen;
    }
    const float halfH = (f->Ascent - f->Descent) * scale * 0.5f;
    const ImTextureID texId = f->ContainerAtlas->TexID;

    auto emit = [&](float ox, float oy, ImU32 c) {
        float pen = 0.0f;
        const float startY = cy + totalAdv * 0.5f + oy;
        const float baseX  = cx - halfH + ox;
        for (const char* p = txt; *p; ++p) {
            const ImFontGlyph* g = f->FindGlyph(static_cast<ImWchar>(static_cast<unsigned char>(*p)));
            if (!g) continue;
            if (g->Visible) {
                const float gx0 = g->X0 * scale;
                const float gx1 = g->X1 * scale;
                const float gy0 = g->Y0 * scale;
                const float gy1 = g->Y1 * scale;
                // 90 deg CCW rotation: (u, v) -> (v, -u)
                const ImVec2 pTL(baseX + gy0, startY - (pen + gx0));
                const ImVec2 pTR(baseX + gy0, startY - (pen + gx1));
                const ImVec2 pBR(baseX + gy1, startY - (pen + gx1));
                const ImVec2 pBL(baseX + gy1, startY - (pen + gx0));
                dl->AddImageQuad(texId, pTL, pTR, pBR, pBL,
                                 ImVec2(g->U0, g->V0), ImVec2(g->U1, g->V0),
                                 ImVec2(g->U1, g->V1), ImVec2(g->U0, g->V1), c);
            }
            pen += g->AdvanceX * scale;
        }
    };

    emit(2.0f, 2.0f, WithA(IM_COL32(0, 0, 0, 145), alpha));
    emit(0.0f, 0.0f, WithA(col, alpha));
}

inline void DrawShadowedTexture(ImDrawList* dl, const CachedTexture& tex, float cx, float cy,
                                float maxW, float maxH, float alpha, float shdOx, float shdOy) {
    if (!dl || tex.id == 0 || tex.w <= 0 || tex.h <= 0) return;
    const float ar = static_cast<float>(tex.w) / static_cast<float>(tex.h);
    float dw = maxW, dh = dw / ar;
    if (dh > maxH) { dh = maxH; dw = dh * ar; }
    const ImVec2 p0(cx - dw * 0.5f, cy - dh * 0.5f);
    const ImVec2 p1(cx + dw * 0.5f, cy + dh * 0.5f);
    const ImTextureID tid = static_cast<ImTextureID>(static_cast<uintptr_t>(tex.id));
    dl->AddImage(tid, ImVec2(p0.x + shdOx, p0.y + shdOy), ImVec2(p1.x + shdOx, p1.y + shdOy),
                 ImVec2(0, 0), ImVec2(1, 1), WithA(IM_COL32(0, 0, 0, 155), alpha));
    dl->AddImage(tid, p0, p1, ImVec2(0, 0), ImVec2(1, 1), WithA(IM_COL32(255, 255, 255, 255), alpha));
}

inline void DrawBevelQuad(ImDrawList* dl, const ImVec2 pts[4], float thick, ImU32 outerCol, ImU32 innerCol) {
    dl->AddPolyline(pts, 4, outerCol, ImDrawFlags_Closed, thick);
    dl->AddPolyline(pts, 4, innerCol, ImDrawFlags_Closed, std::max(1.0f, thick * 0.42f));
}

inline void DrawQuadFilledGradientH(ImDrawList* dl, const ImVec2& tl, const ImVec2& tr,
                                    const ImVec2& br, const ImVec2& bl,
                                    ImU32 cL, ImU32 cR, int slices = 16) {
    for (int i = 0; i < slices; ++i) {
        const float t0 = static_cast<float>(i) / slices;
        const float t1 = static_cast<float>(i + 1) / slices;
        const ImVec2 p0(tl.x + (tr.x - tl.x) * t0, tl.y + (tr.y - tl.y) * t0);
        const ImVec2 p1(tl.x + (tr.x - tl.x) * t1, tl.y + (tr.y - tl.y) * t1);
        const ImVec2 p2(bl.x + (br.x - bl.x) * t1, bl.y + (br.y - bl.y) * t1);
        const ImVec2 p3(bl.x + (br.x - bl.x) * t0, bl.y + (br.y - bl.y) * t0);
        const ImU32 col = MixRgb(cL, cR, (t0 + t1) * 0.5f);
        const ImU32 a = (cL & 0xFF000000u);
        dl->AddQuadFilled(p0, p1, p2, p3, (col & 0x00FFFFFFu) | a);
    }
}

inline void DrawWingStripes(ImDrawList* dl, const ImVec2& tl, const ImVec2& tr,
                            const ImVec2& br, const ImVec2& bl, float alpha) {
    const int N = 7;
    for (int i = 0; i < N; ++i) {
        const float t0 = (i * 2.0f) / (N * 2.0f);
        const float t1 = std::min(1.0f, t0 + 0.085f);
        const float b0 = std::max(0.0f, t0 - 0.14f);
        const float b1 = std::max(0.0f, t1 - 0.14f);
        const ImVec2 p0(tl.x + (tr.x - tl.x) * t0, tl.y + (tr.y - tl.y) * t0);
        const ImVec2 p1(tl.x + (tr.x - tl.x) * t1, tl.y + (tr.y - tl.y) * t1);
        const ImVec2 p2(bl.x + (br.x - bl.x) * b1, bl.y + (br.y - bl.y) * b1);
        const ImVec2 p3(bl.x + (br.x - bl.x) * b0, bl.y + (br.y - bl.y) * b0);
        dl->AddQuadFilled(p0, p1, p2, p3, WithA(IM_COL32(255, 255, 255, 20), alpha));
    }
}

inline void DrawEllipseOutline(ImDrawList* dl, const ImVec2& c, float rx, float ry,
                               ImU32 col, float thick, int segs = 48) {
    dl->PathClear();
    for (int i = 0; i < segs; ++i) {
        const float a = (i * 2.0f * 3.14159265f) / segs;
        dl->PathLineTo(ImVec2(c.x + std::cos(a) * rx, c.y + std::sin(a) * ry));
    }
    dl->PathStroke(col, ImDrawFlags_Closed, thick);
}

inline void DrawEllipseFilled(ImDrawList* dl, const ImVec2& c, float rx, float ry,
                              ImU32 col, int segs = 48) {
    dl->PathClear();
    for (int i = 0; i < segs; ++i) {
        const float a = (i * 2.0f * 3.14159265f) / segs;
        dl->PathLineTo(ImVec2(c.x + std::cos(a) * rx, c.y + std::sin(a) * ry));
    }
    dl->PathFillConvex(col);
}

inline void DrawArc(ImDrawList* dl, const ImVec2& c, float rx, float ry,
                    float a0Deg, float a1Deg, ImU32 col, float thick, int segs = 32) {
    dl->PathClear();
    for (int i = 0; i <= segs; ++i) {
        const float t = static_cast<float>(i) / segs;
        const float rad = (a0Deg + (a1Deg - a0Deg) * t) * 3.14159265f / 180.0f;
        dl->PathLineTo(ImVec2(c.x + std::cos(rad) * rx, c.y + std::sin(rad) * ry));
    }
    dl->PathStroke(col, 0, thick);
}

} // namespace title_detail

// Dynamic matchup configuration exposed cleanly for runtime updates
struct BroadcastRigConfig {
    char  awayCode[8]    = "";
    char  homeCode[8]    = "";
    char  awayRecord[24] = "0 - 0";
    char  homeRecord[24] = "0 - 0";
    char  arenaName[96]  = "";
    ImU32 awayC1         = 0;
    ImU32 awayC2         = 0;
    ImU32 homeC1         = 0;
    ImU32 homeC2         = 0;
};

struct TipOffBarState {
    bool               active   = false;
    bool               finished = false;
    double             start    = 0.0;
    char               arenaCache[96] = "";
    LineupData         data{};
    BroadcastRigConfig cfg{};
};

struct TipOffTexCache {
    bool          loaded = false;
    CachedTexture awayLogo{};
    CachedTexture homeLogo{};
    CachedTexture center2k27{};
};

inline TipOffBarState g_tipoff    = {};
inline TipOffTexCache g_tipoffTex = {};

inline void TipOff_Dismiss() {
    g_tipoff.active   = false;
    g_tipoff.finished = false;
}

inline void TipOff_SetRecords(const char* awayRec, const char* homeRec) {
    if (awayRec && awayRec[0]) std::snprintf(g_tipoff.cfg.awayRecord, sizeof(g_tipoff.cfg.awayRecord), "%s", awayRec);
    if (homeRec && homeRec[0]) std::snprintf(g_tipoff.cfg.homeRecord, sizeof(g_tipoff.cfg.homeRecord), "%s", homeRec);
}

inline void TipOff_SetArena(const char* arena) {
    if (arena && arena[0]) {
        std::snprintf(g_tipoff.cfg.arenaName, sizeof(g_tipoff.cfg.arenaName), "%s", arena);
        std::snprintf(g_tipoff.arenaCache, sizeof(g_tipoff.arenaCache), "%s", arena);
    }
}

inline void TipOff_Trigger(const LineupData& data) {
    TitleCard_Dismiss();
    Lineup_Dismiss();
    g_tipoffTex       = {};
    g_tipoff.data     = data;
    g_tipoff.start    = ImGui::GetTime();
    g_tipoff.active   = true;
    g_tipoff.finished = false;

    // Populate dynamic matchup slots cleanly
    report_detail::MakeAbbrev(data.away.teamName, data.away.logoKey,
                              g_tipoff.cfg.awayCode, sizeof(g_tipoff.cfg.awayCode));
    report_detail::MakeAbbrev(data.home.teamName, data.home.logoKey,
                              g_tipoff.cfg.homeCode, sizeof(g_tipoff.cfg.homeCode));
    if (!g_tipoff.cfg.awayRecord[0]) std::snprintf(g_tipoff.cfg.awayRecord, sizeof(g_tipoff.cfg.awayRecord), "0 - 0");
    if (!g_tipoff.cfg.homeRecord[0]) std::snprintf(g_tipoff.cfg.homeRecord, sizeof(g_tipoff.cfg.homeRecord), "0 - 0");

    const char* arenaFull = title_detail::LookupArena(data.home.teamName, data.home.logoKey);
    std::snprintf(g_tipoff.arenaCache, sizeof(g_tipoff.arenaCache), "%s",
                  (arenaFull && arenaFull[0]) ? arenaFull : "NBA ARENA");
    if (char* dash = std::strstr(g_tipoff.arenaCache, " - ")) *dash = '\0';
    for (int i = 0; g_tipoff.arenaCache[i]; ++i)
        g_tipoff.arenaCache[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(g_tipoff.arenaCache[i])));
    std::snprintf(g_tipoff.cfg.arenaName, sizeof(g_tipoff.cfg.arenaName), "%s", g_tipoff.arenaCache);

    g_tipoff.cfg.awayC1 = title_detail::TeamPrimaryColor(data.away, true);
    g_tipoff.cfg.awayC2 = title_detail::ScaleRgb(g_tipoff.cfg.awayC1, 0.72f);
    g_tipoff.cfg.homeC1 = title_detail::TeamPrimaryColor(data.home, false);
    g_tipoff.cfg.homeC2 = title_detail::ScaleRgb(g_tipoff.cfg.homeC1, 0.66f);
}

inline void TipOff_Draw() {
    if (!g_tipoff.active) return;
    const double elapsed = ImGui::GetTime() - g_tipoff.start;
    if (elapsed < 0.0) return;
    if (elapsed >= kTipOffBarSec) {
        g_tipoff.active   = false;
        g_tipoff.finished = true;
        return;
    }

    const float inT   = std::clamp(static_cast<float>(elapsed / 0.48), 0.0f, 1.0f);
    const float outT  = std::clamp(static_cast<float>((kTipOffBarSec - elapsed) / 0.42), 0.0f, 1.0f);
    const float eIn   = wipe_detail::EaseOutCubic(inT);
    const float eOut  = (outT < 1.0f) ? (1.0f - wipe_detail::EaseInCubic(1.0f - outT)) : 1.0f;
    const float alpha = std::max(0.0f, std::min(eIn, eOut));

    if (!g_tipoffTex.loaded) {
        g_tipoffTex.loaded       = true;
        g_tipoffTex.awayLogo     = Wipe_LoadTeamLogo3D(g_tipoff.data.away.logoKey, g_tipoff.data.away.teamName);
        g_tipoffTex.homeLogo     = Wipe_LoadTeamLogo3D(g_tipoff.data.home.logoKey, g_tipoff.data.home.teamName);
        g_tipoffTex.center2k27   = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "2k27", "rig_2k27");
        if (g_tipoffTex.center2k27.id == 0)
            g_tipoffTex.center2k27 = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba2k27", "rig_2k27");
    }

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    const float W = sz.x, H = sz.y;
    const float u = std::clamp(H / 720.0f, 0.55f, 2.0f);
    const float slideY = (1.0f - eIn) * (H * 0.24f) + (1.0f - eOut) * (H * 0.16f);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* fMont = g_sbMontFont ? g_sbMontFont : ImGui::GetFont();
    ImFont* fItal = g_wipeNameFont ? g_wipeNameFont : fMont;

    auto P = [&](float nx, float ny) -> ImVec2 { return ImVec2(nx * W, ny * H + slideY); };
    auto A = [&](ImU32 col) -> ImU32 { return title_detail::WithA(col, alpha); };

    // -----------------------------------------------------------------------
    // 0. Atmospheric lower vignette & edge blending over arena / jumbotron
    // -----------------------------------------------------------------------
    dl->AddRectFilledMultiColor(
        ImVec2(0.0f, H * 0.44f), ImVec2(W, H * 0.72f),
        A(IM_COL32(4, 6, 10, 0)),   A(IM_COL32(4, 6, 10, 0)),
        A(IM_COL32(4, 6, 10, 128)), A(IM_COL32(4, 6, 10, 128))
    );
    dl->AddRectFilledMultiColor(
        ImVec2(0.0f, H * 0.72f), ImVec2(W, H),
        A(IM_COL32(4, 6, 10, 128)), A(IM_COL32(4, 6, 10, 128)),
        A(IM_COL32(4, 5, 8, 240)),  A(IM_COL32(4, 5, 8, 240))
    );
    // Soft side edge feathers
    dl->AddRectFilledMultiColor(
        ImVec2(0.0f, H * 0.56f), ImVec2(W * 0.16f, H),
        A(IM_COL32(4, 5, 8, 120)), A(IM_COL32(4, 5, 8, 0)),
        A(IM_COL32(4, 5, 8, 0)),   A(IM_COL32(4, 5, 8, 160))
    );
    dl->AddRectFilledMultiColor(
        ImVec2(W * 0.84f, H * 0.56f), ImVec2(W, H),
        A(IM_COL32(4, 5, 8, 0)),   A(IM_COL32(4, 5, 8, 120)),
        A(IM_COL32(4, 5, 8, 160)), A(IM_COL32(4, 5, 8, 0))
    );

    // -----------------------------------------------------------------------
    // 1. Curved gunmetal outer deck silhouette & glossy top chrome rail
    // -----------------------------------------------------------------------
    static constexpr int kLA = 12, kMA = 18, kRA = 12;
    ImVec2 railPts[kLA + kMA + kRA + 1];
    int nRail = 0;
    for (int i = 0; i <= kLA; ++i)
        railPts[nRail++] = title_detail::QuadBezier(P(0.082f, 0.710f), P(0.132f, 0.578f), P(0.268f, 0.572f), static_cast<float>(i) / kLA);
    for (int i = 1; i <= kMA; ++i)
        railPts[nRail++] = title_detail::QuadBezier(P(0.268f, 0.572f), P(0.500f, 0.618f), P(0.732f, 0.572f), static_cast<float>(i) / kMA);
    for (int i = 1; i <= kRA; ++i)
        railPts[nRail++] = title_detail::QuadBezier(P(0.732f, 0.572f), P(0.868f, 0.578f), P(0.918f, 0.710f), static_cast<float>(i) / kRA);

    // Fill curved deck body cleanly using vertical strips anchored to bottom
    for (int i = 0; i < nRail - 1; ++i) {
        dl->AddQuadFilled(
            railPts[i], railPts[i + 1],
            ImVec2(railPts[i + 1].x, H + slideY), ImVec2(railPts[i].x, H + slideY),
            A(IM_COL32(28, 32, 38, 248))
        );
    }
    // Lower skirt fill spanning full screen width
    dl->AddQuadFilled(P(0.00f, 0.890f), P(0.082f, 0.710f), P(0.082f, 1.00f), P(0.00f, 1.00f), A(IM_COL32(18, 21, 26, 250)));
    dl->AddQuadFilled(P(0.918f, 0.710f), P(1.00f, 0.890f), P(1.00f, 1.00f), P(0.918f, 1.00f), A(IM_COL32(18, 21, 26, 250)));

    // Deck vertical gunmetal shading
    dl->AddRectFilledMultiColor(
        ImVec2(0.0f, H * 0.62f + slideY), ImVec2(W, H + slideY),
        A(IM_COL32(72, 78, 88, 90)), A(IM_COL32(72, 78, 88, 90)),
        A(IM_COL32(8, 10, 14, 215)), A(IM_COL32(8, 10, 14, 215))
    );

    // Etched half-court arcs & perspective panel grooves on lower apron
    title_detail::DrawArc(dl, P(0.500f, 1.050f), W * 0.21f, H * 0.19f, 192.0f, 348.0f, A(IM_COL32(210, 220, 232, 62)), 1.6f * u);
    title_detail::DrawArc(dl, P(0.500f, 1.040f), W * 0.14f, H * 0.14f, 190.0f, 350.0f, A(IM_COL32(210, 220, 232, 42)), 1.2f * u);
    dl->AddLine(P(0.145f, 0.665f), P(0.045f, 0.985f), A(IM_COL32(255, 255, 255, 34)), 1.4f * u);
    dl->AddLine(P(0.855f, 0.665f), P(0.955f, 0.985f), A(IM_COL32(255, 255, 255, 34)), 1.4f * u);

    // Glossy 3-layer curved top chrome rail
    dl->AddPolyline(railPts, nRail, A(IM_COL32(10, 12, 16, 255)), 0, 13.0f * u);
    dl->AddPolyline(railPts, nRail, A(IM_COL32(80, 88, 100, 255)), 0, 8.0f * u);
    dl->AddPolyline(railPts, nRail, A(IM_COL32(218, 226, 238, 225)), 0, 2.5f * u);

    // -----------------------------------------------------------------------
    // 2. Lower speaker/pod housings & center recessed hub medallion
    // -----------------------------------------------------------------------
    for (int side = -1; side <= 1; side += 2) {
        const ImVec2 pc = P(side < 0 ? 0.102f : 0.898f, 0.982f);
        title_detail::DrawEllipseFilled(dl, pc, W * 0.122f, H * 0.098f, A(IM_COL32(18, 21, 26, 255)));
        title_detail::DrawEllipseOutline(dl, pc, W * 0.118f, H * 0.094f, A(IM_COL32(165, 174, 188, 118)), 1.6f * u);
        const ImVec2 b0 = P(side < 0 ? 0.015f : 0.815f, 0.905f);
        const ImVec2 b1 = P(side < 0 ? 0.185f : 0.985f, 0.975f);
        dl->AddRectFilled(b0, b1, A(IM_COL32(24, 27, 33, 255)), 7.0f * u);
        dl->AddRect(b0, b1, A(IM_COL32(115, 125, 140, 115)), 7.0f * u, 0, 1.2f * u);
        dl->AddLine(ImVec2(b0.x + 8.0f * u, b0.y + 2.0f * u), ImVec2(b1.x - 8.0f * u, b0.y + 2.0f * u),
                    A(IM_COL32(224, 232, 244, 150)), 1.5f * u);
    }

    const ImVec2 hc = P(0.500f, 0.955f);
    title_detail::DrawEllipseFilled(dl, hc, W * 0.060f, H * 0.041f, A(IM_COL32(8, 10, 13, 255)));
    title_detail::DrawEllipseOutline(dl, hc, W * 0.060f, H * 0.041f, A(IM_COL32(175, 184, 198, 170)), 2.0f * u);
    title_detail::DrawEllipseFilled(dl, hc, W * 0.055f, H * 0.036f, A(IM_COL32(26, 30, 36, 255)));
    title_detail::DrawEllipseOutline(dl, hc, W * 0.055f, H * 0.036f, A(IM_COL32(95, 104, 118, 210)), 1.4f * u);
    title_detail::DrawEllipseFilled(dl, hc, W * 0.040f, H * 0.026f, A(IM_COL32(16, 18, 22, 255)));
    title_detail::DrawEllipseOutline(dl, hc, W * 0.040f, H * 0.026f, A(IM_COL32(215, 224, 236, 98)), 1.1f * u);
    dl->AddLine(ImVec2(hc.x, hc.y - H * 0.024f), ImVec2(hc.x, hc.y + H * 0.024f),
                A(IM_COL32(124, 132, 144, 145)), 1.4f * u);

    // -----------------------------------------------------------------------
    // 3. Left & Right angled team wing panels (gradient, stripes, 0-0, CCW code)
    // -----------------------------------------------------------------------
    const ImVec2 aPts[4] = { P(0.148f, 0.602f), P(0.398f, 0.654f), P(0.398f, 0.896f), P(0.162f, 0.868f) };
    const ImVec2 hPts[4] = { P(0.602f, 0.654f), P(0.852f, 0.602f), P(0.838f, 0.868f), P(0.602f, 0.896f) };

    auto drawWing = [&](bool isAway, const ImVec2 pts[4], ImU32 c1, ImU32 c2, const char* code, const char* rec) {
        // Wing drop shadow
        const ImVec2 shd[4] = {
            ImVec2(pts[0].x, pts[0].y + 6.0f * u), ImVec2(pts[1].x, pts[1].y + 6.0f * u),
            ImVec2(pts[2].x, pts[2].y + 6.0f * u), ImVec2(pts[3].x, pts[3].y + 6.0f * u)
        };
        dl->AddQuadFilled(shd[0], shd[1], shd[2], shd[3], A(IM_COL32(0, 0, 0, 155)));

        // Team-color gradient fill + diagonal broadcast stripes
        title_detail::DrawQuadFilledGradientH(dl, pts[0], pts[1], pts[2], pts[3],
                                              A(isAway ? c1 : c2), A(isAway ? c2 : c1), 16);
        title_detail::DrawWingStripes(dl, pts[0], pts[1], pts[2], pts[3], alpha);

        // Crisp beveled white frame
        title_detail::DrawBevelQuad(dl, pts, 3.8f * u, A(IM_COL32(246, 248, 252, 255)), A(IM_COL32(188, 196, 208, 220)));

        // Top white "0 - 0" record tab
        if (rec && rec[0]) {
            ImVec2 tab[4];
            ImVec2 tc;
            if (isAway) {
                tab[0] = P(0.155f, 0.604f); tab[1] = P(0.276f, 0.629f);
                tab[2] = P(0.276f, 0.668f); tab[3] = P(0.155f, 0.646f);
                tc = P(0.215f, 0.637f);
            } else {
                tab[0] = P(0.724f, 0.629f); tab[1] = P(0.845f, 0.604f);
                tab[2] = P(0.845f, 0.646f); tab[3] = P(0.724f, 0.668f);
                tc = P(0.785f, 0.637f);
            }
            dl->AddQuadFilled(tab[0], tab[1], tab[2], tab[3], A(IM_COL32(248, 250, 254, 255)));
            dl->AddPolyline(tab, 4, A(IM_COL32(255, 255, 255, 255)), ImDrawFlags_Closed, 1.4f * u);
            title_detail::DrawFitCentered(dl, fMont, tc.x, tc.y, 16.0f * u, W * 0.10f, A(IM_COL32(18, 22, 28, 255)), rec);
        }

        // Vertical 90 deg CCW team abbreviation along inner seam
        const ImVec2 vc = isAway ? P(0.365f, 0.774f) : P(0.635f, 0.774f);
        title_detail::AddTextRotatedCCW(dl, fMont, 54.0f * u, vc.x, vc.y, H * 0.205f, IM_COL32(250, 252, 255, 255), code, alpha);
    };

    drawWing(true,  aPts, g_tipoff.cfg.awayC1, g_tipoff.cfg.awayC2, g_tipoff.cfg.awayCode, g_tipoff.cfg.awayRecord);
    drawWing(false, hPts, g_tipoff.cfg.homeC1, g_tipoff.cfg.homeC2, g_tipoff.cfg.homeCode, g_tipoff.cfg.homeRecord);

    // -----------------------------------------------------------------------
    // 4. Center recessed 2K / 2k27.png module + white arena sub-plate
    // -----------------------------------------------------------------------
    const ImVec2 cPts[4] = { P(0.405f, 0.654f), P(0.595f, 0.654f), P(0.595f, 0.904f), P(0.405f, 0.904f) };
    dl->AddRectFilledMultiColor(
        cPts[0], cPts[2],
        A(IM_COL32(50, 44, 44, 255)), A(IM_COL32(50, 44, 44, 255)),
        A(IM_COL32(16, 15, 18, 255)), A(IM_COL32(16, 15, 18, 255))
    );
    // Subtle upper-glass reflection slash
    dl->AddQuadFilled(P(0.405f, 0.654f), P(0.595f, 0.654f), P(0.595f, 0.728f), P(0.405f, 0.764f),
                      A(IM_COL32(255, 255, 255, 22)));
    title_detail::DrawBevelQuad(dl, cPts, 4.8f * u, A(IM_COL32(246, 248, 252, 255)), A(IM_COL32(182, 190, 204, 235)));
    dl->AddRect(P(0.412f, 0.662f), P(0.588f, 0.866f), A(IM_COL32(18, 20, 24, 225)), 0.0f, 0, 1.4f * u);

    // Animated low-alpha diagonal sheen sweep across center monitor during hold
    const float sheenPhase = static_cast<float>(std::fmod(elapsed * 0.42, 1.8));
    if (sheenPhase < 1.0f) {
        const float sx = 0.36f + sheenPhase * 0.30f;
        dl->PushClipRect(P(0.412f, 0.662f), P(0.588f, 0.866f), true);
        dl->AddQuadFilled(P(sx, 0.654f), P(sx + 0.036f, 0.654f), P(sx - 0.024f, 0.870f), P(sx - 0.060f, 0.870f),
                          A(IM_COL32(255, 255, 255, 26)));
        dl->PopClipRect();
    }

    // Center logo: 2k27.png from /sdcard/PatatasPortraits/logos/2k27.png (fallback heavy italic "2K")
    const ImVec2 cc = P(0.500f, 0.764f);
    if (g_tipoffTex.center2k27.id != 0) {
        title_detail::DrawShadowedTexture(dl, g_tipoffTex.center2k27, cc.x, cc.y, W * 0.148f, H * 0.132f, alpha, 0.0f, 3.0f * u);
    } else {
        title_detail::DrawCentered(dl, fItal, cc.x + 3.0f * u, cc.y + 4.0f * u, 88.0f * u, A(IM_COL32(0, 0, 0, 175)), "2K");
        title_detail::DrawCentered(dl, fItal, cc.x, cc.y, 88.0f * u, A(IM_COL32(248, 250, 253, 255)), "2K");
    }

    // Notched white arena sub-plate ("PAYCOM CENTER" / live venue)
    const ImVec2 subPts[6] = {
        P(0.415f, 0.868f), P(0.585f, 0.868f), P(0.585f, 0.902f),
        P(0.562f, 0.916f), P(0.438f, 0.916f), P(0.415f, 0.902f)
    };
    dl->AddConvexPolyFilled(subPts, 6, A(IM_COL32(242, 245, 250, 255)));
    dl->AddPolyline(subPts, 6, A(IM_COL32(255, 255, 255, 255)), ImDrawFlags_Closed, 1.3f * u);
    title_detail::DrawFitCentered(dl, fMont, W * 0.500f, H * 0.892f + slideY, 13.5f * u, W * 0.145f,
                                  A(IM_COL32(20, 24, 30, 255)), g_tipoff.cfg.arenaName);

    // -----------------------------------------------------------------------
    // 5. Oversized 3D team logos breaking outer borders with drop shadows
    // -----------------------------------------------------------------------
    const ImVec2 al = P(0.236f, 0.788f);
    const ImVec2 hl = P(0.764f, 0.788f);
    title_detail::DrawShadowedTexture(dl, g_tipoffTex.awayLogo, al.x, al.y, W * 0.195f, H * 0.220f, alpha,  3.0f * u, 6.0f * u);
    title_detail::DrawShadowedTexture(dl, g_tipoffTex.homeLogo, hl.x, hl.y, W * 0.195f, H * 0.220f, alpha, -3.0f * u, 6.0f * u);

    // -----------------------------------------------------------------------
    // 6. Angled mechanical struts connecting wings into lower speaker pods
    // -----------------------------------------------------------------------
    for (int side = 0; side < 2; ++side) {
        const bool isAway = (side == 0);
        const float xt = (isAway ? 0.295f : 0.705f) * W;
        const float xb = (isAway ? 0.268f : 0.732f) * W;
        const float yt = 0.878f * H + slideY;
        const float yb = 0.992f * H + slideY;
        const float hwt = 0.015f * W;
        const float hwb = 0.021f * W;
        dl->AddQuadFilled(ImVec2(xt - hwt - 4.0f * u, yt), ImVec2(xt + hwt + 4.0f * u, yt),
                          ImVec2(xb + hwb + 6.0f * u, yb), ImVec2(xb - hwb - 6.0f * u, yb),
                          A(IM_COL32(0, 0, 0, 150)));
        dl->AddQuadFilled(ImVec2(xt - hwt, yt), ImVec2(xt + hwt, yt),
                          ImVec2(xb + hwb, yb), ImVec2(xb - hwb, yb),
                          A(IM_COL32(42, 46, 54, 255)));
        const float hx0 = isAway ? (xt + hwt * 0.18f) : (xt - hwt * 0.48f);
        const float hx1 = isAway ? (xb + hwb * 0.18f) : (xb - hwb * 0.48f);
        dl->AddLine(ImVec2(hx0, yt + 3.0f * u), ImVec2(hx1, yb - 3.0f * u),
                    A(IM_COL32(194, 204, 218, 195)), 2.8f * u);
        dl->AddCircleFilled(ImVec2(xt, yt + 2.0f * u), 5.0f * u, A(IM_COL32(114, 122, 134, 255)), 16);
        dl->AddCircle(ImVec2(xt, yt + 2.0f * u), 5.0f * u, A(IM_COL32(22, 25, 30, 255)), 16, 1.2f * u);
    }

    // -----------------------------------------------------------------------
    // 7. Bottom-edge dark falloff so rig sits grounded inside frame
    // -----------------------------------------------------------------------
    dl->AddRectFilledMultiColor(
        ImVec2(0.0f, H * 0.93f), ImVec2(W, H),
        A(IM_COL32(4, 5, 8, 0)),   A(IM_COL32(4, 5, 8, 0)),
        A(IM_COL32(4, 5, 8, 135)), A(IM_COL32(4, 5, 8, 135))
    );
}