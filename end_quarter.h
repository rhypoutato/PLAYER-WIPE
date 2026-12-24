#pragma once
// Phase 2: End of Quarter (EQ1-C Final — Simple Clean Broadcast Ticker, Oversized Overlapping Logos)
// Include after starting_lineup.h (uses player_wipe.h textures/fonts + lineup_detail::Canvas).
#include "starting_lineup.h"

static constexpr double kEqMaxSec = 7.5; // auto-dismiss safety cap; also dismissed on EVT_QuarterStart

struct ReportPlayerLeader {
    char     firstName[32];
    char     lastName[32];
    char     posNum[24];
    char     portraitKey[64];
    uint16_t portraitId;
    int      pts;
    int      reb;
    int      ast;
    int      stl;
    int      blk;
    int      tov;
    int      fgm;
    int      tpm;
    int      ftm;
    int      plusMinus;
    bool     valid;
};

struct ReportTeamStats {
    char               teamName[48];
    char               logoKey[48];
    char               abbrev[8];
    ImU32              primary;
    ImU32              secondary;
    int                score;
    int                reb;
    int                ast;
    int                stl;
    int                blk;
    int                tov;
    int                fgm;
    int                tpm;
    int                ftm;
    ReportPlayerLeader leader;
};

struct QuarterReportData {
    int             quarter; // 1, 2, 3, 4, or 5+ (OT)
    bool            isStart; // true = START OF QTR (Q2/Q3/Q4/OT), false = END OF QTR / FINAL
    int             qAway[4];
    int             qHome[4];
    bool            qFilled[4];
    ReportTeamStats away;
    ReportTeamStats home;
};

struct EndQuarterState {
    bool              active;
    double            start;
    QuarterReportData data;
};

struct EndQuarterTexCache {
    bool          loaded = false;
    CachedTexture awayLogo{};
    CachedTexture homeLogo{};
    CachedTexture nba{};
};

inline EndQuarterState    g_eq    = {};
inline EndQuarterTexCache g_eqTex = {};

inline void EndQuarter_Trigger(const QuarterReportData& data) {
    g_eqTex     = {};
    g_eq.data   = data;
    g_eq.start  = ImGui::GetTime();
    g_eq.active = true;
}

inline void EndQuarter_Dismiss() { g_eq.active = false; }

