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
                                float maxW, float maxH, float alpha, float shdOx, float shdOy, float blur = 0.0f) {
    if (!dl || tex.id == 0 || tex.w <= 0 || tex.h <= 0) return;
    const float ar = static_cast<float>(tex.w) / static_cast<float>(tex.h);
    float dw = maxW, dh = dw / ar;
    if (dh > maxH) { dh = maxH; dw = dh * ar; }
    const ImVec2 p0(cx - dw * 0.5f, cy - dh * 0.5f);
    const ImVec2 p1(cx + dw * 0.5f, cy + dh * 0.5f);
    const ImTextureID tid = static_cast<ImTextureID>(static_cast<uintptr_t>(tex.id));
    const int taps = blur > 0.0f ? 8 : 1;
    for (int i = 0; i < taps; ++i) {
        const float ox = shdOx + (taps > 1 ? std::cos(i * 0.785398f) * blur * 0.5f : 0.0f);
        const float oy = shdOy + (taps > 1 ? std::sin(i * 0.785398f) * blur * 0.5f : 0.0f);
        dl->AddImage(tid, ImVec2(p0.x + ox, p0.y + oy), ImVec2(p1.x + ox, p1.y + oy),
                     ImVec2(0, 0), ImVec2(1, 1), WithA(IM_COL32(0, 0, 0, taps > 1 ? 30 : 155), alpha));
    }
    dl->AddImage(tid, p0, p1, ImVec2(0, 0), ImVec2(1, 1), WithA(IM_COL32(255, 255, 255, 255), alpha));
}

