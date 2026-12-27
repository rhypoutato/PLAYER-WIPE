#pragma once
// Custom 2K27 PLAYER MATCHUP Title Card (plays right before Starting Five)
// Flow: 0.4s delay -> PLAYER MATCHUP (2.8s) -> Starting Five -> Tip-off / Game
#include "halftime_report.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

static constexpr double kTitleCardDelay = 0.40;
static constexpr double kTitleCardSec   = 3.20; // 0.40s delay + 2.80s visible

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
    CachedTexture awayStar{};
    CachedTexture homeStar{};
    int           awayStarIdx = 0;
    int           homeStarIdx = 0;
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

inline CachedTexture LoadBestStarPortrait(const LineupTeam& team, int& outIdx) {
    // Sort starter indices by descending live OVR (stable tie-breaker by slot order)
    int order[5] = { 0, 1, 2, 3, 4 };
    for (int i = 0; i < 4; ++i) {
        for (int j = i + 1; j < 5; ++j) {
            if (team.players[order[j]].ovr > team.players[order[i]].ovr) {
                std::swap(order[i], order[j]);
            }
        }
    }
    // Primary: playerwipe/ PNG folder (big transparent cutouts)
    for (int k = 0; k < 5; ++k) {
        const int idx = order[k];
        const LineupPlayer& p = team.players[idx];
        CachedTexture pic = Wipe_GetPortrait(kPwipeDir, kPwipeDirAlt, p.portraitKey, "pm");
        if (pic.id == 0 && p.portraitId != 0) {
            char idKey[16];
            std::snprintf(idKey, sizeof(idKey), "%u", static_cast<unsigned>(p.portraitId));
            pic = Wipe_GetPortrait(kPwipeDir, kPwipeDirAlt, idKey, "pmid");
        }
        if (pic.id != 0) {
            outIdx = idx;
            return pic;
        }
    }
    // Fallback: starting5/ folder if playerwipe/ had no match
    for (int k = 0; k < 5; ++k) {
        const int idx = order[k];
        const LineupPlayer& p = team.players[idx];
        CachedTexture pic = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, p.portraitKey, "pm5");
        if (pic.id != 0) {
            outIdx = idx;
            return pic;
        }
    }
    outIdx = order[0];
    return {};
}

inline void FormatRowPlayer(const LineupPlayer& p, char* numOut, size_t numCap, char* nameOut, size_t nameCap) {
    lineup_detail::ExtractDigits(p.posNum, numOut, numCap);
    char lastUp[32];
    lineup_detail::UpperCopy(lastUp, sizeof(lastUp), p.lastName);
    const char fi = p.firstName[0] ? static_cast<char>(std::toupper(static_cast<unsigned char>(p.firstName[0]))) : '\0';
    if (fi) std::snprintf(nameOut, nameCap, "%c. %s", fi, lastUp);
    else    std::snprintf(nameOut, nameCap, "%s", lastUp);
}