namespace report_detail {

inline void DrawLogoLockup(const lineup_detail::Canvas& c, const lineup_detail::Canvas& big,
                           const CachedTexture& nba, float cx, float cy, float h, float alpha) {
    // Small NBA badge + tight red italic "2K" + white "27"
    const float fSize = h * 0.94f;
    const float k2kW  = big.Width("2K", fSize, -1.0f);
    const float k27W  = big.Width("27", fSize, -1.0f);
    const float nbaW  = (nba.id != 0) ? (h * 0.56f) : 0.0f;
    const float gap   = (nba.id != 0) ? 8.0f : 0.0f;
    const float total = nbaW + gap + k2kW + 2.0f + k27W;
    float x = cx - total * 0.5f;

    if (nba.id != 0) {
        wipe_detail::DrawLogo(c.dl, nba, c.P(x + nbaW * 0.5f, cy).x, c.P(x + nbaW * 0.5f, cy).y, h * c.s, alpha);
        x += nbaW + gap;
    }
    const float textY = cy - fSize * 0.50f;
    big.Text("2K", x, textY, fSize, -1.0f, IM_COL32(228, 36, 46, 255), 0.0f, 0.0f, true);
    big.Text("27", x + k2kW + 2.0f, textY, fSize, -1.0f, IM_COL32(255, 255, 255, 255), 0.0f, 0.0f, true);
}

inline void MakeAbbrev(const char* teamName, const char* logoKey, char* out, size_t outCap) {
    if (!out || outCap < 4) return;
    struct Pair { const char* key; const char* abbr; };
    static const Pair kMap[] = {
        {"hawks","ATL"},{"celtics","BOS"},{"nets","BKN"},{"hornets","CHA"},
        {"bulls","CHI"},{"cavaliers","CLE"},{"cavs","CLE"},{"mavericks","DAL"},
        {"nuggets","DEN"},{"pistons","DET"},{"warriors","GSW"},{"rockets","HOU"},
        {"pacers","IND"},{"clippers","LAC"},{"lakers","LAL"},{"grizzlies","MEM"},
        {"heat","MIA"},{"bucks","MIL"},{"timberwolves","MIN"},{"pelicans","NOP"},
        {"knicks","NYK"},{"thunder","OKC"},{"magic","ORL"},{"76ers","PHI"},
        {"sixers","PHI"},{"suns","PHX"},{"blazers","POR"},{"kings","SAC"},
        {"spurs","SAS"},{"raptors","TOR"},{"jazz","UTA"},{"wizards","WAS"},
    };
    auto match = [&](const char* src) -> const char* {
        if (!src || !src[0]) return nullptr;
        char lo[48];
        size_t n = 0;
        for (; src[n] && n + 1 < sizeof(lo); ++n)
            lo[n] = static_cast<char>(std::tolower(static_cast<unsigned char>(src[n])));
        lo[n] = '\0';
        for (const auto& kv : kMap) {
            if (std::strstr(lo, kv.key)) return kv.abbr;
        }
        return nullptr;
    };
    const char* hit = match(teamName);
    if (!hit) hit = match(logoKey);
    if (hit) {
        std::snprintf(out, outCap, "%s", hit);
        return;
    }
    size_t k = 0;
    const char* src = (teamName && teamName[0]) ? teamName : (logoKey ? logoKey : "TM");
    for (; src[k] && k < 3 && k + 1 < outCap; ++k)
        out[k] = static_cast<char>(std::toupper(static_cast<unsigned char>(src[k])));
    out[k] = '\0';
}

inline void MakeMascot(const char* teamName, const char* logoKey, char* out, size_t outCap) {
    if (!out || outCap < 2) return;
    const char* src = (teamName && teamName[0]) ? teamName : (logoKey ? logoKey : "");
    const char* sp = std::strrchr(src, ' ');
    const char* word = (sp && sp[1]) ? (sp + 1) : src;
    size_t i = 0;
    for (; word[i] && i + 1 < outCap; ++i)
        out[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(word[i])));
    out[i] = '\0';
}

inline const char* QuarterLabel(int q, bool isStart = false, bool tied = false) {
    if (isStart) {
        switch (q) {
            case 2: return "START OF 2ND";
            case 3: return "START OF 3RD";
            case 4: return "START OF 4TH";
            default: return (q >= 5) ? "OVERTIME" : "TIP-OFF";
        }
    }
    switch (q) {
        case 1: return "END OF 1ST";
        case 2: return "END OF 2ND";
        case 3: return "END OF 3RD";
        case 4: return tied ? "END OF 4TH" : "FINAL";
        default: return (q >= 5) ? (tied ? "END OF OT" : "FINAL / OT") : "END OF QTR";
    }
}

inline void FormatLeaderLine(const ReportPlayerLeader& l, char* out, size_t outCap) {
    const char* hash = std::strchr(l.posNum, '#');
    if (hash && hash[0]) {
        std::snprintf(out, outCap, "%s %s - %d PTS  %d REB", l.lastName, hash, l.pts, l.reb);
    } else {
        std::snprintf(out, outCap, "%s - %d PTS  %d REB", l.lastName, l.pts, l.reb);
    }
}


