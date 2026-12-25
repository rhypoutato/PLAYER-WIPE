#pragma once
// Custom 2K27 Matchup Titlecard (plays right before Starting Five)
// Flow: Titlecard (2.2s) -> Starting Five (2.6s away / 2.6s home) -> Pregame ritual -> Tip-off / Game
#include "end_quarter.h"

static constexpr double kTitleCardSec = 2.2;

struct TitleCardState {
    bool       active = false;
    bool       hold   = false;
    double     start  = 0.0;
    LineupData lineupData{};
};

struct TitleCardTexCache {
    bool          loaded = false;
    CachedTexture awayLogo{};
    CachedTexture homeLogo{};
    CachedTexture nba{};
    CachedTexture bgTex{};
};

inline TitleCardState    g_title    = {};
inline TitleCardTexCache g_titleTex = {};

inline void TitleCard_Trigger(const LineupData& data, bool hold) {
    Wipe_ClearTexCache();
    g_titleTex         = {};
    g_title.lineupData = data;
    g_title.hold       = hold;
    g_title.start      = ImGui::GetTime();
    g_title.active     = true;
    Lineup_Dismiss();
}

inline void TitleCard_Dismiss() { g_title.active = false; }

namespace title_detail {

inline ImU32 ScaleRgb(ImU32 col, float k) {
    const int r = std::clamp(static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * k), 0, 255);
    const int g = std::clamp(static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * k), 0, 255);
    const int b = std::clamp(static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * k), 0, 255);
    const int a = (col >> IM_COL32_A_SHIFT) & 0xFF;
    return IM_COL32(r, g, b, a);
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

inline void PickMatchupColors(const LineupTeam& away, const LineupTeam& home,
                              ImU32& awayOut, ImU32& homeOut) {
    ReportTeamStats a{}, h{};
    a.primary = away.primary; a.secondary = away.secondary;
    h.primary = home.primary; h.secondary = home.secondary;
    report_detail::PickTeamColors(a, h, awayOut, homeOut);
}

inline void SlantQuad(const lineup_detail::Canvas& c, float xMidL, float xMidR,
                      float yTop, float yBot, float slope, ImU32 col) {
    const ImVec2 q[4] = {
        c.P(xMidL + (yTop - 378.0f) * slope, yTop),
        c.P(xMidR + (yTop - 378.0f) * slope, yTop),
        c.P(xMidR + (yBot - 378.0f) * slope, yBot),
        c.P(xMidL + (yBot - 378.0f) * slope, yBot),
    };
    c.dl->AddConvexPolyFilled(q, 4, col);
}

} // namespace title_detail

