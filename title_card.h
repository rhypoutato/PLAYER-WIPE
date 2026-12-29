#pragma once
// Custom 2K27 Pregame Overlays: v27.22 flow
// Flow: VS Title Card (TipOff_*) -> PLAYER MATCHUP (TitleCard_*) -> STARTING 5 (Lineup_*) -> Tip-off
#include "halftime_report.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

static constexpr double kTitleCardDelay = 0.00;
static constexpr double kTitleCardSec   = 3.20; // v27.22: crisp PLAYER MATCHUP card

struct TitleCardState {
    bool       active   = false;
    bool       hold     = false;
    bool       finished = false;
    double     start    = 0.0;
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
    g_title.finished   = false;
    g_title.start      = ImGui::GetTime();
    g_title.active     = true;
    Lineup_Dismiss();
}

inline void TitleCard_Dismiss() { g_title.active = false; g_title.finished = false; }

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
    // Pass 1: playerwipe/ strictly by full-name portraitKey (avoids wrong jersey/ID collisions)
    for (int k = 0; k < 5; ++k) {
        const int idx = order[k];
        const LineupPlayer& p = team.players[idx];
        CachedTexture pic = Wipe_GetPortrait(kPwipeDir, kPwipeDirAlt, p.portraitKey, "pm");
        if (pic.id != 0) {
            outIdx = idx;
            return pic;
        }
    }
    // Pass 2: starting5/ strictly by full-name portraitKey
    for (int k = 0; k < 5; ++k) {
        const int idx = order[k];
        const LineupPlayer& p = team.players[idx];
        CachedTexture pic = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, p.portraitKey, "pm5");
        if (pic.id != 0) {
            outIdx = idx;
            return pic;
        }
    }
    // Pass 3: last-resort numeric portraitId fallback in playerwipe/
    for (int k = 0; k < 5; ++k) {
        const int idx = order[k];
        const LineupPlayer& p = team.players[idx];
        if (p.portraitId != 0) {
            char idKey[16];
            std::snprintf(idKey, sizeof(idKey), "%u", static_cast<unsigned>(p.portraitId));
            CachedTexture pic = Wipe_GetPortrait(kPwipeDir, kPwipeDirAlt, idKey, "pmid");
            if (pic.id != 0) {
                outIdx = idx;
                return pic;
            }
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
        g_title.active   = false;
        g_title.finished = true;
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

    const ImU32 awayCol = (away.primary & 0x00FFFFFFu) ? away.primary : IM_COL32(0, 83, 140, 255);
    const ImU32 homeCol = (home.primary & 0x00FFFFFFu) ? home.primary : IM_COL32(90, 45, 129, 255);
    const ImU32 awayAcc = (away.secondary & 0x00FFFFFFu) ? away.secondary : IM_COL32(253, 187, 48, 255);
    const ImU32 homeAcc = (home.secondary & 0x00FFFFFFu) ? home.secondary : IM_COL32(200, 16, 46, 255);

    // Optional matchup_bg (.png/.jpg/.jpeg) -> fallback arena_bg + dynamic team-color split tint
    static bool s_tcBgTried = false;
    static CachedTexture s_tcBgTex{};
    if (!s_tcBgTried) {
        s_tcBgTried = true;
        s_tcBgTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "matchup_bg", "matchup_bg");
        if (s_tcBgTex.id == 0) s_tcBgTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "arena_bg", "arena_bg");
        if (s_tcBgTex.id == 0) s_tcBgTex = Wipe_GetTexture(kPortraitDir, kPortraitDirAlt, "arena_bg", "arena_bg_alt");
    }
    c.dl->AddRectFilled(ImVec2(0, 0), sz, wipe_detail::WithAlpha(IM_COL32(8, 10, 14, 255), alpha));
    if (s_tcBgTex.id != 0) {
        c.dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(s_tcBgTex.id)),
                       ImVec2(0, 0), sz, ImVec2(0, 0), ImVec2(1, 1),
                       wipe_detail::WithAlpha(IM_COL32(220, 224, 232, 255), alpha * 0.85f));
    }
    // Dynamic left/right team-color energy wash (adapts to all 30 teams)
    c.dl->AddRectFilledMultiColor(
        ImVec2(0, 0), ImVec2(sz.x * 0.50f, sz.y),
        wipe_detail::WithAlpha(title_detail::ScaleRgb(awayCol, 0.88f), alpha * 0.58f),
        wipe_detail::WithAlpha(IM_COL32(10, 12, 18, 180), alpha * 0.25f),
        wipe_detail::WithAlpha(IM_COL32(8, 10, 14, 220), alpha * 0.40f),
        wipe_detail::WithAlpha(title_detail::ScaleRgb(awayCol, 0.55f), alpha * 0.70f)
    );
    c.dl->AddRectFilledMultiColor(
        ImVec2(sz.x * 0.50f, 0), sz,
        wipe_detail::WithAlpha(IM_COL32(10, 12, 18, 180), alpha * 0.25f),
        wipe_detail::WithAlpha(title_detail::ScaleRgb(homeCol, 0.88f), alpha * 0.58f),
        wipe_detail::WithAlpha(title_detail::ScaleRgb(homeCol, 0.55f), alpha * 0.70f),
        wipe_detail::WithAlpha(IM_COL32(8, 10, 14, 220), alpha * 0.40f)
    );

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
        c.C(title_detail::MixRgb(awayCol, awayAcc, 0.42f), 0.96f),
        c.C(title_detail::MixRgb(title_detail::ScaleRgb(awayCol, 0.72f), awayAcc, 0.30f), 0.96f),
        c.C(title_detail::MixRgb(title_detail::ScaleRgb(awayCol, 0.44f), awayAcc, 0.18f), 0.98f),
        c.C(title_detail::MixRgb(title_detail::ScaleRgb(awayCol, 0.62f), awayAcc, 0.28f), 0.98f)
    );
    // Accent bottom-left diagonal stripe on away wing
    const ImVec2 aTri[3] = { c.P(panX, bodyY + bodyH - 52.0f), c.P(panX + 52.0f, bodyY + bodyH), c.P(panX, bodyY + bodyH) };
    c.dl->AddConvexPolyFilled(aTri, 3, c.C(awayAcc, 0.90f));

    char awayUp[48];
    lineup_detail::UpperCopy(awayUp, sizeof(awayUp), away.teamName);
    wide.Text(awayUp, panX + wingW * 0.50f, bodyY + 200.0f, 23.0f, 1.0f,
              lineup_detail::OnColor(awayCol), 0.5f, wingW - 24.0f, true);
    if (g_titleTex.awayStarIdx >= 0 && g_titleTex.awayStarIdx < 5 && away.players[g_titleTex.awayStarIdx].ovr > 0) {
        char ovrTxt[16];
        std::snprintf(ovrTxt, sizeof(ovrTxt), "%d OVR", away.players[g_titleTex.awayStarIdx].ovr);
        c.dl->AddRectFilled(c.P(panX + wingW * 0.50f - 62.0f, bodyY + 162.0f), c.P(panX + wingW * 0.50f + 62.0f, bodyY + 192.0f),
                            c.C(IM_COL32(0, 0, 0, 255), 0.58f), 15.0f * c.s);
        cond.Text(ovrTxt, panX + wingW * 0.50f, bodyY + 165.0f, 25.0f, 1.0f, lineup_detail::kWhite, 0.5f, 112.0f, true);
    }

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

    char homeUp[48];
    lineup_detail::UpperCopy(homeUp, sizeof(homeUp), home.teamName);
    wide.Text(homeUp, rWingX + wingW * 0.50f, bodyY + 200.0f, 23.0f, 1.0f,
              lineup_detail::OnColor(homeCol), 0.5f, wingW - 24.0f, true);
    if (g_titleTex.homeStarIdx >= 0 && g_titleTex.homeStarIdx < 5 && home.players[g_titleTex.homeStarIdx].ovr > 0) {
        char ovrTxt[16];
        std::snprintf(ovrTxt, sizeof(ovrTxt), "%d OVR", home.players[g_titleTex.homeStarIdx].ovr);
        c.dl->AddRectFilled(c.P(rWingX + wingW * 0.50f - 62.0f, bodyY + 162.0f), c.P(rWingX + wingW * 0.50f + 62.0f, bodyY + 192.0f),
                            c.C(IM_COL32(0, 0, 0, 255), 0.58f), 15.0f * c.s);
        cond.Text(ovrTxt, rWingX + wingW * 0.50f, bodyY + 165.0f, 25.0f, 1.0f, lineup_detail::kWhite, 0.5f, 112.0f, true);
    }

    // 5. Center 5-row PLAYER MATCHUP table
    static const char* const kPos[5] = { "PG", "SG", "SF", "PF", "C" };
    const float rowH = bodyH / 5.0f;
    const float cx = midX + midW * 0.50f;
    for (int i = 0; i < 5; ++i) {
        const float ry = bodyY + i * rowH;
        if (i % 2 == 1) {
            c.dl->AddRectFilled(c.P(midX + 6.0f, ry), c.P(midX + midW - 6.0f, ry + rowH),
                                c.C(lineup_detail::kWhite, 0.06f));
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
        cond.Text(aTag, midX + 18.0f, ry + 11.0f, 23.0f, 0.5f, title_detail::MixRgb(awayAcc, lineup_detail::kWhite, 0.55f), 0.0f, 46.0f, true);
        cond.Text(aName, midX + 66.0f, ry + 11.0f, 22.0f, 0.6f, lineup_detail::kWhite, 0.0f, 198.0f, true);

        // Center position badge (PG/SG/SF/PF/C)
        wide.Text(kPos[i], cx, ry + 14.0f, 17.0f, 0.8f, IM_COL32(246, 249, 255, 255), 0.5f, 50.0f, true);

        // Home side: #NUM  F. LAST
        cond.Text(hTag, cx + 36.0f, ry + 11.0f, 23.0f, 0.5f, title_detail::MixRgb(homeAcc, lineup_detail::kWhite, 0.55f), 0.0f, 46.0f, true);
        cond.Text(hName, cx + 84.0f, ry + 11.0f, 22.0f, 0.6f, lineup_detail::kWhite, 0.0f, 198.0f, true);
    }

    // 6. Metallic silver-white top header bar: [AWAY LOGO]  PLAYER MATCHUP  [HOME LOGO]
    c.dl->AddRectFilledMultiColor(
        c.P(panX, hdrY), c.P(panX + panW, bodyY),
        c.C(IM_COL32(242, 245, 250, 255)), c.C(IM_COL32(252, 253, 255, 255)),
        c.C(IM_COL32(198, 204, 214, 255)), c.C(IM_COL32(188, 194, 206, 255))
    );
    wide.Text("PLAYER MATCHUP", panX + panW * 0.50f, hdrY + 8.0f, 32.0f, 2.4f,
              IM_COL32(14, 16, 22, 255), 0.5f, midW - 24.0f, true);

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
    wide.Text("2K27", badgeX + 66.0f, footY + 6.0f, 20.0f, 1.0f, lineup_detail::kWhite, 0.5f, 76.0f, true);
    const char* arena = title_detail::LookupArena(home.teamName, home.logoKey);
    cond.Text(arena, badgeX + badgeW + 18.0f, footY + 7.0f, 19.0f, 0.9f,
              IM_COL32(232, 236, 244, 242), 0.0f, midW - badgeW - 28.0f, false);

    // Crisp outer border around the whole matchup card
    c.dl->AddRect(c.P(panX, hdrY), c.P(panX + panW, footY + footH), c.C(lineup_detail::kWhite, 0.30f), 0.0f, 0, 1.5f * c.s);

    // 8. Overlapping team logos — no container, scaled up ~48% (142 -> 210px) overlapping the wing/header edges
    const float overlapLogoSz = 210.0f * c.s;
    if (g_titleTex.awayLogo.id != 0) {
        const ImVec2 lp = c.P(panX + wingW * 0.50f, bodyY + 56.0f);
        wipe_detail::DrawLogoNormalized(c.dl, g_titleTex.awayLogo, lp.x, lp.y, overlapLogoSz, alpha);
    }
    if (g_titleTex.homeLogo.id != 0) {
        const ImVec2 rp = c.P(rWingX + wingW * 0.50f, bodyY + 56.0f);
        wipe_detail::DrawLogoNormalized(c.dl, g_titleTex.homeLogo, rp.x, rp.y, overlapLogoSz, alpha);
    }
}