inline float ColorDistSq(ImU32 a, ImU32 b) {
    const float dr = static_cast<float>(((a >> IM_COL32_R_SHIFT) & 0xFF) - ((b >> IM_COL32_R_SHIFT) & 0xFF));
    const float dg = static_cast<float>(((a >> IM_COL32_G_SHIFT) & 0xFF) - ((b >> IM_COL32_G_SHIFT) & 0xFF));
    const float db = static_cast<float>(((a >> IM_COL32_B_SHIFT) & 0xFF) - ((b >> IM_COL32_B_SHIFT) & 0xFF));
    return dr * dr + dg * dg + db * db;
}

inline void PickTeamColors(const ReportTeamStats& away, const ReportTeamStats& home,
                           ImU32& awayOut, ImU32& homeOut) {
    awayOut = away.secondary ? away.secondary : (away.primary ? away.primary : IM_COL32(200, 32, 48, 255));
    homeOut = home.secondary ? home.secondary : (home.primary ? home.primary : IM_COL32(0, 140, 72, 255));
    // Avoid gold-vs-orange clash (e.g. IND vs MIA) by preferring primary if colors are too close
    const float kMinDistSq = 135.0f * 135.0f;
    if (ColorDistSq(awayOut, homeOut) < kMinDistSq) {
        if (home.primary && lineup_detail::Luma(home.primary) > 36.0f &&
            ColorDistSq(awayOut, home.primary) >= kMinDistSq) {
            homeOut = home.primary;
        } else if (away.primary && lineup_detail::Luma(away.primary) > 36.0f &&
                   ColorDistSq(away.primary, homeOut) >= kMinDistSq) {
            awayOut = away.primary;
        } else if (away.primary && home.primary && ColorDistSq(away.primary, home.primary) >= kMinDistSq) {
            awayOut = away.primary;
            homeOut = home.primary;
        } else {
            homeOut = IM_COL32(208, 34, 52, 255); // guaranteed contrast fallback
        }
    }
}

} // namespace report_detail

