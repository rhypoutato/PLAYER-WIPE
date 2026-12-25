#pragma once
// Phase 2: End of Quarter (EQ1-C Final — Simple Clean Broadcast Ticker, Oversized Overlapping Logos)
// Include after starting_lineup.h (uses player_wipe.h textures/fonts + lineup_detail::Canvas).
#include "starting_lineup.h"

static constexpr double kEqMaxSec = 5.5; // auto-dismiss safety cap; also dismissed on EVT_QuarterStart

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
    Wipe_Dismiss();
    Lineup_Dismiss();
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

inline ImU32 LiftTextColor(ImU32 col) {
    const float r = static_cast<float>((col >> IM_COL32_R_SHIFT) & 0xFF);
    const float g = static_cast<float>((col >> IM_COL32_G_SHIFT) & 0xFF);
    const float b = static_cast<float>((col >> IM_COL32_B_SHIFT) & 0xFF);
    const float lum = 0.299f * r + 0.587f * g + 0.114f * b;
    if (lum >= 98.0f) return col;
    const float mix = std::clamp((115.0f - lum) / 115.0f, 0.25f, 0.62f);
    const int nr = std::clamp(static_cast<int>(r + (255.0f - r) * mix), 0, 255);
    const int ng = std::clamp(static_cast<int>(g + (255.0f - g) * mix * 0.65f), 0, 255);
    const int nb = std::clamp(static_cast<int>(b + (255.0f - b) * mix * 0.65f), 0, 255);
    return IM_COL32(nr, ng, nb, 255);
}

