#pragma once
// Custom 2K27 Matchup Titlecard (plays right before Starting Five)
// Flow: Titlecard (2.2s) -> Starting Five (2.6s away / 2.6s home) -> Pregame ritual -> Tip-off / Game
#include "halftime_report.h"

static constexpr double kTitleCardSec = 2.4;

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
    Wipe_Dismiss();
    EndQuarter_Dismiss();
    Halftime_Dismiss();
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

    // Parallel '/' slant matching the approved Title Card animation mockup:
    // 1) Staggered skew wipes (0.00-0.42s)
    // 2) Left & right slanted wings + logos slide in (0.15-0.70s)
    // 3) Darker pleated monogram curtain reveals between wings (0.50-0.90s)
    // 4) Containerless blended text slams in (0.85-1.25s)
    const float kSlope = -235.0f / 756.0f;
    const float pWing  = wipe_detail::EaseOutCubic(std::clamp(static_cast<float>((elapsed - 0.15) / 0.55), 0.0f, 1.0f));
    const float pCurt  = wipe_detail::EaseOutCubic(std::clamp(static_cast<float>((elapsed - 0.50) / 0.40), 0.0f, 1.0f));
    const float pTextR = std::clamp(static_cast<float>((elapsed - 0.85) / 0.37), 0.0f, 1.0f);
    const float pText  = wipe_detail::EaseOutCubic(pTextR);

    const float slideW = (1.0f - pWing) * 520.0f;
    const float lSeam  = 312.0f - slideW;
    const float rSeam  = 1032.0f + slideW;

    const ImU32 aBase = away.primary ? away.primary : awayCol;
    const ImU32 hBase = home.primary ? home.primary : homeCol;

    // Frame-0 solid obsidian backdrop
    c.dl->AddRectFilled(ImVec2(0, 0), sz, kDarkBg);

    // 1. Left (away) wing base + parallel diagonal speed bands behind logo
    title_detail::SlantQuad(c, fullL - 120.0f, lSeam + 18.0f, fullT, fullB, kSlope, c.C(aBase));
    title_detail::SlantQuad(c, 52.0f - slideW, 134.0f - slideW, fullT, fullB, kSlope, c.C(awayCol, 0.92f));
    title_detail::SlantQuad(c, 152.0f - slideW, 198.0f - slideW, fullT, fullB, kSlope, c.C(title_detail::ScaleRgb(aBase, 1.24f), 0.34f));
    title_detail::SlantQuad(c, 224.0f - slideW, 250.0f - slideW, fullT, fullB, kSlope, c.C(title_detail::ScaleRgb(aBase, 0.68f), 0.45f));
    title_detail::SlantQuad(c, 268.0f - slideW, 276.0f - slideW, fullT, fullB, kSlope, c.C(kWhite, 0.14f));

    // 2. Right (home) wing base + parallel diagonal speed bands behind logo
    title_detail::SlantQuad(c, rSeam - 18.0f, fullR + 120.0f, fullT, fullB, kSlope, c.C(hBase));
    title_detail::SlantQuad(c, 1084.0f + slideW, 1134.0f + slideW, fullT, fullB, kSlope, c.C(IM_COL32(8, 9, 12, 230)));
    title_detail::SlantQuad(c, 1152.0f + slideW, 1202.0f + slideW, fullT, fullB, kSlope, c.C(title_detail::ScaleRgb(hBase, 1.24f), 0.34f));
    title_detail::SlantQuad(c, 1054.0f + slideW, 1062.0f + slideW, fullT, fullB, kSlope, c.C(kWhite, 0.12f));
    title_detail::SlantQuad(c, 1218.0f + slideW, 1262.0f + slideW, fullT, fullB, kSlope, c.C(title_detail::ScaleRgb(hBase, 0.70f), 0.45f));

    // 3. Oversized team logos (slide in with wings)
    const float logoSz = 490.0f * c.s;
    if (g_titleTex.awayLogo.id != 0) {
        const ImVec2 lc = c.P(158.0f - slideW * 0.72f, 382.0f);
        wipe_detail::DrawLogo(c.dl, g_titleTex.awayLogo, lc.x, lc.y, logoSz, alpha);
    }
    if (g_titleTex.homeLogo.id != 0) {
        const ImVec2 rc = c.P(1186.0f + slideW * 0.72f, 382.0f);
        wipe_detail::DrawLogo(c.dl, g_titleTex.homeLogo, rc.x, rc.y, logoSz, alpha);
    }

    // 4. AFTER wings: darker pleated monogram curtain reveals top-to-bottom between wings
    const float cTop = fullT;
    const float cBot = fullT + (fullB - fullT) * pCurt;
    if (pCurt > 0.005f) {
        const ImVec2 pTL = c.P(lSeam + (cTop - 378.0f) * kSlope, cTop);
        const ImVec2 pTR = c.P(rSeam + (cTop - 378.0f) * kSlope, cTop);
        const ImVec2 pBR = c.P(rSeam + (cBot - 378.0f) * kSlope, cBot);
        const ImVec2 pBL = c.P(lSeam + (cBot - 378.0f) * kSlope, cBot);
        const ImVec2 centerPoly[4] = { pTL, pTR, pBR, pBL };
        c.dl->AddConvexPolyFilled(centerPoly, 4, c.C(kDarkBg));
        if (g_titleTex.bgTex.id != 0) {
            const ImVec2 uvTL((lSeam + (cTop - 378.0f) * kSlope) / 1344.0f, cTop / 756.0f);
            const ImVec2 uvTR((rSeam + (cTop - 378.0f) * kSlope) / 1344.0f, cTop / 756.0f);
            const ImVec2 uvBR((rSeam + (cBot - 378.0f) * kSlope) / 1344.0f, cBot / 756.0f);
            const ImVec2 uvBL((lSeam + (cBot - 378.0f) * kSlope) / 1344.0f, cBot / 756.0f);
            // Darken curtain texture (~52% luminance) while keeping embossed folds crisp
            c.dl->AddImageQuad((ImTextureID)(uintptr_t)g_titleTex.bgTex.id,
                               pTL, pTR, pBR, pBL,
                               uvTL, uvTR, uvBR, uvBL,
                               wipe_detail::WithAlpha(IM_COL32(138, 142, 150, 255), alpha));
            // Extra subtle dark scrim so containerless text pops cleanly
            c.dl->AddConvexPolyFilled(centerPoly, 4, c.C(IM_COL32(6, 7, 10, 96)));
        }
    }

    // 5. Crisp parallel inner edge slashes + stepped accent blocks on both seams
    title_detail::SlantQuad(c, lSeam - 16.0f, lSeam + 10.0f, fullT, fullB, kSlope, c.C(awayCol));
    title_detail::SlantQuad(c, lSeam + 10.0f, lSeam + 28.0f, 520.0f, fullB, kSlope, c.C(awayCol));
    title_detail::SlantQuad(c, rSeam - 10.0f, rSeam + 16.0f, fullT, fullB, kSlope, c.C(homeCol));
    title_detail::SlantQuad(c, rSeam - 28.0f, rSeam - 10.0f, fullT, 236.0f, kSlope, c.C(homeCol));

    // Hairline corner ticks (subtle broadcast framing)
    c.dl->AddLine(c.P(30, 26), c.P(74, 26), c.C(awayCol, pCurt), 3.0f * c.s);
    c.dl->AddLine(c.P(30, 26), c.P(30, 62), c.C(awayCol, pCurt), 3.0f * c.s);
    c.dl->AddLine(c.P(1270, 730), c.P(1314, 730), c.C(homeCol, pCurt), 3.0f * c.s);
    c.dl->AddLine(c.P(1314, 694), c.P(1314, 730), c.C(homeCol, pCurt), 3.0f * c.s);

    // 6. THEN containerless blended text slams in (NO box, NO pill border)
    if (pTextR > 0.0f) {
        const float textA = alpha * std::min(1.0f, pTextR * 1.45f);
        const float scalePop = 1.38f - 0.38f * pText;
        const float yOff = (1.0f - pText) * 18.0f;

        lineup_detail::Canvas tBig = big;
        lineup_detail::Canvas tHud = hud;
        tBig.alpha = textA;
        tHud.alpha = textA;

        // Enlarged containerless NBA 2K27 badge
        report_detail::DrawLogoLockup(c, tBig, g_titleTex.nba, 672.0f, 266.0f - yOff, 58.0f * scalePop, textA);

        // Bold containerless matchup headline with soft drop shadow directly on curtain
        char awayMascot[32], homeMascot[32], matchup[96];
        report_detail::MakeMascot(away.teamName, away.logoKey, awayMascot, sizeof(awayMascot));
        report_detail::MakeMascot(home.teamName, home.logoKey, homeMascot, sizeof(homeMascot));
        std::snprintf(matchup, sizeof(matchup), "%s @ %s", awayMascot, homeMascot);
        lineup_detail::Canvas shBig = tBig;
        shBig.alpha = textA * 0.72f;
        shBig.Text(matchup, 675.0f, 326.0f - yOff, 114.0f * scalePop, 0.6f, IM_COL32(0, 0, 0, 255), 0.5f, 700.0f, true);
        tBig.Text(matchup, 672.0f, 322.0f - yOff, 114.0f * scalePop, 0.6f, kWhite, 0.5f, 700.0f, true);

        // Thin split dual-tone team divider bar
        const float divY = 446.0f - yOff;
        c.dl->AddRectFilled(c.P(468.0f, divY), c.P(672.0f, divY + 4.5f), wipe_detail::WithAlpha(awayCol, textA));
        c.dl->AddRectFilled(c.P(672.0f, divY), c.P(876.0f, divY + 4.5f), wipe_detail::WithAlpha(homeCol, textA));

        // Crisp upright wide-tracked arena subtitle directly on curtain
        const char* arena = title_detail::LookupArena(home.teamName, home.logoKey);
        lineup_detail::Canvas shHud = tHud;
        shHud.alpha = textA * 0.85f;
        shHud.Text(arena, 674.0f, 470.0f - yOff, 22.0f, 2.2f, IM_COL32(0, 0, 0, 255), 0.5f, 660.0f, false);
        tHud.Text(arena, 672.0f, 468.0f - yOff, 22.0f, 2.2f, kSilver, 0.5f, 660.0f, false);
    }

    // 7. 3 staggered skew wipes sweeping across on entry (0.00-0.58s)
    const ImU32 wCols[3] = { awayCol, homeCol, aBase };
    for (int wi = 0; wi < 3; ++wi) {
        const float wtRaw = static_cast<float>((elapsed - wi * 0.08) / 0.42);
        if (wtRaw > 0.0f && wtRaw < 1.0f) {
            const float wt = wipe_detail::EaseOutCubic(wtRaw);
            const float wx = -320.0f + wt * 2040.0f;
            title_detail::SlantQuad(c, wx - 110.0f, wx + 40.0f, fullT, fullB, kSlope,
                                    wipe_detail::WithAlpha(wCols[wi], (1.0f - wt) * 0.68f));
        }
    }
}