inline void DrawStarPortrait(const lineup_detail::Canvas& c, const CachedTexture& pic,
                             float boxX, float boxY, float boxW, float boxH, float alpha) {
    if (pic.id == 0 || alpha <= 0.01f) return;
    const float imgAsp = static_cast<float>(pic.w) / static_cast<float>(pic.h);
    // Fit height cleanly, centered horizontally, anchored to bottom of box (flush with panel top)
    float drawH = boxH;
    float drawW = drawH * imgAsp;
    if (drawW > boxW) {
        drawW = boxW;
        drawH = drawW / imgAsp;
    }
    const float dx = boxX + (boxW - drawW) * 0.5f;
    const float dy = boxY + (boxH - drawH);
    c.dl->AddImage((ImTextureID)(uintptr_t)pic.id,
                   c.P(dx, dy), c.P(dx + drawW, dy + drawH),
                   ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
                   wipe_detail::WithAlpha(lineup_detail::kWhite, alpha));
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
    // Slight pre-reveal delay so tip-off camera/intro settles first
    if (elapsed < kTitleCardDelay) return;

    const float visElapsed = static_cast<float>(elapsed - kTitleCardDelay);
    const float visTotal   = static_cast<float>(kTitleCardSec - kTitleCardDelay);
    const float inT   = std::min(visElapsed / 0.24f, 1.0f);
    const float outT  = std::min((visTotal - visElapsed) / 0.22f, 1.0f);
    const float alpha = std::max(0.0f, std::min(inT, outT));
    const float ease  = wipe_detail::EaseOutCubic(inT);

    const LineupTeam& away = g_title.lineupData.away;
    const LineupTeam& home = g_title.lineupData.home;

    if (!g_titleTex.loaded) {
        g_titleTex.loaded   = true;
        g_titleTex.awayLogo = Wipe_LoadTeamLogo(away.logoKey, away.teamName);
        g_titleTex.homeLogo = Wipe_LoadTeamLogo(home.logoKey, home.teamName);
        g_titleTex.nba      = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo");
        g_titleTex.awayStar = title_detail::LoadBestStarPortrait(away, g_titleTex.awayStarIdx);
        g_titleTex.homeStar = title_detail::LoadBestStarPortrait(home, g_titleTex.homeStarIdx);
    }

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    lineup_detail::Canvas c;
    c.dl    = ImGui::GetForegroundDrawList();
    c.font  = g_wipeNarrowFont ? g_wipeNarrowFont : ImGui::GetFont();
    c.s     = std::min(sz.x / 1344.0f, sz.y / 756.0f);
    c.ox    = (sz.x - 1344.0f * c.s) * 0.5f;
    c.oy    = (sz.y - 756.0f * c.s) * 0.5f;
    c.alpha = alpha;

    lineup_detail::Canvas wide = c;
    if (g_sbWideFont) wide.font = g_sbWideFont;
    else if (g_wipeNameFont) wide.font = g_wipeNameFont;

    lineup_detail::Canvas cond = c;
    if (g_sbCondFont) cond.font = g_sbCondFont;

    // Subtle translucent arena vignette so the live court shows cleanly behind the stars
    c.dl->AddRectFilledMultiColor(
        ImVec2(0, 0), sz,
        wipe_detail::WithAlpha(IM_COL32(8, 10, 14, 24), alpha),
        wipe_detail::WithAlpha(IM_COL32(8, 10, 14, 24), alpha),
        wipe_detail::WithAlpha(IM_COL32(8, 10, 14, 130), alpha),
        wipe_detail::WithAlpha(IM_COL32(8, 10, 14, 130), alpha)
    );

    const ImU32 awayCol = away.primary ? away.primary : IM_COL32(134, 0, 56, 255);
    const ImU32 homeCol = home.primary ? home.primary : IM_COL32(29, 66, 138, 255);
    const ImU32 awayAcc = away.secondary ? away.secondary : IM_COL32(253, 187, 48, 255);
    const ImU32 homeAcc = home.secondary ? home.secondary : IM_COL32(200, 16, 46, 255);

    // Panel coordinates (1344x756)
    const float panX   = 112.0f;
    const float panW   = 1120.0f;
    const float hdrY   = 388.0f + (1.0f - ease) * 42.0f;
    const float hdrH   = 48.0f;
    const float bodyY  = hdrY + hdrH;
    const float bodyH  = 236.0f;
    const float footY  = bodyY + bodyH;
    const float footH  = 34.0f;
    const float wingW  = 264.0f;
    const float midX   = panX + wingW;
    const float midW   = panW - wingW * 2.0f; // 592.0f

    // 1. TWO BIG highest-OVR star portraits rising behind the top edge of the panel
    const float starSlide = (1.0f - ease) * 65.0f;
    c.dl->PushClipRect(c.P(0.0f, 0.0f), c.P(1344.0f, hdrY + 2.0f), true);
    title_detail::DrawStarPortrait(c, g_titleTex.awayStar, 210.0f - starSlide, 30.0f, 430.0f, hdrY - 26.0f, alpha);
    title_detail::DrawStarPortrait(c, g_titleTex.homeStar, 704.0f + starSlide, 30.0f, 430.0f, hdrY - 26.0f, alpha);
    c.dl->PopClipRect();

    // 2. Main panel shell
    c.dl->AddRectFilled(c.P(panX, bodyY), c.P(panX + panW, bodyY + bodyH), c.C(IM_COL32(14, 17, 23, 246)));

    // 3. Left team wing (away)
    c.dl->AddRectFilledMultiColor(
        c.P(panX, bodyY), c.P(midX, bodyY + bodyH),
        c.C(title_detail::MixRgb(awayCol, lineup_detail::kWhite, 0.08f), 0.96f),
        c.C(title_detail::ScaleRgb(awayCol, 0.72f), 0.96f),
        c.C(title_detail::ScaleRgb(awayCol, 0.44f), 0.98f),
        c.C(title_detail::ScaleRgb(awayCol, 0.62f), 0.98f)
    );
    // Accent bottom-left diagonal stripe on away wing
    const ImVec2 aTri[3] = { c.P(panX, bodyY + bodyH - 52.0f), c.P(panX + 52.0f, bodyY + bodyH), c.P(panX, bodyY + bodyH) };
    c.dl->AddConvexPolyFilled(aTri, 3, c.C(awayAcc, 0.90f));
    if (g_titleTex.awayLogo.id != 0) {
        wipe_detail::DrawLogo(c.dl, g_titleTex.awayLogo,
                              c.P(panX + wingW * 0.50f, bodyY + 96.0f).x,
                              c.P(panX + wingW * 0.50f, bodyY + 96.0f).y,
                              142.0f * c.s, alpha);
    }
    char awayUp[48];
    lineup_detail::UpperCopy(awayUp, sizeof(awayUp), away.teamName);
    wide.Text(awayUp, panX + wingW * 0.50f, bodyY + 188.0f, 22.0f, 0.8f,
              lineup_detail::OnColor(awayCol), 0.5f, wingW - 24.0f, true);

    // 4. Right team wing (home)
    const float rWingX = panX + panW - wingW;
    c.dl->AddRectFilledMultiColor(
        c.P(rWingX, bodyY), c.P(panX + panW, bodyY + bodyH),
        c.C(title_detail::ScaleRgb(homeCol, 0.72f), 0.96f),
        c.C(title_detail::MixRgb(homeCol, lineup_detail::kWhite, 0.08f), 0.96f),
        c.C(title_detail::ScaleRgb(homeCol, 0.62f), 0.98f),
        c.C(title_detail::ScaleRgb(homeCol, 0.44f), 0.98f)
    );
    const ImVec2 hTri[3] = { c.P(panX + panW, bodyY + bodyH - 52.0f), c.P(panX + panW - 52.0f, bodyY + bodyH), c.P(panX + panW, bodyY + bodyH) };
    c.dl->AddConvexPolyFilled(hTri, 3, c.C(homeAcc, 0.90f));
    if (g_titleTex.homeLogo.id != 0) {
        wipe_detail::DrawLogo(c.dl, g_titleTex.homeLogo,
                              c.P(rWingX + wingW * 0.50f, bodyY + 96.0f).x,
                              c.P(rWingX + wingW * 0.50f, bodyY + 96.0f).y,
                              142.0f * c.s, alpha);
    }
    char homeUp[48];
    lineup_detail::UpperCopy(homeUp, sizeof(homeUp), home.teamName);
    wide.Text(homeUp, rWingX + wingW * 0.50f, bodyY + 188.0f, 22.0f, 0.8f,
              lineup_detail::OnColor(homeCol), 0.5f, wingW - 24.0f, true);

    // 5. Center 5-row PLAYER MATCHUP table
    static const char* const kPos[5] = { "PG", "SG", "SF", "PF", "C" };
    const float rowH = bodyH / 5.0f;
    const float cx = midX + midW * 0.50f;
    for (int i = 0; i < 5; ++i) {
        const float ry = bodyY + i * rowH;
        if (i % 2 == 1) {
            c.dl->AddRectFilled(c.P(midX + 6.0f, ry), c.P(midX + midW - 6.0f, ry + rowH),
                                c.C(IM_COL32(255, 255, 255, 10)));
        }
        if (i > 0) {
            c.dl->AddLine(c.P(midX + 14.0f, ry), c.P(midX + midW - 14.0f, ry),
                          c.C(lineup_detail::kWhite, 0.12f), 1.0f * c.s);
        }
        char aNum[8], aName[40], hNum[8], hName[40], aTag[12], hTag[12];
        title_detail::FormatRowPlayer(away.players[i], aNum, sizeof(aNum), aName, sizeof(aName));
        title_detail::FormatRowPlayer(home.players[i], hNum, sizeof(hNum), hName, sizeof(hName));
        std::snprintf(aTag, sizeof(aTag), "#%s", aNum[0] ? aNum : "-");
        std::snprintf(hTag, sizeof(hTag), "#%s", hNum[0] ? hNum : "-");

        // Away side: #NUM  F. LAST (left-aligned near midX)
        cond.Text(aTag, midX + 20.0f, ry + 13.0f, 19.0f, 0.4f, awayAcc, 0.0f, 44.0f, true);
        cond.Text(aName, midX + 66.0f, ry + 13.0f, 20.0f, 0.4f, lineup_detail::kWhite, 0.0f, 196.0f, true);

        // Center position badge (PG/SG/SF/PF/C)
        wide.Text(kPos[i], cx, ry + 15.0f, 16.0f, 0.6f, IM_COL32(204, 210, 224, 235), 0.5f, 48.0f, true);

        // Home side: #NUM  F. LAST
        cond.Text(hTag, cx + 38.0f, ry + 13.0f, 19.0f, 0.4f, homeAcc, 0.0f, 44.0f, true);
        cond.Text(hName, cx + 84.0f, ry + 13.0f, 20.0f, 0.4f, lineup_detail::kWhite, 0.0f, 196.0f, true);
    }

    // 6. Metallic silver-white top header bar: [AWAY LOGO]  PLAYER MATCHUP  [HOME LOGO]
    c.dl->AddRectFilledMultiColor(
        c.P(panX, hdrY), c.P(panX + panW, bodyY),
        c.C(IM_COL32(242, 245, 250, 255)), c.C(IM_COL32(252, 253, 255, 255)),
        c.C(IM_COL32(198, 204, 214, 255)), c.C(IM_COL32(188, 194, 206, 255))
    );
    wide.Text("PLAYER MATCHUP", panX + panW * 0.50f, hdrY + 10.0f, 29.0f, 2.0f,
              IM_COL32(16, 18, 24, 255), 0.5f, midW - 40.0f, true);
    if (g_titleTex.awayLogo.id != 0) {
        wipe_detail::DrawLogo(c.dl, g_titleTex.awayLogo,
                              c.P(midX + 34.0f, hdrY + hdrH * 0.50f).x,
                              c.P(midX + 34.0f, hdrY + hdrH * 0.50f).y,
                              34.0f * c.s, alpha);
    }
    if (g_titleTex.homeLogo.id != 0) {
        wipe_detail::DrawLogo(c.dl, g_titleTex.homeLogo,
                              c.P(midX + midW - 34.0f, hdrY + hdrH * 0.50f).x,
                              c.P(midX + midW - 34.0f, hdrY + hdrH * 0.50f).y,
                              34.0f * c.s, alpha);
    }

    // 7. Bottom bar: [2K27 badge]  ARENA NAME
    c.dl->AddRectFilled(c.P(panX, footY), c.P(panX + panW, footY + footH), c.C(IM_COL32(14, 17, 23, 248)));
    const float badgeW = 112.0f;
    const float badgeX = midX;
    c.dl->AddRectFilled(c.P(badgeX, footY), c.P(badgeX + badgeW, footY + footH), c.C(IM_COL32(218, 24, 38, 255)));
    if (g_titleTex.nba.id != 0) {
        wipe_detail::DrawLogo(c.dl, g_titleTex.nba,
                              c.P(badgeX + 18.0f, footY + footH * 0.50f).x,
                              c.P(badgeX + 18.0f, footY + footH * 0.50f).y,
                              22.0f * c.s, alpha);
    }
    wide.Text("2K27", badgeX + 66.0f, footY + 7.0f, 19.0f, 0.8f, lineup_detail::kWhite, 0.5f, 76.0f, true);
    const char* arena = title_detail::LookupArena(home.teamName, home.logoKey);
    cond.Text(arena, badgeX + badgeW + 18.0f, footY + 8.0f, 18.0f, 0.8f,
              IM_COL32(226, 230, 238, 235), 0.0f, midW - badgeW - 28.0f, false);

    // Crisp outer border around the whole matchup card
    c.dl->AddRect(c.P(panX, hdrY), c.P(panX + panW, footY + footH), c.C(lineup_detail::kWhite, 0.30f), 0.0f, 0, 1.5f * c.s);
}

