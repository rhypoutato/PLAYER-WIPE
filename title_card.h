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
    CachedTexture logo2k27{};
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
    const float alpha = std::max(0.0f, std::min(inT * 1.6f, outT));

    const LineupTeam& away = g_title.lineupData.away;
    const LineupTeam& home = g_title.lineupData.home;

    if (!g_titleTex.loaded) {
        g_titleTex.loaded   = true;
        g_titleTex.awayLogo = Wipe_LoadTeamLogo(away.logoKey, away.teamName);
        g_titleTex.homeLogo = Wipe_LoadTeamLogo(home.logoKey, home.teamName);
        g_titleTex.nba      = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo");
        g_titleTex.bgTex    = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "title_bg", "logo");
        g_titleTex.logo2k27 = report_detail::Load2K27Lockup();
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
    // 1) Pleated monogram curtain is visible immediately from frame 0 (matches Halftime)
    // 2) Left & right slanted wings + logos slide in (0.00-0.45s)
    // 3) Containerless blended text slams in (0.35-0.70s)
    const float kSlope = -235.0f / 756.0f;
    const float pWing  = wipe_detail::EaseOutCubic(std::clamp(static_cast<float>(elapsed / 0.45), 0.0f, 1.0f));
    const float pCurt  = 1.0f;
    const float pTextR = std::clamp(static_cast<float>((elapsed - 0.15) / 0.30), 0.0f, 1.0f);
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
            // Slightly darker shade than Halftime (255) while keeping monogram folds clearly visible
            c.dl->AddImageQuad((ImTextureID)(uintptr_t)g_titleTex.bgTex.id,
                               pTL, pTR, pBR, pBL,
                               uvTL, uvTR, uvBR, uvBL,
                               wipe_detail::WithAlpha(IM_COL32(228, 232, 238, 255), alpha));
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
        report_detail::DrawLogoLockup(c, tBig, g_titleTex.nba, 672.0f, 266.0f - yOff, 58.0f * scalePop, textA, g_titleTex.logo2k27);

        // Bold containerless matchup headline with soft drop shadow directly on curtain
        char awayMascot[32], homeMascot[32], matchup[96];
        report_detail::MakeMascot(away.teamName, away.logoKey, awayMascot, sizeof(awayMascot));
        report_detail::MakeMascot(home.teamName, home.logoKey, homeMascot, sizeof(homeMascot));
        std::snprintf(matchup, sizeof(matchup), "%s @ %s", awayMascot, homeMascot);
        lineup_detail::Canvas shBig = tBig;
        shBig.alpha = textA * 0.90f;
        shBig.Text(matchup, 674.0f, 325.0f - yOff, 114.0f * scalePop, 0.6f, IM_COL32(0, 0, 0, 255), 0.5f, 700.0f, true);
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


}


// =========================================================================
// Lower-third Tip-Off bar (replaces stock 0:59 stadium-swoop overlay)
// Pure ImGui 2D matching approved mockup (no extra PNG assets needed)
// =========================================================================
static constexpr double kTipOffBarSec = 2.6;

struct TipOffBarState {
    bool       active = false;
    double     start  = 0.0;
    char       arenaCache[96] = "";
    LineupData data{};
};

struct TipOffTexCache {
    bool          loaded = false;
    CachedTexture awayLogo{};
    CachedTexture homeLogo{};
    CachedTexture logo2k27{};
};

inline TipOffBarState g_tipoff    = {};
inline TipOffTexCache g_tipoffTex = {};

inline void TipOff_Dismiss() {
    g_tipoff.active = false;
}

inline void TipOff_Trigger(const LineupData& data) {
    g_tipoffTex     = {};
    g_tipoff.data   = data;
    g_tipoff.start  = ImGui::GetTime();
    g_tipoff.active = true;
    const char* arenaFull = title_detail::LookupArena(data.home.teamName, data.home.logoKey);
    std::snprintf(g_tipoff.arenaCache, sizeof(g_tipoff.arenaCache), "%s",
                  (arenaFull && arenaFull[0]) ? arenaFull : "NBA ARENA");
    if (char* dash = std::strstr(g_tipoff.arenaCache, " - ")) *dash = '\0';
    for (int i = 0; g_tipoff.arenaCache[i]; ++i)
        g_tipoff.arenaCache[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(g_tipoff.arenaCache[i])));
}