// =========================================================================
// VS TITLE CARD (v27.22): NO container, dynamic team colors, BIG sideways 3D logos
// =========================================================================
static constexpr double kTipOffBarSec = 3.2; // v27.22: punchy VS Title Card before Key Matchup

struct TipOffBarState {
    bool       active   = false;
    bool       finished = false;
    double     start    = 0.0;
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
    g_tipoff.active   = false;
    g_tipoff.finished = false;
}

inline void TipOff_Trigger(const LineupData& data) {
    TitleCard_Dismiss();
    Lineup_Dismiss();
    g_tipoffTex       = {};
    g_tipoff.data     = data;
    g_tipoff.start    = ImGui::GetTime();
    g_tipoff.active   = true;
    g_tipoff.finished = false;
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

// Draw a logo tilted sideways with subtle 3D drop-shadow (pure ImGui AddImageQuad, zero FBOs)
inline void DrawLogoTilted3D(ImDrawList* dl, const CachedTexture& tex,
                             float cx, float cy, float targetPx,
                             float angleRad, float perspectiveTilt, float alpha) {
    if (!dl || tex.id == 0 || tex.w <= 0 || tex.h <= 0 || alpha <= 0.01f) return;
    if (!std::isfinite(cx) || !std::isfinite(cy) || !std::isfinite(targetPx) || targetPx <= 1.0f) return;

    const float asp = static_cast<float>(tex.w) / static_cast<float>(tex.h);
    float dw = targetPx;
    float dh = targetPx;
    if (asp > 1.0f) dh = targetPx / asp;
    else if (asp < 1.0f) dw = targetPx * asp;

    // Slight sideways 3D foreshortening on X edges for depth
    const float hw = dw * 0.46f; // a little narrower: reads as turned
    const float hh = dh * 0.5f;
    const float c = std::cos(angleRad);
    const float s = std::sin(angleRad);
    const float p = std::clamp(perspectiveTilt, -0.22f, 0.22f);

    // Turned toward center: the inner edge recedes, so it is the shorter one
    const float lScale = (p >= 0.0f) ? (1.0f - p) : 1.0f;
    const float rScale = (p < 0.0f)  ? (1.0f + p) : 1.0f;
    const ImVec2 local[4] = {
        ImVec2(-hw, -hh * lScale),
        ImVec2( hw, -hh * rScale),
        ImVec2( hw,  hh * rScale),
        ImVec2(-hw,  hh * lScale),
    };
    auto xform = [&](ImVec2 v, float ox, float oy) {
        return ImVec2(cx + ox + (v.x * c - v.y * s), cy + oy + (v.x * s + v.y * c));
    };
    const ImTextureID id = static_cast<ImTextureID>(static_cast<uintptr_t>(tex.id));
    // Vertical strips so the trapezoid does not kink along a triangle diagonal
    auto face = [&](float ox, float oy, ImU32 col) {
        constexpr int kStrips = 12;
        auto lerp = [](ImVec2 a, ImVec2 b, float t) { return ImVec2(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t); };
        for (int i = 0; i < kStrips; ++i) {
            const float u0 = static_cast<float>(i) / kStrips, u1 = static_cast<float>(i + 1) / kStrips;
            dl->AddImageQuad(id,
                             xform(lerp(local[0], local[1], u0), ox, oy), xform(lerp(local[0], local[1], u1), ox, oy),
                             xform(lerp(local[3], local[2], u1), ox, oy), xform(lerp(local[3], local[2], u0), ox, oy),
                             ImVec2(u0, 0), ImVec2(u1, 0), ImVec2(u1, 1), ImVec2(u0, 1), col);
        }
    };
    // Soft extruded dark 3D back layers, then the front face
    const float shDir = (angleRad >= 0.0f) ? -1.0f : 1.0f;
    face(shDir * 10.0f, 12.0f, wipe_detail::WithAlpha(IM_COL32(0, 0, 0, 120), alpha * 0.70f));
    face(shDir * 5.0f, 6.0f, wipe_detail::WithAlpha(IM_COL32(0, 0, 0, 165), alpha * 0.85f));
    face(0.0f, 0.0f, wipe_detail::WithAlpha(IM_COL32(255, 255, 255, 255), alpha));
}

// Flat radial glow (vertex-colored fan, fades to zero at the rim)
inline void DrawGlow(ImDrawList* dl, ImVec2 c, float rx, float ry, ImU32 col) {
    constexpr int kSeg = 40;
    const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
    dl->PrimReserve(kSeg * 3, kSeg + 1);
    const unsigned base = dl->_VtxCurrentIdx;
    dl->PrimWriteVtx(c, uv, col);
    for (int i = 0; i < kSeg; ++i) {
        const float a = i * (6.2831853f / kSeg);
        dl->PrimWriteVtx(ImVec2(c.x + std::cos(a) * rx, c.y + std::sin(a) * ry), uv, col & ~IM_COL32_A_MASK);
    }
    for (int i = 0; i < kSeg; ++i) {
        dl->PrimWriteIdx(static_cast<ImDrawIdx>(base));
        dl->PrimWriteIdx(static_cast<ImDrawIdx>(base + 1 + i));
        dl->PrimWriteIdx(static_cast<ImDrawIdx>(base + 1 + (i + 1) % kSeg));
    }
}
} // namespace tipoff_detail