inline void EndQuarter_Draw() {
    if (!g_eq.active) return;
    const double rawElapsed = ImGui::GetTime() - g_eq.start;
    const double delay      = g_eq.data.isStart ? 0.9 : 0.0;
    if (rawElapsed < delay) return; // let native START OF QTR pill fade first
    const double elapsed = rawElapsed - delay;
    const double maxDur  = g_eq.data.isStart ? 3.6 : kEqMaxSec;
    if (elapsed < 0.0 || elapsed >= maxDur) { g_eq.active = false; return; }

    const float inT   = std::min(static_cast<float>(elapsed / 0.30), 1.0f);
    const float outT  = std::min(static_cast<float>((maxDur - elapsed) / 0.25), 1.0f);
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
    lineup_detail::Canvas hud = c;
    hud.font = ImGui::GetIO().FontDefault ? ImGui::GetIO().FontDefault : c.font;
    lineup_detail::Canvas dig = c;
    dig.font = g_wipeDigitFont ? g_wipeDigitFont : hud.font;

    const QuarterReportData& d = g_eq.data;
    ImU32 awayCol = 0, homeCol = 0;
    report_detail::PickTeamColors(d.away, d.home, awayCol, homeCol);
    const ImU32 aBase    = d.away.primary ? d.away.primary : awayCol;
    const ImU32 hBase    = d.home.primary ? d.home.primary : homeCol;
    const ImU32 awayText = LiftTextColor(awayCol);
    const ImU32 homeText = LiftTextColor(homeCol);
    const ImU32 kWhite   = IM_COL32(255, 255, 255, 255);
    const ImU32 kInk     = IM_COL32(16, 18, 24, 255);
    const ImU32 kMuted   = IM_COL32(158, 168, 184, 255);

    const float barTop  = 596.0f + slide;
    const float subTop  = 704.0f + slide;
    const float barBot  = 756.0f + slide;
    const float fullL   = -c.ox / c.s;
    const float fullR   = (sz.x - c.ox) / c.s;

    // Auto solid dark/black backing strip across bottom so scoreboard pops on bright floors
    c.dl->AddRectFilled(c.P(fullL, barTop - 10.0f), c.P(fullR, barBot),
                        c.C(IM_COL32(8, 9, 12, 244)));

    const float mL = 62.0f, mR = 1282.0f;
    c.dl->AddRectFilled(c.P(mL, barTop), c.P(mR, subTop), c.C(IM_COL32(18, 20, 26, 252)));
    c.dl->AddRectFilled(c.P(fullL, subTop), c.P(fullR, barBot), c.C(IM_COL32(10, 12, 16, 255)));

    // Left (away) slanted angular team wing + bolder 18px outer accent slash
    const ImVec2 lWing[4] = { c.P(mL, barTop), c.P(214.0f, barTop),
                              c.P(182.0f, subTop), c.P(mL + 36.0f, subTop) };
    c.dl->AddConvexPolyFilled(lWing, 4, c.C(aBase));
    const ImVec2 lStrip[4] = { c.P(mL - 18.0f, barTop), c.P(mL, barTop),
                               c.P(mL + 36.0f, subTop), c.P(mL + 16.0f, subTop) };
    c.dl->AddConvexPolyFilled(lStrip, 4, c.C(awayCol));

    // Right (home) slanted angular team wing + bolder 18px outer accent slash
    const ImVec2 rWing[4] = { c.P(1130.0f, barTop), c.P(mR, barTop),
                              c.P(mR - 36.0f, subTop), c.P(1162.0f, subTop) };
    c.dl->AddConvexPolyFilled(rWing, 4, c.C(hBase));
    const ImVec2 rStrip[4] = { c.P(mR, barTop), c.P(mR + 18.0f, barTop),
                               c.P(mR - 16.0f, subTop), c.P(mR - 36.0f, subTop) };
    c.dl->AddConvexPolyFilled(rStrip, 4, c.C(homeCol));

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

    // Wider & taller elevated center slate block (generous breathing room)
    const float tabW = 274.0f, tabTop = barTop - 22.0f, tabBot = subTop;
    const float tabL = 672.0f - tabW * 0.5f, tabR = 672.0f + tabW * 0.5f;
    c.dl->AddRectFilled(c.P(tabL, tabTop), c.P(tabR, tabBot), c.C(IM_COL32(25, 29, 37, 255)), 5.0f * c.s,
                        ImDrawFlags_RoundCornersTop);
    c.dl->AddRect(c.P(tabL, tabTop), c.P(tabR, tabBot), c.C(kWhite, 0.20f), 5.0f * c.s,
                  ImDrawFlags_RoundCornersTop, 1.0f * c.s);
    c.dl->AddLine(c.P(tabL + 1.0f, tabTop + 1.0f), c.P(672.0f, tabTop + 1.0f), c.C(awayCol), 3.0f * c.s);
    c.dl->AddLine(c.P(672.0f, tabTop + 1.0f), c.P(tabR - 1.0f, tabTop + 1.0f), c.C(homeCol), 3.0f * c.s);

    report_detail::DrawLogoLockup(c, big, g_eqTex.nba, 672.0f, tabTop + 36.0f, 38.0f, alpha);

    const bool tied = (d.away.score == d.home.score);
    const char* pillTxt = report_detail::QuarterLabel(d.quarter, d.isStart, tied);
    const float pillW = 220.0f, pillH = 38.0f, pillY = tabTop + 68.0f;
    c.dl->AddRectFilled(c.P(672.0f - pillW * 0.5f, pillY), c.P(672.0f + pillW * 0.5f, pillY + pillH),
                        c.C(kWhite), 19.0f * c.s);
    hud.Text(pillTxt, 672.0f, pillY + 7.5f, 23.0f, 0.8f, kInk, 0.5f, pillW - 18.0f, true);

    // Upright bold tabular scores (g_wipeDigitFont) + lifted readable mascot names (hudFont)
    char awayScoreStr[12], homeScoreStr[12], awayMascot[32], homeMascot[32];
    std::snprintf(awayScoreStr, sizeof(awayScoreStr), "%d", d.away.score);
    std::snprintf(homeScoreStr, sizeof(homeScoreStr), "%d", d.home.score);
    report_detail::MakeMascot(d.away.teamName, d.away.logoKey, awayMascot, sizeof(awayMascot));
    report_detail::MakeMascot(d.home.teamName, d.home.logoKey, homeMascot, sizeof(homeMascot));

    hud.Text(awayMascot, 378.0f, midY - 19.0f, 34.0f, 1.0f, awayText, 1.0f, 175.0f, true);
    dig.Text(awayScoreStr, 514.0f, midY - 38.0f, 76.0f, 0.0f, kWhite, 1.0f, 128.0f, true);

    dig.Text(homeScoreStr, 830.0f, midY - 38.0f, 76.0f, 0.0f, kWhite, 0.0f, 128.0f, true);
    hud.Text(homeMascot, 966.0f, midY - 19.0f, 34.0f, 1.0f, homeText, 0.0f, 175.0f, true);

    // Slim bottom ticker sub-strip: diagonal team slashes + leaders + split Q1-Q4 line score
    const float subMidY = (subTop + barBot) * 0.5f;
    const float subTxtY = subMidY - 10.5f;

    if (d.away.leader.valid) {
        char buf[80];
        report_detail::FormatLeaderLine(d.away.leader, buf, sizeof(buf));
        const ImVec2 sl[4] = { c.P(76.0f, subMidY - 7.0f), c.P(81.0f, subMidY - 7.0f),
                               c.P(76.0f, subMidY + 7.0f), c.P(71.0f, subMidY + 7.0f) };
        c.dl->AddConvexPolyFilled(sl, 4, c.C(awayText));
        hud.Text(buf, 92.0f, subTxtY, 18.0f, 0.3f, kWhite, 0.0f, 344.0f, false);
    }

    if (d.home.leader.valid) {
        char buf[80];
        report_detail::FormatLeaderLine(d.home.leader, buf, sizeof(buf));
        const ImVec2 sr[4] = { c.P(1268.0f, subMidY - 7.0f), c.P(1273.0f, subMidY - 7.0f),
                               c.P(1268.0f, subMidY + 7.0f), c.P(1263.0f, subMidY + 7.0f) };
        c.dl->AddConvexPolyFilled(sr, 4, c.C(homeText));
        hud.Text(buf, 1252.0f, subTxtY, 18.0f, 0.3f, kWhite, 1.0f, 344.0f, false);
    }

    // Center Q1-Q4 line score: muted Q labels + crisp white played scores
    float qx = 456.0f;
    for (int i = 0; i < 4; ++i) {
        char lbl[8], val[16];
        std::snprintf(lbl, sizeof(lbl), "Q%d ", i + 1);
        if (d.qFilled[i]) std::snprintf(val, sizeof(val), "%d-%d", d.qAway[i], d.qHome[i]);
        else              std::snprintf(val, sizeof(val), "-");
        const float lw = hud.Width(lbl, 19.0f, 0.2f);
        const float vw = hud.Width(val, 19.0f, 0.2f);
        hud.Text(lbl, qx, subTxtY - 0.5f, 19.0f, 0.2f, IM_COL32(204, 212, 224, 255), 0.0f, 0.0f, false);
        hud.Text(val, qx + lw, subTxtY - 0.5f, 19.0f, 0.2f, d.qFilled[i] ? kWhite : IM_COL32(180, 188, 202, 255), 0.0f, 0.0f, d.qFilled[i]);
        qx += lw + vw;
        if (i < 3) {
            hud.Text(" | ", qx, subTxtY + 0.5f, 17.0f, 0.1f, IM_COL32(82, 90, 106, 255), 0.0f, 0.0f, false);
            qx += hud.Width(" | ", 17.0f, 0.1f) + 8.0f;
        }
    }
}