// Concave wing is passed as convex pieces; vertical gradient by clipped bands
inline void FillConvexGradientV(ImDrawList* dl, const ImVec2* pts, int n, float y0, float y1,
                                ImU32 top, float botK, float x0, float x1) {
    constexpr int kBands = 24;
    for (int i = 0; i < kBands; ++i) {
        const float a = y0 + (y1 - y0) * i / kBands;
        const float b = (i == kBands - 1) ? y1 + 40.0f : y0 + (y1 - y0) * (i + 1) / kBands;
        dl->PushClipRect(ImVec2(x0, a), ImVec2(x1, b), true);
        dl->AddConvexPolyFilled(pts, n, ScaleRgb(top, 1.0f - (1.0f - botK) * i / (kBands - 1)));
        dl->PopClipRect();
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
    ImU32 homeC1         = 0;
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
    g_tipoff.cfg.homeC1 = title_detail::TeamPrimaryColor(data.home, false);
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
        A(IM_COL32(4, 5, 8, 0)),   A(IM_COL32(4, 5, 8, 0)),
        A(IM_COL32(4, 5, 8, 0)),   A(IM_COL32(4, 5, 8, 160))
    );
    dl->AddRectFilledMultiColor(
        ImVec2(W * 0.84f, H * 0.56f), ImVec2(W, H),
        A(IM_COL32(4, 5, 8, 0)),   A(IM_COL32(4, 5, 8, 0)),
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
        A(IM_COL32(72, 78, 88, 0)),  A(IM_COL32(72, 78, 88, 0)),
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
        const ImVec2 pc = P(side < 0 ? 0.176f : 0.828f, 0.982f);
        title_detail::DrawEllipseFilled(dl, pc, W * 0.122f, H * 0.098f, A(IM_COL32(18, 21, 26, 255)));
        title_detail::DrawEllipseOutline(dl, pc, W * 0.118f, H * 0.094f, A(IM_COL32(165, 174, 188, 118)), 1.6f * u);
        const ImVec2 b0 = P(side < 0 ? 0.060f : 0.719f, 0.870f);
        const ImVec2 b1 = P(side < 0 ? 0.292f : 0.938f, 0.981f);
        dl->AddRectFilled(b0, b1, A(IM_COL32(24, 27, 33, 255)), 7.0f * u);
        dl->AddRect(b0, b1, A(IM_COL32(115, 125, 140, 115)), 7.0f * u, 0, 1.2f * u);
        dl->AddLine(ImVec2(b0.x + 8.0f * u, b0.y + 2.0f * u), ImVec2(b1.x - 8.0f * u, b0.y + 2.0f * u),
                    A(IM_COL32(224, 232, 244, 150)), 1.5f * u);
    }

    const ImVec2 hc = P(0.499f, 0.937f);
    title_detail::DrawEllipseFilled(dl, hc, W * 0.069f, H * 0.0255f, A(IM_COL32(8, 10, 13, 255)));
    title_detail::DrawEllipseOutline(dl, hc, W * 0.069f, H * 0.0255f, A(IM_COL32(175, 184, 198, 170)), 2.0f * u);
    title_detail::DrawEllipseFilled(dl, hc, W * 0.063f, H * 0.022f, A(IM_COL32(26, 30, 36, 255)));
    title_detail::DrawEllipseOutline(dl, hc, W * 0.063f, H * 0.022f, A(IM_COL32(95, 104, 118, 210)), 1.4f * u);
    title_detail::DrawEllipseFilled(dl, hc, W * 0.046f, H * 0.016f, A(IM_COL32(16, 18, 22, 255)));
    title_detail::DrawEllipseOutline(dl, hc, W * 0.046f, H * 0.016f, A(IM_COL32(215, 224, 236, 98)), 1.1f * u);
    dl->AddLine(ImVec2(hc.x, hc.y - H * 0.015f), ImVec2(hc.x, hc.y + H * 0.015f),
                A(IM_COL32(124, 132, 144, 145)), 1.4f * u);

    // -----------------------------------------------------------------------
    // 3. Left & Right team wing panels (flat top, outer step, gradient, 0-0, CCW code)
    // -----------------------------------------------------------------------
    // Points are 1920x1080 design pixels of the reference
    auto D = [&](float x, float y) -> ImVec2 { return P(x / 1920.0f, y / 1080.0f); };

    auto drawWing = [&](bool isAway, ImU32 c1, const char* code, const char* rec) {
        const ImVec2 aOut[7] = { D(278,672), D(366,672), D(374,642), D(762,646), D(758,972), D(345,945), D(280,790) };
        const ImVec2 hOut[7] = { D(1158,646), D(1446,642), D(1456,672), D(1645,672), D(1640,790), D(1575,945), D(1162,972) };
        const ImVec2 aBody[5] = { D(278,672), D(762,672), D(758,972), D(345,945), D(280,790) };
        const ImVec2 hBody[5] = { D(1158,672), D(1645,672), D(1640,790), D(1575,945), D(1162,972) };
        const ImVec2 aTop[4] = { D(374,642), D(762,646), D(762,672), D(366,672) };
        const ImVec2 hTop[4] = { D(1158,646), D(1446,642), D(1456,672), D(1158,672) };
        const ImVec2* out = isAway ? aOut : hOut;

        ImVec2 shd[5];
        for (int i = 0; i < 5; ++i) {
            const ImVec2 q = isAway ? aBody[i] : hBody[i];
            shd[i] = ImVec2(q.x, q.y + 6.0f * u);
        }
        dl->AddConvexPolyFilled(shd, 5, A(IM_COL32(0, 0, 0, 155)));

        const float y0 = D(0, 642).y, y1 = D(0, 972).y;
        const float x0 = D(isAway ? 278 : 1158, 0).x, x1 = D(isAway ? 762 : 1645, 0).x;
        title_detail::FillConvexGradientV(dl, isAway ? aBody : hBody, 5, y0, y1, A(c1), 0.47f, x0, x1);
        title_detail::FillConvexGradientV(dl, isAway ? aTop : hTop, 4, y0, y1, A(c1), 0.47f, x0, x1);

        // Faint court pattern, about 8% white
        const ImU32 court = A(IM_COL32(255, 255, 255, 20));
        const float cx = isAway ? 560.0f : 1360.0f;
        dl->PushClipRect(D(isAway ? 370 : 1162, 678), D(isAway ? 758 : 1550, 940), true);
        title_detail::DrawEllipseOutline(dl, D(cx, 800), W * 0.045f, H * 0.080f, court, 2.0f * u);
        dl->AddRect(D(cx - 150, 740), D(cx + 150, 860), court, 0.0f, 0, 2.0f * u);
        dl->AddLine(D(cx, 670), D(cx, 945), court, 2.0f * u);
        dl->PopClipRect();

        dl->AddPolyline(out, 7, A(IM_COL32(255, 255, 255, 255)), ImDrawFlags_Closed, 2.0f * u);

        if (rec && rec[0]) {
            dl->AddRectFilled(D(isAway ? 478 : 1275, 646), D(isAway ? 645 : 1445, 685), A(IM_COL32(244, 242, 244, 255)));
            const ImVec2 tc = D(isAway ? 600 : 1318, 668);
            title_detail::DrawFitCentered(dl, fMont, tc.x, tc.y, 22.0f * u, W * 0.08f, A(IM_COL32(18, 22, 28, 255)), rec);
        }

        const ImVec2 vc = D(isAway ? 700 : 1220, 785);
        title_detail::AddTextRotatedCCW(dl, fMont, 106.0f * u, vc.x, vc.y, H * 0.220f, IM_COL32(250, 252, 255, 255), code, alpha);
    };

    drawWing(true,  g_tipoff.cfg.awayC1, g_tipoff.cfg.awayCode, g_tipoff.cfg.awayRecord);
    drawWing(false, g_tipoff.cfg.homeC1, g_tipoff.cfg.homeCode, g_tipoff.cfg.homeRecord);

    // -----------------------------------------------------------------------
    // 4. Center recessed 2K / 2k27.png module + white arena sub-plate
    // -----------------------------------------------------------------------
    dl->AddRectFilled(P(0.397f, 0.642f), P(0.603f, 0.917f), A(IM_COL32(24, 22, 24, 255)));
    // 14px frame at 1080p, outer edge 762,693..1158,990
    dl->AddRect(ImVec2(P(0.397f, 0.642f).x + 4.7f * u, P(0.397f, 0.642f).y + 4.7f * u),
                ImVec2(P(0.603f, 0.917f).x - 4.7f * u, P(0.603f, 0.917f).y - 4.7f * u),
                A(IM_COL32(229, 231, 231, 255)), 0.0f, 0, 9.3f * u);
    dl->AddRectFilled(P(0.406f, 0.659f), P(0.594f, 0.852f), A(IM_COL32(71, 58, 57, 255)));

    // Animated low-alpha diagonal sheen sweep across center monitor during hold
    const float sheenPhase = static_cast<float>(std::fmod(elapsed * 0.42, 1.8));
    if (sheenPhase < 1.0f) {
        const float sx = 0.36f + sheenPhase * 0.30f;
        dl->PushClipRect(P(0.406f, 0.659f), P(0.594f, 0.852f), true);
        dl->AddQuadFilled(P(sx, 0.654f), P(sx + 0.036f, 0.654f), P(sx - 0.024f, 0.870f), P(sx - 0.060f, 0.870f),
                          A(IM_COL32(255, 255, 255, 26)));
        dl->PopClipRect();
    }

    // Center logo: 2k27.png from /sdcard/PatatasPortraits/logos/2k27.png (fallback heavy italic "2K")
    const ImVec2 cc = P(0.500f, 0.755f);
    if (g_tipoffTex.center2k27.id != 0) {
        title_detail::DrawShadowedTexture(dl, g_tipoffTex.center2k27, cc.x, cc.y, W * 0.1667f, H * 0.150f, alpha, 0.0f, 3.0f * u);
    } else {
        title_detail::DrawCentered(dl, fItal, cc.x + 3.0f * u, cc.y + 4.0f * u, 88.0f * u, A(IM_COL32(0, 0, 0, 175)), "2K");
        title_detail::DrawCentered(dl, fItal, cc.x, cc.y, 88.0f * u, A(IM_COL32(248, 250, 253, 255)), "2K");
    }

    // Notched white arena sub-plate ("PAYCOM CENTER" / live venue)
    const ImVec2 subPts[6] = {
        P(0.415f, 0.856f), P(0.585f, 0.856f), P(0.585f, 0.900f),
        P(0.562f, 0.917f), P(0.438f, 0.917f), P(0.415f, 0.900f)
    };
    dl->AddConvexPolyFilled(subPts, 6, A(IM_COL32(242, 245, 250, 255)));
    dl->AddPolyline(subPts, 6, A(IM_COL32(255, 255, 255, 255)), ImDrawFlags_Closed, 1.3f * u);
    title_detail::DrawFitCentered(dl, fMont, W * 0.500f, H * 0.880f + slideY, 13.5f * u, W * 0.145f,
                                  A(IM_COL32(20, 24, 30, 255)), g_tipoff.cfg.arenaName);

    // -----------------------------------------------------------------------
    // 5. Hinge arms connecting wings into lower speaker pods
    // -----------------------------------------------------------------------
    for (int side = 0; side < 2; ++side) {
        const bool isAway = (side == 0);
        const float xt = (isAway ? 0.294f : 0.700f) * W;
        const float xb = (isAway ? 0.320f : 0.674f) * W;
        const float yt = 0.759f * H + slideY;
        const float yb = 0.926f * H + slideY;
        const float hwt = 0.009f * W;
        const float hwb = 0.013f * W;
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
    // 6. Team-color glow, then oversized 3D logos on top (unclipped)
    // -----------------------------------------------------------------------
    // shortcut: ImGui has no blur, stacked circles fake it; use a glow texture if rings show
    for (int side = 0; side < 2; ++side) {
        const ImVec2 gc = P((side == 0 ? 445.0f : 1472.0f) / 1920.0f, 900.0f / 1080.0f);
        const ImU32 tc = side == 0 ? g_tipoff.cfg.awayC1 : g_tipoff.cfg.homeC1;
        const ImU32 gl = (tc & ~IM_COL32_A_MASK) | (static_cast<ImU32>(9) << IM_COL32_A_SHIFT);
        for (int i = 0; i < 12; ++i)
            dl->AddCircleFilled(gc, H * (250.0f - i * 10.0f) / 1080.0f, A(gl), 48);
    }

    const ImVec2 al = P(0.232f, 0.798f);
    const ImVec2 hl = P(0.767f, 0.802f);
    title_detail::DrawShadowedTexture(dl, g_tipoffTex.awayLogo, al.x, al.y, W * 0.271f, H * 0.306f, alpha, 0.0f, 6.7f * u, 8.0f * u);
    title_detail::DrawShadowedTexture(dl, g_tipoffTex.homeLogo, hl.x, hl.y, W * 0.271f, H * 0.306f, alpha, 0.0f, 6.7f * u, 8.0f * u);

    // -----------------------------------------------------------------------
    // 7. Bottom-edge dark falloff so rig sits grounded inside frame
    // -----------------------------------------------------------------------
    dl->AddRectFilledMultiColor(
        ImVec2(0.0f, H * 0.93f), ImVec2(W, H),
        A(IM_COL32(4, 5, 8, 0)),   A(IM_COL32(4, 5, 8, 0)),
        A(IM_COL32(4, 5, 8, 135)), A(IM_COL32(4, 5, 8, 135))
    );
}