inline void TipOff_Draw() {
    if (!g_tipoff.active) return;
    const double elapsed = ImGui::GetTime() - g_tipoff.start;
    if (elapsed < 0.0 || elapsed >= kTipOffBarSec) {
        g_tipoff.active   = false;
        g_tipoff.finished = true;
        return;
    }

    const float inRaw  = std::clamp(static_cast<float>(elapsed / 0.28), 0.0f, 1.0f);
    const float outT   = std::clamp(static_cast<float>((kTipOffBarSec - elapsed) / 0.26), 0.0f, 1.0f);
    const float easeIn = wipe_detail::EaseOutCubic(inRaw);
    const float alpha  = std::min(inRaw * 2.0f, outT);
    const float slideX = (1.0f - easeIn) * 140.0f;

    const LineupTeam& away = g_tipoff.data.away;
    const LineupTeam& home = g_tipoff.data.home;

    if (!g_tipoffTex.loaded) {
        g_tipoffTex.loaded   = true;
        g_tipoffTex.awayLogo = Wipe_LoadTeamLogo3D(away.logoKey, away.teamName);
        if (g_tipoffTex.awayLogo.id == 0) g_tipoffTex.awayLogo = Wipe_LoadTeamLogo(away.logoKey, away.teamName);
        g_tipoffTex.homeLogo = Wipe_LoadTeamLogo3D(home.logoKey, home.teamName);
        if (g_tipoffTex.homeLogo.id == 0) g_tipoffTex.homeLogo = Wipe_LoadTeamLogo(home.logoKey, home.teamName);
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
    if (g_sbWideFont) big.font = g_sbWideFont;
    else if (g_wipeNameFont) big.font = g_wipeNameFont;

    const ImU32 kWhite  = IM_COL32(255, 255, 255, 255);
    const ImU32 awayCol = (away.primary & 0x00FFFFFFu) ? away.primary : IM_COL32(0, 83, 140, 255);
    const ImU32 homeCol = (home.primary & 0x00FFFFFFu) ? home.primary : IM_COL32(90, 45, 129, 255);
    const ImU32 awayAcc = (away.secondary & 0x00FFFFFFu) ? away.secondary : IM_COL32(236, 186, 62, 255);
    const ImU32 homeAcc = (home.secondary & 0x00FFFFFFu) ? home.secondary : IM_COL32(255, 92, 118, 255);

    // Optional VS background image (title_vs_bg -> fallback arena_bg) + dynamic team-color split energy
    static bool s_toBgTried = false;
    static CachedTexture s_toBgTex{};
    if (!s_toBgTried) {
        s_toBgTried = true;
        s_toBgTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "title_vs_bg", "title_vs_bg");
        if (s_toBgTex.id == 0) s_toBgTex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "arena_bg", "arena_bg");
        if (s_toBgTex.id == 0) s_toBgTex = Wipe_GetTexture(kPortraitDir, kPortraitDirAlt, "arena_bg", "arena_bg_alt");
    }
    c.dl->AddRectFilled(ImVec2(0, 0), sz, wipe_detail::WithAlpha(IM_COL32(6, 8, 14, 255), alpha));
    if (s_toBgTex.id != 0) {
        c.dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(s_toBgTex.id)),
                       ImVec2(0, 0), sz, ImVec2(0, 0), ImVec2(1, 1),
                       wipe_detail::WithAlpha(IM_COL32(255, 255, 255, 255), alpha * 0.90f));
    }
    // Dynamic team-color gradient halves (works for every NBA matchup)
    c.dl->AddRectFilledMultiColor(
        ImVec2(0, 0), ImVec2(sz.x * 0.50f, sz.y),
        wipe_detail::WithAlpha(title_detail::ScaleRgb(awayCol, 1.05f), alpha * 0.42f),
        wipe_detail::WithAlpha(IM_COL32(6, 8, 14, 220), alpha * 0.36f),
        wipe_detail::WithAlpha(IM_COL32(6, 8, 14, 235), alpha * 0.55f),
        wipe_detail::WithAlpha(title_detail::ScaleRgb(awayCol, 0.70f), alpha * 0.48f)
    );
    c.dl->AddRectFilledMultiColor(
        ImVec2(sz.x * 0.50f, 0), sz,
        wipe_detail::WithAlpha(IM_COL32(6, 8, 14, 220), alpha * 0.36f),
        wipe_detail::WithAlpha(title_detail::ScaleRgb(homeCol, 1.05f), alpha * 0.42f),
        wipe_detail::WithAlpha(title_detail::ScaleRgb(homeCol, 0.70f), alpha * 0.48f),
        wipe_detail::WithAlpha(IM_COL32(6, 8, 14, 235), alpha * 0.55f)
    );

    // Subtle diagonal center clash accent (NO opaque box / NO container)
    const float midX = 672.0f;
    c.dl->AddLine(c.P(midX + 26.0f, 120.0f), c.P(midX - 26.0f, 596.0f),
                  c.C(kWhite, 0.14f), 2.0f * c.s);

    // BIG sideways tilted 3D logos floating directly over the VS background
    const float logoSz = 370.0f * c.s;
    const ImVec2 lc = c.P(332.0f - slideX, 326.0f);
    const ImVec2 rc = c.P(1012.0f + slideX, 326.0f);
    // Overhead arena spotlights, one per logo (they fade out before the center line)
    for (const float gx : {332.0f, 1012.0f}) {
        tipoff_detail::DrawGlow(c.dl, c.P(gx, 120.0f), 320.0f * c.s, 260.0f * c.s,
                                wipe_detail::WithAlpha(IM_COL32(235, 242, 255, 255), alpha * 0.20f));
    }
    if (g_tipoffTex.awayLogo.id != 0) {
        tipoff_detail::DrawLogoTilted3D(c.dl, g_tipoffTex.awayLogo, lc.x, lc.y, logoSz, 0.07f, -0.18f, alpha);
    }
    if (g_tipoffTex.homeLogo.id != 0) {
        tipoff_detail::DrawLogoTilted3D(c.dl, g_tipoffTex.homeLogo, rc.x, rc.y, logoSz, -0.07f, 0.18f, alpha);
    }

    // Center floating "VS" emblem (silver with a soft shadow)
    lineup_detail::Canvas shade = big;
    shade.alpha *= 0.55f; // Text() replaces the color's alpha with the canvas alpha
    shade.Text("VS", midX + 3.0f, 304.0f, 92.0f, 2.0f, IM_COL32(0, 0, 0, 255), 0.5f, 190.0f, true);
    big.Text("VS", midX, 300.0f, 92.0f, 2.0f, IM_COL32(222, 228, 238, 255), 0.5f, 190.0f, true);

    // Floating team city + mascot directly under each logo (NO container box)
    char aCity[48], aMascot[48], hCity[48], hMascot[48];
    Wipe_SplitCityMascot(away.teamName, away.logoKey, aCity, sizeof(aCity), aMascot, sizeof(aMascot));
    Wipe_SplitCityMascot(home.teamName, home.logoKey, hCity, sizeof(hCity), hMascot, sizeof(hMascot));

    const float textY = 528.0f;
    if (aCity[0]) c.Text(aCity, 332.0f - slideX, textY, 32.0f, 2.0f, IM_COL32(236, 240, 248, 255), 0.5f, 380.0f, true);
    big.Text(aMascot, 332.0f - slideX, textY + 36.0f, 60.0f, 1.4f, kWhite, 0.5f, 420.0f, true);
    c.dl->AddRectFilled(c.P(210.0f - slideX, textY + 106.0f), c.P(454.0f - slideX, textY + 111.0f), c.C(awayAcc, 0.92f));

    if (hCity[0]) c.Text(hCity, 1012.0f + slideX, textY, 32.0f, 2.0f, IM_COL32(236, 240, 248, 255), 0.5f, 380.0f, true);
    big.Text(hMascot, 1012.0f + slideX, textY + 36.0f, 60.0f, 1.4f, kWhite, 0.5f, 420.0f, true);
    c.dl->AddRectFilled(c.P(890.0f + slideX, textY + 106.0f), c.P(1134.0f + slideX, textY + 111.0f), c.C(homeAcc, 0.92f));

    // Minimal floating bottom line (no box): NBA 2K27  •  TIP-OFF  •  ARENA
    char metaLine[140];
    std::snprintf(metaLine, sizeof(metaLine), "NBA 2K27   |   TIP-OFF   |   %s",
                  g_tipoff.arenaCache[0] ? g_tipoff.arenaCache : "NBA ARENA");
    c.Text(metaLine, midX, 684.0f, 26.0f, 2.2f, IM_COL32(236, 240, 248, 242), 0.5f, 1080.0f, true);
}