namespace tipoff_detail {
inline void SplitCityMascot(const char* fullName, const char* key,
                            char* cityOut, size_t cityCap,
                            char* mascotOut, size_t mascotCap) {
    cityOut[0] = '\0';
    mascotOut[0] = '\0';
    if (!fullName || !fullName[0]) {
        std::snprintf(mascotOut, mascotCap, "%s", (key && key[0]) ? key : "TEAM");
        for (size_t i = 0; mascotOut[i]; ++i)
            mascotOut[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(mascotOut[i])));
        return;
    }
    std::string s(fullName);
    for (char& ch : s) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    const size_t sp = s.rfind(' ');
    if (sp != std::string::npos && sp > 0 && sp + 1 < s.size()) {
        const std::string tail = s.substr(sp + 1);
        if (tail == "BLAZERS") {
            const size_t sp2 = s.rfind(' ', sp - 1);
            if (sp2 != std::string::npos) {
                std::snprintf(cityOut, cityCap, "%s", s.substr(0, sp2).c_str());
                std::snprintf(mascotOut, mascotCap, "%s", s.substr(sp2 + 1).c_str());
                return;
            }
        }
        std::snprintf(cityOut, cityCap, "%s", s.substr(0, sp).c_str());
        std::snprintf(mascotOut, mascotCap, "%s", tail.c_str());
    } else {
        std::snprintf(mascotOut, mascotCap, "%s", s.c_str());
    }
}
} // namespace tipoff_detail

