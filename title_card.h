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
    const ImU32 kWhite = IM_COL32(255, 255, 255, 255);
    const ImU32 kSilver = IM_COL32(215, 222, 232, 255);

    const float fullL = -c.ox / c.s;
    const float fullR = (sz.x - c.ox) / c.s;
    const float fullT = -c.oy / c.s;
    const float fullB = (sz.y - c.oy) / c.s;

    // Frame-0 pure solid obsidian/black backdrop (zero translucent flash)
    c.dl->AddRectFilled(ImVec2(0, 0), sz, IM_COL32(10, 11, 14, 255));

    const float slideW = (1.0f - eIn) * 260.0f;
    const ImU32 aBase = away.primary ? away.primary : awayCol;
    const ImU32 hBase = home.primary ? home.primary : homeCol;

    // Left (away) multi-layered diagonal wing + bold inner slash
    const ImVec2 lWing[4] = { c.P(fullL - slideW, fullT), c.P(372.0f - slideW, fullT),
                              c.P(210.0f - slideW, fullB), c.P(fullL - slideW, fullB) };
    c.dl->AddConvexPolyFilled(lWing, 4, c.C(aBase));
    const ImVec2 lShade1[4] = { c.P(238.0f - slideW, fullT), c.P(298.0f - slideW, fullT),
                                c.P(136.0f - slideW, fullB), c.P(76.0f - slideW, fullB) };
    c.dl->AddConvexPolyFilled(lShade1, 4, c.C(title_detail::ScaleRgb(aBase, 1.18f), 0.35f));
    const ImVec2 lShade2[4] = { c.P(312.0f - slideW, fullT), c.P(344.0f - slideW, fullT),
                                c.P(182.0f - slideW, fullB), c.P(150.0f - slideW, fullB) };
    c.dl->AddConvexPolyFilled(lShade2, 4, c.C(title_detail::ScaleRgb(aBase, 0.72f), 0.55f));
    const ImVec2 lSlash[4] = { c.P(368.0f - slideW, fullT), c.P(394.0f - slideW, fullT),
                               c.P(232.0f - slideW, fullB), c.P(206.0f - slideW, fullB) };
    c.dl->AddConvexPolyFilled(lSlash, 4, c.C(awayCol));

    // Right (home) multi-layered diagonal wing + bold inner slash
    const ImVec2 rWing[4] = { c.P(972.0f + slideW, fullT), c.P(fullR + slideW, fullT),
                              c.P(fullR + slideW, fullB), c.P(1134.0f + slideW, fullB) };
    c.dl->AddConvexPolyFilled(rWing, 4, c.C(hBase));
    const ImVec2 rShade1[4] = { c.P(1046.0f + slideW, fullT), c.P(1106.0f + slideW, fullT),
                                c.P(1268.0f + slideW, fullB), c.P(1208.0f + slideW, fullB) };
    c.dl->AddConvexPolyFilled(rShade1, 4, c.C(title_detail::ScaleRgb(hBase, 1.18f), 0.35f));
    const ImVec2 rShade2[4] = { c.P(1000.0f + slideW, fullT), c.P(1032.0f + slideW, fullT),
                                c.P(1194.0f + slideW, fullB), c.P(1162.0f + slideW, fullB) };
    c.dl->AddConvexPolyFilled(rShade2, 4, c.C(title_detail::ScaleRgb(hBase, 0.72f), 0.55f));
    const ImVec2 rSlash[4] = { c.P(950.0f + slideW, fullT), c.P(976.0f + slideW, fullT),
                               c.P(1138.0f + slideW, fullB), c.P(1112.0f + slideW, fullB) };
    c.dl->AddConvexPolyFilled(rSlash, 4, c.C(homeCol));

    // Larger cropped edge-bleed team logos clipped neatly to left/right zones
    if (g_titleTex.awayLogo.id != 0) {
        c.dl->PushClipRect(c.P(fullL, fullT), c.P(372.0f - slideW, fullB), true);
        wipe_detail::DrawLogo(c.dl, g_titleTex.awayLogo,
                              c.P(132.0f - slideW * 0.5f, 378.0f).x,
                              c.P(132.0f - slideW * 0.5f, 378.0f).y, 355.0f * c.s, alpha);
        c.dl->PopClipRect();
    }
    if (g_titleTex.homeLogo.id != 0) {
        c.dl->PushClipRect(c.P(972.0f + slideW, fullT), c.P(fullR, fullB), true);
        wipe_detail::DrawLogo(c.dl, g_titleTex.homeLogo,
                              c.P(1212.0f + slideW * 0.5f, 378.0f).x,
                              c.P(1212.0f + slideW * 0.5f, 378.0f).y, 355.0f * c.s, alpha);
        c.dl->PopClipRect();
    }

    // Crisp hairline outer frame + corner ticks + 5-bar micro tick clusters
    c.dl->AddRect(c.P(30, 26), c.P(1314, 730), c.C(kWhite, 0.14f), 0.0f, 0, 1.0f * c.s);
    c.dl->AddLine(c.P(30, 26), c.P(74, 26), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(30, 26), c.P(30, 62), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(30, 730), c.P(74, 730), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(30, 694), c.P(30, 730), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(1270, 26), c.P(1314, 26), c.C(homeCol), 3.0f * c.s);
    c.dl->AddLine(c.P(1314, 26), c.P(1314, 62), c.C(homeCol), 3.0f * c.s);
    c.dl->AddLine(c.P(1270, 730), c.P(1314, 730), c.C(homeCol), 3.0f * c.s);
    c.dl->AddLine(c.P(1314, 694), c.P(1314, 730), c.C(homeCol), 3.0f * c.s);
    for (int i = 0; i < 5; ++i) {
        c.dl->AddLine(c.P(984.0f + i * 7.0f, 34.0f), c.P(984.0f + i * 7.0f, 44.0f), c.C(kWhite, 0.35f), 1.5f * c.s);
        c.dl->AddLine(c.P(324.0f + i * 7.0f, 712.0f), c.P(324.0f + i * 7.0f, 722.0f), c.C(kWhite, 0.35f), 1.5f * c.s);
    }

    const float rise = (1.0f - eIn) * 24.0f;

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
    big.Text(matchup, 672.0f, 322.0f + rise, 106.0f, 0.6f, kWhite, 0.5f, 690.0f, true);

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
        const ImVec2 sweep[4] = { c.P(wx - 72.0f, fullT), c.P(wx + 22.0f, fullT),
                                  c.P(wx - 112.0f, fullB), c.P(wx - 206.0f, fullB) };
        c.dl->AddConvexPolyFilled(sweep, 4, wipe_detail::WithAlpha(awayCol, (1.0f - wt) * 0.52f));
    }
}