inline void TitleCard_Draw() {
    if (!g_title.active) return;
    const double elapsed = ImGui::GetTime() - g_title.start;
    if (elapsed < 0.0 || elapsed >= kTitleCardSec) {
        g_title.active = false;
        Lineup_Trigger(g_title.lineupData, g_title.hold);
        return;
    }

    const float inT   = std::min(static_cast<float>(elapsed / 0.30), 1.0f);
    const float outT  = std::min(static_cast<float>((kTitleCardSec - elapsed) / 0.20), 1.0f);
    const float eIn   = wipe_detail::EaseOutCubic(inT);
    const float alpha = std::max(0.0f, std::min(inT * 1.6f, outT));

    const LineupTeam& away = g_title.lineupData.away;
    const LineupTeam& home = g_title.lineupData.home;

    if (!g_titleTex.loaded) {
        g_titleTex.loaded   = true;
        g_titleTex.awayLogo = Wipe_LoadTeamLogo(away.logoKey, away.teamName);
        g_titleTex.homeLogo = Wipe_LoadTeamLogo(home.logoKey, home.teamName);
        g_titleTex.nba      = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo");
        g_titleTex.bgTex    = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "title_bg", "logo");
    }

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    lineup_detail::Canvas c;
    c.dl    = ImGui::GetForegroundDrawList();
    c.font  = g_wipeNarrowFont ? g_wipeNarrowFont : ImGui::GetFont();
    c.s     = std::min(sz.x / 1344.0f, sz.y / 756.0f);
    c.ox    = (sz.x - 1344.0f * c.s) * 0.5f;
    c.oy    = (sz.y - 756.0f * c.s) * 0.5f;
    c.alpha = alpha;

    lineup_detail::Canvas big = c;
    if (g_wipeNameFont) big.font = g_wipeNameFont;
    lineup_detail::Canvas hud = c;
    hud.font = ImGui::GetIO().FontDefault ? ImGui::GetIO().FontDefault : c.font;

    ImU32 awayCol = 0, homeCol = 0;
    title_detail::PickMatchupColors(away, home, awayCol, homeCol);
    const ImU32 kWhite  = IM_COL32(255, 255, 255, 255);
    const ImU32 kSilver = IM_COL32(215, 222, 232, 255);
    const ImU32 kDarkBg = IM_COL32(10, 11, 14, 255);

    const float fullL = -c.ox / c.s;
    const float fullR = (sz.x - c.ox) / c.s;
    const float fullT = -c.oy / c.s;
    const float fullB = (sz.y - c.oy) / c.s;

    // Parallel '/' slant matching the mockup parallelogram center (312..1032 at mid-Y)
    const float kSlope = -235.0f / 756.0f;
    const float slideW = (1.0f - eIn) * 260.0f;
    const float lSeam  = 312.0f - slideW;
    const float rSeam  = 1032.0f + slideW;

    const ImU32 aBase = away.primary ? away.primary : awayCol;
    const ImU32 hBase = home.primary ? home.primary : homeCol;

    // Frame-0 solid obsidian backdrop
    c.dl->AddRectFilled(ImVec2(0, 0), sz, kDarkBg);

    // 1. Left (away) wing base + parallel diagonal speed bands behind logo
    title_detail::SlantQuad(c, fullL - 120.0f, lSeam + 18.0f, fullT, fullB, kSlope, c.C(aBase));
    title_detail::SlantQuad(c, 52.0f - slideW, 134.0f - slideW, fullT, fullB, kSlope,
                            c.C(awayCol, 0.92f));
    title_detail::SlantQuad(c, 152.0f - slideW, 198.0f - slideW, fullT, fullB, kSlope,
                            c.C(title_detail::ScaleRgb(aBase, 1.24f), 0.34f));
    title_detail::SlantQuad(c, 224.0f - slideW, 250.0f - slideW, fullT, fullB, kSlope,
                            c.C(title_detail::ScaleRgb(aBase, 0.68f), 0.45f));
    title_detail::SlantQuad(c, 268.0f - slideW, 276.0f - slideW, fullT, fullB, kSlope,
                            c.C(kWhite, 0.14f));

    // 2. Right (home) wing base + parallel diagonal speed bands behind logo
    title_detail::SlantQuad(c, rSeam - 18.0f, fullR + 120.0f, fullT, fullB, kSlope, c.C(hBase));
    title_detail::SlantQuad(c, 1084.0f + slideW, 1134.0f + slideW, fullT, fullB, kSlope,
                            c.C(IM_COL32(8, 9, 12, 230)));
    title_detail::SlantQuad(c, 1152.0f + slideW, 1202.0f + slideW, fullT, fullB, kSlope,
                            c.C(title_detail::ScaleRgb(hBase, 1.24f), 0.34f));
    title_detail::SlantQuad(c, 1054.0f + slideW, 1062.0f + slideW, fullT, fullB, kSlope,
                            c.C(kWhite, 0.12f));
    title_detail::SlantQuad(c, 1218.0f + slideW, 1262.0f + slideW, fullT, fullB, kSlope,
                            c.C(title_detail::ScaleRgb(hBase, 0.70f), 0.45f));

    // 3. Oversized team logos (sliced cleanly along the exact '/' seam by the center panel)
    const float logoSz = 490.0f * c.s;
    if (g_titleTex.awayLogo.id != 0) {
        const ImVec2 lc = c.P(158.0f - slideW * 0.55f, 382.0f);
        wipe_detail::DrawLogo(c.dl, g_titleTex.awayLogo, lc.x, lc.y, logoSz, alpha);
    }
    if (g_titleTex.homeLogo.id != 0) {
        const ImVec2 rc = c.P(1186.0f + slideW * 0.55f, 382.0f);
        wipe_detail::DrawLogo(c.dl, g_titleTex.homeLogo, rc.x, rc.y, logoSz, alpha);
    }

    // 4. Slanting-square (parallelogram) center backdrop drawn ON TOP to mask inner logo edges
    const ImVec2 pTL = c.P(lSeam + (fullT - 378.0f) * kSlope, fullT);
    const ImVec2 pTR = c.P(rSeam + (fullT - 378.0f) * kSlope, fullT);
    const ImVec2 pBR = c.P(rSeam + (fullB - 378.0f) * kSlope, fullB);
    const ImVec2 pBL = c.P(lSeam + (fullB - 378.0f) * kSlope, fullB);
    const ImVec2 centerPoly[4] = { pTL, pTR, pBR, pBL };
    c.dl->AddConvexPolyFilled(centerPoly, 4, kDarkBg);
    if (g_titleTex.bgTex.id != 0) {
        const ImVec2 uvTL((lSeam + (fullT - 378.0f) * kSlope) / 1344.0f, fullT / 756.0f);
        const ImVec2 uvTR((rSeam + (fullT - 378.0f) * kSlope) / 1344.0f, fullT / 756.0f);
        const ImVec2 uvBR((rSeam + (fullB - 378.0f) * kSlope) / 1344.0f, fullB / 756.0f);
        const ImVec2 uvBL((lSeam + (fullB - 378.0f) * kSlope) / 1344.0f, fullB / 756.0f);
        c.dl->AddImageQuad((ImTextureID)(uintptr_t)g_titleTex.bgTex.id,
                           pTL, pTR, pBR, pBL,
                           uvTL, uvTR, uvBR, uvBL,
                           IM_COL32(255, 255, 255, 255));
    }

    // 5. Crisp parallel inner edge slashes + stepped accent blocks on both seams
    title_detail::SlantQuad(c, lSeam - 16.0f, lSeam + 10.0f, fullT, fullB, kSlope, c.C(awayCol));
    title_detail::SlantQuad(c, lSeam + 10.0f, lSeam + 28.0f, 520.0f, fullB, kSlope, c.C(awayCol));
    title_detail::SlantQuad(c, rSeam - 10.0f, rSeam + 16.0f, fullT, fullB, kSlope, c.C(homeCol));
    title_detail::SlantQuad(c, rSeam - 28.0f, rSeam - 10.0f, fullT, 236.0f, kSlope, c.C(homeCol));

    // Crisp hairline outer frame + corner ticks + tech line brackets + 5-bar micro clusters
    c.dl->AddRect(c.P(30, 26), c.P(1314, 730), c.C(kWhite, 0.14f), 0.0f, 0, 1.0f * c.s);
    c.dl->AddLine(c.P(30, 26), c.P(74, 26), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(30, 26), c.P(30, 62), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(30, 730), c.P(74, 730), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(30, 694), c.P(30, 730), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(1270, 26), c.P(1314, 26), c.C(homeCol), 3.0f * c.s);
    c.dl->AddLine(c.P(1314, 26), c.P(1314, 62), c.C(homeCol), 3.0f * c.s);
    c.dl->AddLine(c.P(1270, 730), c.P(1314, 730), c.C(homeCol), 3.0f * c.s);
    c.dl->AddLine(c.P(1314, 694), c.P(1314, 730), c.C(homeCol), 3.0f * c.s);
    c.dl->AddLine(c.P(906, 42), c.P(1024, 42), c.C(kWhite, 0.24f), 1.5f * c.s);
    c.dl->AddRectFilled(c.P(906, 45), c.P(942, 49), c.C(kWhite, 0.28f));
    c.dl->AddLine(c.P(320, 714), c.P(438, 714), c.C(kWhite, 0.24f), 1.5f * c.s);
    c.dl->AddRectFilled(c.P(402, 707), c.P(438, 711), c.C(kWhite, 0.28f));
    for (int i = 0; i < 5; ++i) {
        c.dl->AddLine(c.P(984.0f + i * 7.0f, 30.0f), c.P(984.0f + i * 7.0f, 39.0f), c.C(kWhite, 0.35f), 1.5f * c.s);
        c.dl->AddLine(c.P(324.0f + i * 7.0f, 717.0f), c.P(324.0f + i * 7.0f, 726.0f), c.C(kWhite, 0.35f), 1.5f * c.s);
    }

    const float rise = (1.0f - eIn) * 24.0f;

    // Subtle dark readability backing directly behind center lockup (keeps curtain & bottom mesh fully visible)
    c.dl->AddRectFilled(c.P(346.0f, 218.0f + rise), c.P(998.0f, 514.0f + rise),
                        c.C(IM_COL32(8, 10, 14, 130)), 18.0f * c.s);

    // Wider beveled frosted NBA 2K27 pill with top inner highlight
    const float pillW = 286.0f, pillH = 64.0f, pillY = 236.0f + rise;
    const float pL = 672.0f - pillW * 0.5f, pR = 672.0f + pillW * 0.5f;
    c.dl->AddRectFilled(c.P(pL, pillY), c.P(pR, pillY + pillH),
                        c.C(IM_COL32(28, 32, 40, 248)), 32.0f * c.s);
    c.dl->AddRect(c.P(pL, pillY), c.P(pR, pillY + pillH),
                  c.C(kWhite, 0.28f), 32.0f * c.s, 0, 1.5f * c.s);
    c.dl->AddLine(c.P(pL + 28.0f, pillY + 2.0f), c.P(pR - 28.0f, pillY + 2.0f),
                  c.C(kWhite, 0.16f), 1.5f * c.s);
    report_detail::DrawLogoLockup(c, big, g_titleTex.nba, 672.0f, pillY + pillH * 0.5f, 46.0f, alpha);

    // Tight commanding AWAY @ HEAT headline (single spaces around '@')
    char awayMascot[32], homeMascot[32], matchup[96];
    report_detail::MakeMascot(away.teamName, away.logoKey, awayMascot, sizeof(awayMascot));
    report_detail::MakeMascot(home.teamName, home.logoKey, homeMascot, sizeof(homeMascot));
    std::snprintf(matchup, sizeof(matchup), "%s @ %s", awayMascot, homeMascot);
    big.Text(matchup, 672.0f, 322.0f + rise, 108.0f, 0.6f, kWhite, 0.5f, 690.0f, true);

    // Dual-tone team divider bar
    const float divY = 448.0f + rise;
    c.dl->AddRectFilled(c.P(468.0f, divY), c.P(672.0f, divY + 4.0f), c.C(awayCol));
    c.dl->AddRectFilled(c.P(672.0f, divY), c.P(876.0f, divY + 4.0f), c.C(homeCol));

    // Crisp upright wide-tracked arena subtitle (hudFont)
    const char* arena = title_detail::LookupArena(home.teamName, home.logoKey);
    hud.Text(arena, 672.0f, 470.0f + rise, 21.0f, 2.2f, kSilver, 0.5f, 660.0f, false);

    // Diagonal wipe flash sweep on entry (first 0.28s)
    if (elapsed < 0.28) {
        const float wt = wipe_detail::EaseOutCubic(static_cast<float>(elapsed / 0.28));
        const float wx = -260.0f + wt * 1860.0f;
        title_detail::SlantQuad(c, wx - 52.0f, wx + 42.0f, fullT, fullB, kSlope,
                                wipe_detail::WithAlpha(awayCol, (1.0f - wt) * 0.52f));
    }
}