inline void TipOff_Draw() {
    if (!g_tipoff.active) return;
    const double elapsed = ImGui::GetTime() - g_tipoff.start;
    if (elapsed < 0.0 || elapsed >= kTipOffBarSec) {
        g_tipoff.active = false;
        return;
    }

    const float inRaw  = std::clamp(static_cast<float>(elapsed / 0.30), 0.0f, 1.0f);
    const float outT   = std::clamp(static_cast<float>((kTipOffBarSec - elapsed) / 0.25), 0.0f, 1.0f);
    const float easeIn = wipe_detail::EaseOutCubic(inRaw);
    const float alpha  = std::min(inRaw * 2.0f, outT);
    const float slideY = (1.0f - easeIn) * 190.0f;

    const LineupTeam& away = g_tipoff.data.away;
    const LineupTeam& home = g_tipoff.data.home;

    if (!g_tipoffTex.loaded) {
        g_tipoffTex.loaded   = true;
        g_tipoffTex.awayLogo = Wipe_LoadTeamLogo3D(away.logoKey, away.teamName);
        g_tipoffTex.homeLogo = Wipe_LoadTeamLogo3D(home.logoKey, home.teamName);
        g_tipoffTex.logo2k27 = report_detail::Load2K27Lockup();
    }

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    if (sz.x <= 1.0f || sz.y <= 1.0f) return;
    lineup_detail::Canvas c;
    c.dl    = ImGui::GetForegroundDrawList();
    c.s     = std::min(sz.x / 1344.0f, sz.y / 756.0f);
    c.ox    = (sz.x - 1344.0f * c.s) * 0.5f;
    c.oy    = (sz.y - 756.0f * c.s) * 0.5f;
    c.alpha = alpha;
    c.font  = ImGui::GetIO().FontDefault ? ImGui::GetIO().FontDefault : ImGui::GetFont();
    lineup_detail::Canvas big = c;
    if (g_wipeNameFont) big.font = g_wipeNameFont;

    const float fullL  = -c.ox / c.s;
    const float fullR  = (sz.x - c.ox) / c.s;
    // Tip-Off Option A: raised taller matte bar with beveled metallic obsidian shield
    const float barTop  = 540.0f + slideY;
    const float barBot  = (sz.y - c.oy) / c.s + 4.0f;
    const float wingBot = 708.0f + slideY;
    const float midX    = 672.0f;
    const float ctrW    = 396.0f;
    const float ctrTopW = 344.0f;
    const float ctrL    = midX - ctrW * 0.5f;
    const float ctrR    = midX + ctrW * 0.5f;
    const float ctrTL   = midX - ctrTopW * 0.5f;
    const float ctrTR   = midX + ctrTopW * 0.5f;
    const float ctrTop  = 508.0f + slideY;
    const float ctrBot  = 720.0f + slideY;

    const ImU32 kWhite   = IM_COL32(255, 255, 255, 255);
    const ImU32 kInk     = IM_COL32(14, 16, 22, 255);
    const ImU32 kBarBg   = IM_COL32(22, 24, 30, 248);
    const ImU32 kBarDeep = IM_COL32(14, 15, 20, 252);
    const ImU32 kCtrBg   = IM_COL32(16, 18, 24, 254);
    const ImU32 kCyan    = IM_COL32(42, 212, 248, 255);
    const ImU32 kCyanHi  = IM_COL32(118, 236, 255, 255);
    const ImU32 kRed     = IM_COL32(224, 42, 42, 255);

    const ImU32 awayLine = (away.primary & 0x00FFFFFFu) ? away.primary : IM_COL32(118, 66, 188, 255);
    const ImU32 homeLine = (home.primary & 0x00FFFFFFu) ? home.primary : IM_COL32(224, 42, 42, 255);

    // Subtle top shadow behind bar to separate cleanly from court
    c.dl->AddRectFilledMultiColor(
        c.P(fullL, barTop - 26.0f), c.P(fullR, barTop),
        c.C(IM_COL32(0, 0, 0, 0)), c.C(IM_COL32(0, 0, 0, 0)),
        c.C(IM_COL32(0, 0, 0, 130)), c.C(IM_COL32(0, 0, 0, 130)));

    // Full-width matte dark lower-third wings with gradient depth
    c.dl->AddRectFilledMultiColor(
        c.P(fullL, barTop), c.P(fullR, barBot),
        c.C(kBarBg), c.C(kBarBg), c.C(kBarDeep), c.C(kBarDeep));

    // Subtle angled sheen wedges on far left/right edges
    const ImVec2 lSheen[4] = { c.P(fullL, barTop + 6.0f), c.P(fullL + 115.0f, barTop + 6.0f),
                               c.P(fullL + 58.0f, wingBot), c.P(fullL, wingBot) };
    const ImVec2 rSheen[4] = { c.P(fullR - 115.0f, barTop + 6.0f), c.P(fullR, barTop + 6.0f),
                               c.P(fullR, wingBot), c.P(fullR - 58.0f, wingBot) };
    c.dl->AddConvexPolyFilled(lSheen, 4, c.C(awayLine, 0.22f));
    c.dl->AddConvexPolyFilled(rSheen, 4, c.C(homeLine, 0.22f));

    // Crisp team-colored top hairline accents with subtle white bottom bevel
    c.dl->AddLine(c.P(fullL, barTop + 1.0f), c.P(ctrTL + 14.0f, barTop + 1.0f), c.C(awayLine, 0.96f), 3.2f * c.s);
    c.dl->AddLine(c.P(ctrTR - 14.0f, barTop + 1.0f), c.P(fullR, barTop + 1.0f), c.C(homeLine, 0.96f), 3.2f * c.s);
    c.dl->AddLine(c.P(fullL, barTop + 4.0f), c.P(ctrTL + 14.0f, barTop + 4.0f), c.C(kWhite, 0.16f), 1.0f * c.s);
    c.dl->AddLine(c.P(ctrTR - 14.0f, barTop + 4.0f), c.P(fullR, barTop + 4.0f), c.C(kWhite, 0.16f), 1.0f * c.s);
    c.dl->AddLine(c.P(fullL, wingBot), c.P(fullR, wingBot), c.C(kWhite, 0.18f), 1.2f * c.s);

    // Beveled metallic obsidian center shield (angled sides + top bevel)
    const float bevelMidY = barTop + 44.0f;
    const ImVec2 shieldOuter[6] = {
        c.P(ctrTL - 5.0f, ctrTop - 4.0f), c.P(ctrTR + 5.0f, ctrTop - 4.0f),
        c.P(ctrR + 5.0f, bevelMidY), c.P(ctrTR + 2.0f, ctrBot + 3.0f),
        c.P(ctrTL - 2.0f, ctrBot + 3.0f), c.P(ctrL - 5.0f, bevelMidY)
    };
    const ImVec2 shieldInner[6] = {
        c.P(ctrTL, ctrTop), c.P(ctrTR, ctrTop),
        c.P(ctrR, bevelMidY), c.P(ctrTR - 2.0f, ctrBot - 1.0f),
        c.P(ctrTL + 2.0f, ctrBot - 1.0f), c.P(ctrL, bevelMidY)
    };
    c.dl->AddConvexPolyFilled(shieldOuter, 6, c.C(IM_COL32(150, 162, 178, 220)));
    c.dl->AddConvexPolyFilled(shieldInner, 6, c.C(kCtrBg));
    c.dl->AddPolyline(shieldInner, 6, c.C(kWhite, 0.34f), ImDrawFlags_Closed, 1.5f * c.s);
    c.dl->AddLine(c.P(ctrTL + 12.0f, ctrTop + 3.0f), c.P(ctrTR - 12.0f, ctrTop + 3.0f), c.C(kWhite, 0.42f), 1.6f * c.s);

    // Soft radial crimson glow behind 2K27
    c.dl->AddCircleFilled(c.P(midX, ctrTop + 62.0f), 90.0f * c.s, c.C(kRed, 0.14f));
    c.dl->AddCircleFilled(c.P(midX, ctrTop + 62.0f), 54.0f * c.s, c.C(kRed, 0.22f));

    // Vibrant cyan TIP-OFF bottom banner tucked cleanly inside center shield
    const float cyanTop = ctrBot - 48.0f;
    const float cyanBot = ctrBot - 6.0f;
    const ImVec2 cyanBand[4] = {
        c.P(ctrTL + 6.0f, cyanTop), c.P(ctrTR - 6.0f, cyanTop),
        c.P(ctrTL + (ctrTopW - 14.0f), cyanBot), c.P(ctrTL + 10.0f, cyanBot)
    };
    c.dl->AddConvexPolyFilled(cyanBand, 4, c.C(kCyan));
    c.dl->AddLine(c.P(ctrTL + 6.0f, cyanTop), c.P(ctrTR - 6.0f, cyanTop), c.C(kCyanHi, 0.90f), 1.8f * c.s);

    // Real game-ready 2k27.png lockup (with fallback to NBA mark + bold 2K27 text)
    if (g_tipoffTex.logo2k27.id != 0 && g_tipoffTex.logo2k27.h > 0) {
        report_detail::Draw2K27Image(c.dl, g_tipoffTex.logo2k27,
                                     c.P(midX, ctrTop + 56.0f), (ctrTopW - 44.0f) * c.s, 84.0f * c.s, alpha);
    } else {
        const CachedTexture nbaMark = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo");
        if (nbaMark.id != 0) {
            const float nbaH = 74.0f * c.s;
            const ImVec2 markPos = c.P(midX - 102.0f, ctrTop + 56.0f);
            wipe_detail::DrawLogo(c.dl, nbaMark, markPos.x, markPos.y, nbaH, alpha);
            big.Text("2K27", midX + 30.0f, ctrTop + 18.0f, 78.0f, 1.8f, kWhite, 0.5f, ctrTopW - 102.0f, true);
        } else {
            big.Text("2K27", midX, ctrTop + 18.0f, 80.0f, 2.0f, kWhite, 0.5f, ctrTopW - 28.0f, true);
        }
    }
    c.Text(g_tipoff.arenaCache[0] ? g_tipoff.arenaCache : "NBA ARENA",
           midX, cyanTop - 32.0f, 22.0f, 2.0f, IM_COL32(226, 232, 240, 255), 0.5f, ctrTopW - 24.0f, true);
    big.Text("TIP-OFF", midX, cyanTop + 5.0f, 32.0f, 2.2f, kInk, 0.5f, ctrTopW - 36.0f, true);

    // Option A: Side-Logo Broadcast Pill Card (outer logos + aligned city/mascot + solid seed pill)
    char aCity[48], aMascot[48], hCity[48], hMascot[48];
    Wipe_SplitCityMascot(away.teamName, away.logoKey, aCity, sizeof(aCity), aMascot, sizeof(aMascot));
    Wipe_SplitCityMascot(home.teamName, home.logoKey, hCity, sizeof(hCity), hMascot, sizeof(hMascot));

    const float aTextX = 212.0f;
    const float hTextX = 1132.0f;
    if (aCity[0]) c.Text(aCity, aTextX, barTop + 26.0f, 22.0f, 2.0f, IM_COL32(210, 218, 230, 255), 0.0f, 290.0f, true);
    big.Text(aMascot, aTextX, barTop + 52.0f, 54.0f, 1.4f, kWhite, 0.0f, 300.0f, true);
    if (hCity[0]) c.Text(hCity, hTextX, barTop + 26.0f, 22.0f, 2.0f, IM_COL32(210, 218, 230, 255), 1.0f, 290.0f, true);
    big.Text(hMascot, hTextX, barTop + 52.0f, 54.0f, 1.4f, kWhite, 1.0f, 300.0f, true);

    auto drawSeedPill = [&](const SbAssocTeam& at, ImU32 badgeCol, float xAnchor, bool rightAlign) {
        if (!g_assoc.valid || !at.valid) return;
        const int rk = (at.seed > 0) ? at.seed : at.confRank;
        const char* confStr = (at.conf == 0) ? "EAST" : ((at.conf == 1) ? "WEST" : "");
        char seedTxt[12], detailTxt[48];
        if (rk > 0) std::snprintf(seedTxt, sizeof(seedTxt), "#%d", rk);
        else seedTxt[0] = '\0';
        if (at.l10W >= 0 && at.l10L >= 0) {
            std::snprintf(detailTxt, sizeof(detailTxt), "L10 %d-%d%s%s", at.l10W, at.l10L, confStr[0] ? "  " : "", confStr);
        } else if (confStr[0]) {
            std::snprintf(detailTxt, sizeof(detailTxt), "%s", confStr);
        } else {
            detailTxt[0] = '\0';
        }
        if (!seedTxt[0] && !detailTxt[0]) return;

        ImFont* pf = c.font ? c.font : ImGui::GetFont();
        const float pFs = 21.0f * c.s;
        const float bW  = seedTxt[0] ? (pf->CalcTextSizeA(pFs, FLT_MAX, 0.0f, seedTxt).x + 18.0f * c.s) : 0.0f;
        const float dW  = detailTxt[0] ? (pf->CalcTextSizeA(pFs, FLT_MAX, 0.0f, detailTxt).x + 22.0f * c.s) : 0.0f;
        const float pH  = 31.0f * c.s;
        const float totW = bW + dW;
        const ImVec2 base = c.P(xAnchor, barTop + 114.0f);
        const float px0 = rightAlign ? (base.x - totW) : base.x;
        const float py0 = base.y;

        c.dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + totW, py0 + pH), c.C(IM_COL32(18, 22, 30, 240)), 5.0f * c.s);
        c.dl->AddRect(ImVec2(px0, py0), ImVec2(px0 + totW, py0 + pH), c.C(IM_COL32(255, 255, 255, 58)), 5.0f * c.s, 0, 1.0f * c.s);
        if (bW > 0.0f) {
            c.dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + bW, py0 + pH), c.C(badgeCol), 5.0f * c.s, ImDrawFlags_RoundCornersLeft);
            const ImVec2 ssz = pf->CalcTextSizeA(pFs, FLT_MAX, 0.0f, seedTxt);
            c.dl->AddText(pf, pFs, ImVec2(px0 + (bW - ssz.x) * 0.5f, py0 + (pH - ssz.y) * 0.5f), c.C(kWhite), seedTxt);
        }
        if (dW > 0.0f) {
            const ImVec2 dsz = pf->CalcTextSizeA(pFs, FLT_MAX, 0.0f, detailTxt);
            c.dl->AddText(pf, pFs, ImVec2(px0 + bW + 10.0f * c.s, py0 + (pH - dsz.y) * 0.5f), c.C(IM_COL32(236, 240, 246, 255)), detailTxt);
        }
    };
    drawSeedPill(g_assoc.away, awayLine, aTextX, false);
    drawSeedPill(g_assoc.home, homeLine, hTextX, true);

    // Outer team logos framed right on the wing edges
    const float logoSz = 162.0f * c.s;
    const ImVec2 lc = c.P(110.0f, barTop + 80.0f);
    const ImVec2 rc = c.P(1234.0f, barTop + 80.0f);
    if (g_tipoffTex.awayLogo.id != 0) {
        wipe_detail::DrawLogoNormalized(c.dl, g_tipoffTex.awayLogo, lc.x, lc.y, logoSz, alpha);
    }
    if (g_tipoffTex.homeLogo.id != 0) {
        wipe_detail::DrawLogoNormalized(c.dl, g_tipoffTex.homeLogo, rc.x, rc.y, logoSz, alpha);
    }
}