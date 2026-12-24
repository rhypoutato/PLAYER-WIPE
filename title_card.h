#pragma once
// Custom 2K27 Matchup Titlecard (plays right before Starting Five)
// Flow: Titlecard (~3.2s) -> Starting Five (away/home) -> Pregame ritual -> Tip-off / Game
#include "end_quarter.h"

static constexpr double kTitleCardSec = 3.2;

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
    g_titleTex        = {};
    g_title.lineupData = data;
    g_title.hold      = hold;
    g_title.start     = ImGui::GetTime();
    g_title.active    = true;
    Lineup_Dismiss();
}

inline void TitleCard_Dismiss() { g_title.active = false; }

namespace title_detail {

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

inline void DrawWingLogo(ImDrawList* dl, const CachedTexture& logo, float cx, float cy,
                         float size, float alpha) {
    if (logo.id != 0) wipe_detail::DrawLogo(dl, logo, cx, cy, size, alpha);
}

} // namespace title_detail

inline void TitleCard_Draw() {
    if (!g_title.active) return;
    const double elapsed = ImGui::GetTime() - g_title.start;
    if (elapsed < 0.0 || elapsed >= kTitleCardSec) {
        // Seamlessly transition straight into Starting Five
        g_title.active = false;
        Lineup_Trigger(g_title.lineupData, g_title.hold);
        return;
    }

    const float inT   = std::min(static_cast<float>(elapsed / 0.34), 1.0f);
    const float outT  = std::min(static_cast<float>((kTitleCardSec - elapsed) / 0.24), 1.0f);
    const float eIn   = wipe_detail::EaseOutCubic(inT);
    const float alpha = std::max(0.0f, std::min(inT * 1.4f, outT));
    // Keep solid black backdrop opaque across the handoff into Starting Five
    const float bgA   = (elapsed < 0.22) ? eIn : 1.0f;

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

    ImU32 awayCol = 0, homeCol = 0;
    title_detail::PickMatchupColors(away, home, awayCol, homeCol);
    const ImU32 kWhite = IM_COL32(255, 255, 255, 255);
    const ImU32 kMuted = IM_COL32(204, 210, 222, 255);

    const float fullL = -c.ox / c.s;
    const float fullR = (sz.x - c.ox) / c.s;
    const float fullT = -c.oy / c.s;
    const float fullB = (sz.y - c.oy) / c.s;

    // Pure solid obsidian/black auto-background so nothing behind peeks through
    c.dl->AddRectFilled(ImVec2(0, 0), sz, wipe_detail::WithAlpha(IM_COL32(10, 11, 14, 255), bgA));

    const float slideW = (1.0f - eIn) * 260.0f;

    // Left (away) diagonal team-color wing + crisp razor accent stripe
    const ImU32 aBase = away.primary ? away.primary : awayCol;
    const ImU32 hBase = home.primary ? home.primary : homeCol;
    const ImVec2 lWing[4] = {
        c.P(fullL - slideW, fullT),
        c.P(375.0f - slideW, fullT),
        c.P(215.0f - slideW, fullB),
        c.P(fullL - slideW, fullB)
    };
    c.dl->AddConvexPolyFilled(lWing, 4, c.C(aBase, 0.96f));
    const ImVec2 lEdge[4] = {
        c.P(375.0f - slideW, fullT),
        c.P(394.0f - slideW, fullT),
        c.P(234.0f - slideW, fullB),
        c.P(215.0f - slideW, fullB)
    };
    c.dl->AddConvexPolyFilled(lEdge, 4, c.C(awayCol));

    // Right (home) diagonal team-color wing + crisp razor accent stripe
    const ImVec2 rWing[4] = {
        c.P(969.0f + slideW, fullT),
        c.P(fullR + slideW, fullT),
        c.P(fullR + slideW, fullB),
        c.P(1129.0f + slideW, fullB)
    };
    c.dl->AddConvexPolyFilled(rWing, 4, c.C(hBase, 0.96f));
    const ImVec2 rEdge[4] = {
        c.P(950.0f + slideW, fullT),
        c.P(969.0f + slideW, fullT),
        c.P(1129.0f + slideW, fullB),
        c.P(1110.0f + slideW, fullB)
    };
    c.dl->AddConvexPolyFilled(rEdge, 4, c.C(homeCol));

    // Real team logos inside both wings
    title_detail::DrawWingLogo(c.dl, g_titleTex.awayLogo, c.P(168.0f - slideW * 0.5f, 378.0f).x,
                               c.P(168.0f - slideW * 0.5f, 378.0f).y, 260.0f * c.s, alpha);
    title_detail::DrawWingLogo(c.dl, g_titleTex.homeLogo, c.P(1176.0f + slideW * 0.5f, 378.0f).x,
                               c.P(1176.0f + slideW * 0.5f, 378.0f).y, 260.0f * c.s, alpha);

    // Subtle hairline outer broadcast frame + corner ticks
    c.dl->AddRect(c.P(30, 26), c.P(1314, 730), c.C(kWhite, 0.14f), 0.0f, 0, 1.0f * c.s);
    // Top-left / bottom-left ticks (away color)
    c.dl->AddLine(c.P(30, 26), c.P(74, 26), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(30, 26), c.P(30, 62), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(30, 730), c.P(74, 730), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(30, 694), c.P(30, 730), c.C(awayCol), 3.0f * c.s);
    // Top-right / bottom-right ticks (home color)
    c.dl->AddLine(c.P(1270, 26), c.P(1314, 26), c.C(homeCol), 3.0f * c.s);
    c.dl->AddLine(c.P(1314, 26), c.P(1314, 62), c.C(homeCol), 3.0f * c.s);
    c.dl->AddLine(c.P(1270, 730), c.P(1314, 730), c.C(homeCol), 3.0f * c.s);
    c.dl->AddLine(c.P(1314, 694), c.P(1314, 730), c.C(homeCol), 3.0f * c.s);

    // Subtle upward float for center content
    const float rise = (1.0f - eIn) * 24.0f;

    // Centered frosted dark pill with NBA 2K27 lockup
    const float pillW = 248.0f, pillH = 62.0f, pillY = 238.0f + rise;
    c.dl->AddRectFilled(c.P(672.0f - pillW * 0.5f, pillY), c.P(672.0f + pillW * 0.5f, pillY + pillH),
                        c.C(IM_COL32(28, 32, 40, 245)), 31.0f * c.s);
    c.dl->AddRect(c.P(672.0f - pillW * 0.5f, pillY), c.P(672.0f + pillW * 0.5f, pillY + pillH),
                  c.C(kWhite, 0.24f), 31.0f * c.s, 0, 1.5f * c.s);
    report_detail::DrawLogoLockup(c, big, g_titleTex.nba, 672.0f, pillY + pillH * 0.5f, 44.0f, alpha);

    // Bold italic AWAY @ HOME headline
    char awayMascot[32], homeMascot[32], matchup[96];
    report_detail::MakeMascot(away.teamName, away.logoKey, awayMascot, sizeof(awayMascot));
    report_detail::MakeMascot(home.teamName, home.logoKey, homeMascot, sizeof(homeMascot));
    std::snprintf(matchup, sizeof(matchup), "%s  @  %s", awayMascot, homeMascot);
    big.Text(matchup, 672.0f, 324.0f + rise, 92.0f, 1.5f, kWhite, 0.5f, 680.0f, true);

    // Dual-tone team divider bar
    const float divY = 442.0f + rise;
    c.dl->AddRectFilled(c.P(462.0f, divY), c.P(672.0f, divY + 4.0f), c.C(awayCol));
    c.dl->AddRectFilled(c.P(672.0f, divY), c.P(882.0f, divY + 4.0f), c.C(homeCol));

    // Arena subtitle keyed from home team
    const char* arena = title_detail::LookupArena(home.teamName, home.logoKey);
    c.Text(arena, 672.0f, 464.0f + rise, 26.0f, 1.6f, kMuted, 0.5f, 660.0f, false);

    // Diagonal wipe flash sweep on entry (first 0.30s)
    if (elapsed < 0.30) {
        const float wt = wipe_detail::EaseOutCubic(static_cast<float>(elapsed / 0.30));
        const float wx = -260.0f + wt * 1860.0f;
        const ImVec2 sweep[4] = {
            c.P(wx - 70.0f, fullT), c.P(wx + 24.0f, fullT),
            c.P(wx - 110.0f, fullB), c.P(wx - 204.0f, fullB)
        };
        c.dl->AddConvexPolyFilled(sweep, 4, wipe_detail::WithAlpha(awayCol, (1.0f - wt) * 0.55f));
    }
}