inline void EndQuarter_Draw() {
    if (!g_eq.active) return;
    const double elapsed = ImGui::GetTime() - g_eq.start;
    const double maxDur  = g_eq.data.isStart ? 5.2 : kEqMaxSec;
    if (elapsed < 0.0 || elapsed >= maxDur) { g_eq.active = false; return; }

    const float inT   = std::min(static_cast<float>(elapsed / 0.32), 1.0f);
    const float outT  = std::min(static_cast<float>((maxDur - elapsed) / 0.24), 1.0f);
    const float eIn   = wipe_detail::EaseOutCubic(inT);
    const float eOut  = (outT < 1.0f) ? (1.0f - wipe_detail::EaseInCubic(1.0f - outT)) : 1.0f;
    const float alpha = std::max(0.0f, std::min(eIn, eOut));
    const float slide = (1.0f - eIn) * 140.0f + (1.0f - eOut) * 90.0f;

    if (!g_eqTex.loaded) {
        g_eqTex.loaded   = true;
        g_eqTex.awayLogo = Wipe_LoadTeamLogo(g_eq.data.away.logoKey, g_eq.data.away.teamName);
        g_eqTex.homeLogo = Wipe_LoadTeamLogo(g_eq.data.home.logoKey, g_eq.data.home.teamName);
        g_eqTex.nba      = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo");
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

    const QuarterReportData& d = g_eq.data;
    ImU32 awayCol = 0, homeCol = 0;
    report_detail::PickTeamColors(d.away, d.home, awayCol, homeCol);
    const ImU32 aBase   = d.away.primary ? d.away.primary : awayCol;
    const ImU32 hBase   = d.home.primary ? d.home.primary : homeCol;
    const ImU32 kWhite  = IM_COL32(255, 255, 255, 255);
    const ImU32 kInk    = IM_COL32(16, 18, 24, 255);
    const ImU32 kMuted  = IM_COL32(182, 190, 204, 255);

    const float barTop  = 598.0f + slide;
    const float subTop  = 704.0f + slide;
    const float barBot  = 756.0f + slide;
    const float fullL   = -c.ox / c.s;
    const float fullR   = (sz.x - c.ox) / c.s;

    // Auto solid dark/black backing strip across bottom so scoreboard pops on bright floors
    c.dl->AddRectFilled(c.P(fullL, barTop - 10.0f), c.P(fullR, barBot),
                        c.C(IM_COL32(8, 9, 12, 238)));

    // Main matte bar shell (left/right indented slightly inside full-width backing)
    const float mL = 44.0f, mR = 1300.0f;
    c.dl->AddRectFilled(c.P(mL, barTop), c.P(mR, subTop), c.C(IM_COL32(18, 20, 26, 252)));
    c.dl->AddRectFilled(c.P(fullL, subTop), c.P(fullR, barBot), c.C(IM_COL32(10, 12, 16, 255)));

    // Left (away) slanted angular team wing + accent stripe
    const ImVec2 lWing[4] = {
        c.P(mL, barTop), c.P(214.0f, barTop),
        c.P(182.0f, subTop), c.P(mL + 36.0f, subTop)
    };
    c.dl->AddConvexPolyFilled(lWing, 4, c.C(aBase));
    const ImVec2 lStrip[4] = {
        c.P(mL - 12.0f, barTop), c.P(mL, barTop),
        c.P(mL + 36.0f, subTop), c.P(mL + 22.0f, subTop)
    };
    c.dl->AddConvexPolyFilled(lStrip, 4, c.C(awayCol));

    // Right (home) slanted angular team wing + accent stripe
    const ImVec2 rWing[4] = {
        c.P(1130.0f, barTop), c.P(mR, barTop),
        c.P(mR - 36.0f, subTop), c.P(1162.0f, subTop)
    };
    c.dl->AddConvexPolyFilled(rWing, 4, c.C(hBase));
    const ImVec2 rStrip[4] = {
        c.P(mR, barTop), c.P(mR + 12.0f, barTop),
        c.P(mR - 22.0f, subTop), c.P(mR - 36.0f, subTop)
    };
    c.dl->AddConvexPolyFilled(rStrip, 4, c.C(homeCol));

    // Subtle hairline dividers
    c.dl->AddLine(c.P(mL, barTop), c.P(mR, barTop), c.C(kWhite, 0.16f), 1.0f * c.s);
    c.dl->AddLine(c.P(fullL, subTop), c.P(fullR, subTop), c.C(kWhite, 0.12f), 1.0f * c.s);

    // Real team logos inside both slanted outer wings
    const float midY = (barTop + subTop) * 0.5f;
    if (g_eqTex.awayLogo.id != 0)
        wipe_detail::DrawLogo(c.dl, g_eqTex.awayLogo, c.P(134.0f, midY).x,
                              c.P(134.0f, midY).y, 88.0f * c.s, alpha);
    if (g_eqTex.homeLogo.id != 0)
        wipe_detail::DrawLogo(c.dl, g_eqTex.homeLogo, c.P(1210.0f, midY).x,
                              c.P(1210.0f, midY).y, 88.0f * c.s, alpha);

    // Elevated center slate block: NBA 2K27 + crisp solid white pill (FINAL / END OF 1ST / START OF 2ND)
    const float tabW = 248.0f, tabTop = barTop - 18.0f, tabBot = subTop;
    const float tabL = 672.0f - tabW * 0.5f, tabR = 672.0f + tabW * 0.5f;
    c.dl->AddRectFilled(c.P(tabL, tabTop), c.P(tabR, tabBot), c.C(IM_COL32(26, 30, 38, 255)), 5.0f * c.s,
                        ImDrawFlags_RoundCornersTop);
    c.dl->AddRect(c.P(tabL, tabTop), c.P(tabR, tabBot), c.C(kWhite, 0.18f), 5.0f * c.s,
                  ImDrawFlags_RoundCornersTop, 1.0f * c.s);
    c.dl->AddLine(c.P(tabL + 1.0f, tabTop + 1.0f), c.P(672.0f, tabTop + 1.0f), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(672.0f, tabTop + 1.0f), c.P(tabR - 1.0f, tabTop + 1.0f), c.C(homeCol), 3.0f * c.s);

    report_detail::DrawLogoLockup(c, big, g_eqTex.nba, 672.0f, tabTop + 34.0f, 38.0f, alpha);

    const bool tied = (d.away.score == d.home.score);
    const char* pillTxt = report_detail::QuarterLabel(d.quarter, d.isStart, tied);
    const float pillW = 204.0f, pillH = 38.0f, pillY = tabTop + 64.0f;
    c.dl->AddRectFilled(c.P(672.0f - pillW * 0.5f, pillY), c.P(672.0f + pillW * 0.5f, pillY + pillH),
                        c.C(kWhite), 19.0f * c.s);
    big.Text(pillTxt, 672.0f, pillY + 4.0f, 29.0f, 0.8f, kInk, 0.5f, pillW - 18.0f, true);

    // Scores + Mascot Names
    char awayScoreStr[12], homeScoreStr[12], awayMascot[32], homeMascot[32];
    std::snprintf(awayScoreStr, sizeof(awayScoreStr), "%d", d.away.score);
    std::snprintf(homeScoreStr, sizeof(homeScoreStr), "%d", d.home.score);
    report_detail::MakeMascot(d.away.teamName, d.away.logoKey, awayMascot, sizeof(awayMascot));
    report_detail::MakeMascot(d.home.teamName, d.home.logoKey, homeMascot, sizeof(homeMascot));

    big.Text(awayMascot, 368.0f, midY - 24.0f, 40.0f, 1.0f, awayCol, 1.0f, 180.0f, true);
    big.Text(awayScoreStr, 520.0f, midY - 40.0f, 80.0f, 0.0f, kWhite, 1.0f, 136.0f, true);

    big.Text(homeScoreStr, 824.0f, midY - 40.0f, 80.0f, 0.0f, kWhite, 0.0f, 136.0f, true);
    big.Text(homeMascot, 976.0f, midY - 24.0f, 40.0f, 1.0f, homeCol, 0.0f, 180.0f, true);

    // Slim bottom ticker sub-strip (leaders left/right + Q1-Q4 line score centered)
    const float subMidY = (subTop + barBot) * 0.5f;
    const float subTxtY = subMidY - 11.0f;

    if (d.away.leader.valid) {
        char buf[80];
        report_detail::FormatLeaderLine(d.away.leader, buf, sizeof(buf));
        c.dl->AddCircleFilled(c.P(58.0f, subMidY), 4.5f * c.s, c.C(awayCol));
        c.Text(buf, 74.0f, subTxtY, 21.0f, 0.3f, kWhite, 0.0f, 360.0f, false);
    }

    if (d.home.leader.valid) {
        char buf[80];
        report_detail::FormatLeaderLine(d.home.leader, buf, sizeof(buf));
        c.dl->AddCircleFilled(c.P(1286.0f, subMidY), 4.5f * c.s, c.C(homeCol));
        c.Text(buf, 1270.0f, subTxtY, 21.0f, 0.3f, kWhite, 1.0f, 360.0f, false);
    }

    char qLine[128] = {};
    size_t pos = 0;
    for (int i = 0; i < 4; ++i) {
        if (i > 0 && pos < sizeof(qLine)) pos += std::snprintf(qLine + pos, sizeof(qLine) - pos, "  |  ");
        if (d.qFilled[i])
            pos += std::snprintf(qLine + pos, sizeof(qLine) - pos, "Q%d %d-%d", i + 1, d.qAway[i], d.qHome[i]);
        else
            pos += std::snprintf(qLine + pos, sizeof(qLine) - pos, "Q%d -", i + 1);
    }
    c.Text(qLine, 672.0f, subTxtY, 21.0f, 0.4f, kMuted, 0.5f, 460.0f, false);
}