// =========================================================================
// TIP-OFF BAR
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

    // Bold Option A NBA + 2K27 lockup + tracked arena + bold dark TIP-OFF tag on cyan
    {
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

    // City + bold upright mascot names on left (away) and right (home) wings
    char aCity[48], aMascot[48], hCity[48], hMascot[48];
    Wipe_SplitCityMascot(away.teamName, away.logoKey, aCity, sizeof(aCity), aMascot, sizeof(aMascot));
    Wipe_SplitCityMascot(home.teamName, home.logoKey, hCity, sizeof(hCity), hMascot, sizeof(hMascot));

    const float aCx = 258.0f;
    const float hCx = 1086.0f;
    if (aCity[0]) c.Text(aCity, aCx, barTop + 28.0f, 26.0f, 2.2f, IM_COL32(226, 232, 240, 255), 0.5f, 380.0f, true);
    big.Text(aMascot, aCx, barTop + 62.0f, 68.0f, 1.6f, kWhite, 0.5f, 410.0f, true);
    if (hCity[0]) c.Text(hCity, hCx, barTop + 28.0f, 26.0f, 2.2f, IM_COL32(226, 232, 240, 255), 0.5f, 380.0f, true);
    big.Text(hMascot, hCx, barTop + 62.0f, 68.0f, 1.6f, kWhite, 0.5f, 410.0f, true);

    // Much bigger overlapping 3D team logos, auto-equalized visually, ZERO black circle behind them
    const float logoSz = 246.0f * c.s;
    const ImVec2 lc = c.P(aCx, barTop - 64.0f);
    const ImVec2 rc = c.P(hCx, barTop - 64.0f);
    if (g_tipoffTex.awayLogo.id != 0) {
        wipe_detail::DrawLogoNormalized(c.dl, g_tipoffTex.awayLogo, lc.x, lc.y, logoSz, alpha);
    }
    if (g_tipoffTex.homeLogo.id != 0) {
        wipe_detail::DrawLogoNormalized(c.dl, g_tipoffTex.homeLogo, rc.x, rc.y, logoSz, alpha);
    }
}