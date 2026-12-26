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
    const double elapsed = ImGui::GetTime() - g_eq.start;
    const double maxDur  = g_eq.data.isStart ? 5.8 : kEqMaxSec;
    if (elapsed < 0.0 || elapsed >= maxDur) { g_eq.active = false; return; }

    const double inDur   = g_eq.data.isStart ? 0.18 : 0.30;
    const double outDur  = g_eq.data.isStart ? 0.18 : 0.25;
    const float inT   = std::min(static_cast<float>(elapsed / inDur), 1.0f);
    const float outT  = std::min(static_cast<float>((maxDur - elapsed) / outDur), 1.0f);
    const float eIn   = wipe_detail::EaseOutCubic(inT);
    const float eOut  = (outT < 1.0f) ? (1.0f - wipe_detail::EaseInCubic(1.0f - outT)) : 1.0f;
    const float alpha = std::max(0.0f, std::min(eIn, eOut));
    const float slide = (1.0f - eIn) * 140.0f + (1.0f - eOut) * 90.0f;

    if (!g_eqTex.loaded) {
        g_eqTex.loaded   = true;
        g_eqTex.awayLogo = Wipe_LoadTeamLogo3D(g_eq.data.away.logoKey, g_eq.data.away.teamName);
        g_eqTex.homeLogo = Wipe_LoadTeamLogo3D(g_eq.data.home.logoKey, g_eq.data.home.teamName);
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
    const ImU32 aBase  = d.away.primary ? d.away.primary : awayCol;
    const ImU32 hBase  = d.home.primary ? d.home.primary : homeCol;
    const ImU32 kWhite = IM_COL32(255, 255, 255, 255);
    const ImU32 kGold  = IM_COL32(246, 206, 86, 255);
    const ImU32 kInk   = IM_COL32(16, 18, 24, 255);

    // Quarter Option B: full-width bold team-color split wings + dark obsidian center shield
    // Raise isStart slightly higher with a dark bottom skirt to completely cover stock START OF 2ND QTR bar
    const float fullL  = -c.ox / c.s;
    const float fullR  = (sz.x - c.ox) / c.s;
    const float scrBot = (sz.y - c.oy) / c.s + 4.0f;
    const float yLift  = d.isStart ? 38.0f : 0.0f;
    const float barTop = 554.0f - yLift + slide;
    const float subTop = 684.0f - yLift + slide;
    const float barBot = 724.0f - yLift + slide;
    const float midX   = 672.0f;
    const float midY   = (barTop + subTop) * 0.5f;

    // Soft top drop shadow above wings
    c.dl->AddRectFilledMultiColor(
        c.P(fullL, barTop - 22.0f), c.P(fullR, barTop),
        c.C(IM_COL32(0, 0, 0, 0)), c.C(IM_COL32(0, 0, 0, 0)),
        c.C(IM_COL32(0, 0, 0, 120)), c.C(IM_COL32(0, 0, 0, 120)));

    // Full-width split team-color wings
    c.dl->AddRectFilled(c.P(fullL, barTop), c.P(midX, subTop), c.C(aBase));
    c.dl->AddRectFilled(c.P(midX, barTop), c.P(fullR, subTop), c.C(hBase));

    // Subtle darker bottom-edge vignette inside each wing for broadcast contrast
    c.dl->AddRectFilledMultiColor(
        c.P(fullL, barTop), c.P(midX, subTop),
        c.C(IM_COL32(255, 255, 255, 18)), c.C(IM_COL32(0, 0, 0, 0)),
        c.C(IM_COL32(0, 0, 0, 72)), c.C(IM_COL32(0, 0, 0, 96)));
    c.dl->AddRectFilledMultiColor(
        c.P(midX, barTop), c.P(fullR, subTop),
        c.C(IM_COL32(0, 0, 0, 0)), c.C(IM_COL32(255, 255, 255, 18)),
        c.C(IM_COL32(0, 0, 0, 96)), c.C(IM_COL32(0, 0, 0, 72)));

    // Diagonal highlight facets on outer edges matching Option B mockup
    const ImVec2 lFacet[4] = { c.P(fullL, barTop + 6.0f), c.P(fullL + 135.0f, barTop + 6.0f),
                               c.P(fullL + 55.0f, subTop), c.P(fullL, subTop) };
    const ImVec2 rFacet[4] = { c.P(fullR - 135.0f, barTop + 6.0f), c.P(fullR, barTop + 6.0f),
                               c.P(fullR, subTop), c.P(fullR - 55.0f, subTop) };
    c.dl->AddConvexPolyFilled(lFacet, 4, c.C(IM_COL32(255, 255, 255, 24)));
    c.dl->AddConvexPolyFilled(rFacet, 4, c.C(IM_COL32(255, 255, 255, 24)));

    // Crisp top hairline highlight along wings
    c.dl->AddLine(c.P(fullL, barTop + 1.0f), c.P(fullR, barTop + 1.0f), c.C(kWhite, 0.36f), 1.8f * c.s);

    // Full-width slim dark footer bar + flush bottom skirt (covers stock START OF 2ND QTR edge)
    c.dl->AddRectFilled(c.P(fullL, subTop), c.P(fullR, scrBot), c.C(IM_COL32(12, 14, 20, 254)));
    c.dl->AddLine(c.P(fullL, subTop), c.P(fullR, subTop), c.C(kWhite, 0.24f), 1.2f * c.s);

    // Bold matte obsidian center trapezoid shield (angled inward downward)
    const float shTopW = 286.0f, shBotW = 236.0f;
    const float shTop  = barTop - 22.0f;
    const float shBot  = subTop + 12.0f;
    const ImVec2 shOut[4] = {
        c.P(midX - shTopW * 0.5f - 4.0f, shTop - 3.0f), c.P(midX + shTopW * 0.5f + 4.0f, shTop - 3.0f),
        c.P(midX + shBotW * 0.5f + 3.0f, shBot + 3.0f), c.P(midX - shBotW * 0.5f - 3.0f, shBot + 3.0f)
    };
    const ImVec2 shIn[4] = {
        c.P(midX - shTopW * 0.5f, shTop), c.P(midX + shTopW * 0.5f, shTop),
        c.P(midX + shBotW * 0.5f, shBot), c.P(midX - shBotW * 0.5f, shBot)
    };
    c.dl->AddConvexPolyFilled(shOut, 4, c.C(IM_COL32(0, 0, 0, 145)));
    c.dl->AddConvexPolyFilled(shIn, 4, c.C(IM_COL32(18, 20, 26, 255)));
    c.dl->AddPolyline(shIn, 4, c.C(kWhite, 0.30f), ImDrawFlags_Closed, 1.4f * c.s);

    // Center shield contents: bold NBA 2K27 lockup + gold/white END OF 1ST / START OF 2ND
    if (g_eqTex.nba.id != 0) {
        const float nbaH = 54.0f * c.s;
        wipe_detail::DrawLogo(c.dl, g_eqTex.nba, c.P(midX - 74.0f, shTop + 44.0f).x,
                              c.P(midX - 74.0f, shTop + 44.0f).y, nbaH, alpha);
        big.Text("2K27", midX + 24.0f, shTop + 16.0f, 58.0f, 1.4f, kWhite, 0.5f, shTopW - 88.0f, true);
    } else {
        big.Text("2K27", midX, shTop + 16.0f, 60.0f, 1.4f, kWhite, 0.5f, shTopW - 24.0f, true);
    }
    const bool tied = (d.away.score == d.home.score);
    const char* qTxt = report_detail::QuarterLabel(d.quarter, d.isStart, tied);
    c.dl->AddLine(c.P(midX - 90.0f, shTop + 86.0f), c.P(midX + 90.0f, shTop + 86.0f),
                  c.C(kWhite, 0.16f), 1.0f * c.s);
    big.Text(qTxt, midX, shTop + 98.0f, 34.0f, 1.4f, d.isStart ? kWhite : kGold, 0.5f, shBotW - 20.0f, true);

    // Bold upright condensed mascot names + giant crisp scores
    char awayScoreStr[12], homeScoreStr[12], awayMascot[32], homeMascot[32];
    std::snprintf(awayScoreStr, sizeof(awayScoreStr), "%d", d.away.score);
    std::snprintf(homeScoreStr, sizeof(homeScoreStr), "%d", d.home.score);
    report_detail::MakeMascot(d.away.teamName, d.away.logoKey, awayMascot, sizeof(awayMascot));
    report_detail::MakeMascot(d.home.teamName, d.home.logoKey, homeMascot, sizeof(homeMascot));

    const ImU32 aLabelCol = (lineup_detail::Luma(aBase) > 180.0f) ? kInk : kWhite;
    const ImU32 hLabelCol = (lineup_detail::Luma(hBase) > 180.0f) ? kInk : kWhite;
    big.Text(awayMascot, 310.0f, midY - 26.0f, 56.0f, 1.4f, aLabelCol, 0.5f, 210.0f, true);
    dig.Text(awayScoreStr, 480.0f, midY - 40.0f, 94.0f, 0.0f, kWhite, 0.5f, 130.0f, true);

    dig.Text(homeScoreStr, 864.0f, midY - 40.0f, 94.0f, 0.0f, kWhite, 0.5f, 130.0f, true);
    big.Text(homeMascot, 1034.0f, midY - 26.0f, 56.0f, 1.4f, hLabelCol, 0.5f, 210.0f, true);

    // Bottom footer strip: left leader + clean Q1-Q4 line score + right leader
    const float subMidY = (subTop + barBot) * 0.5f;
    const float subTxtY = subMidY - 9.0f;

    if (d.away.leader.valid) {
        char buf[80];
        report_detail::FormatLeaderLine(d.away.leader, buf, sizeof(buf));
        hud.Text(buf, 86.0f, subTxtY, 17.5f, 0.3f, kWhite, 0.0f, 290.0f, false);
    }
    if (d.home.leader.valid) {
        char buf[80];
        report_detail::FormatLeaderLine(d.home.leader, buf, sizeof(buf));
        hud.Text(buf, 1258.0f, subTxtY, 17.5f, 0.3f, kWhite, 1.0f, 290.0f, false);
    }

    // Compact Q1 | Q2 | Q3 | Q4 scoreline in footer center
    char qLine[128] = "";
    char seg[32];
    for (int i = 0; i < 4; ++i) {
        if (i > 0) std::strncat(qLine, "   |   ", sizeof(qLine) - std::strlen(qLine) - 1);
        if (d.qFilled[i]) {
            std::snprintf(seg, sizeof(seg), "Q%d: %d-%d", i + 1, d.qAway[i], d.qHome[i]);
        } else {
            std::snprintf(seg, sizeof(seg), "Q%d: --", i + 1);
        }
        std::strncat(qLine, seg, sizeof(qLine) - std::strlen(qLine) - 1);
    }
    hud.Text(qLine, midX, subTxtY, 17.5f, 0.5f, IM_COL32(226, 232, 240, 255), 0.5f, 520.0f, true);

    // Much bigger overlapping 3D team logos breaking boldly past the top edge of the wing bar
    const float bigLogoSz = 236.0f * c.s;
    const float logoY     = barTop - 4.0f;
    if (g_eqTex.awayLogo.id != 0) {
        c.dl->AddCircleFilled(c.P(116.0f, logoY + 5.0f), 86.0f * c.s, c.C(IM_COL32(0, 0, 0, 92)));
        wipe_detail::DrawLogo(c.dl, g_eqTex.awayLogo, c.P(116.0f, logoY).x,
                              c.P(116.0f, logoY).y, bigLogoSz, alpha);
    }
    if (g_eqTex.homeLogo.id != 0) {
        c.dl->AddCircleFilled(c.P(1228.0f, logoY + 5.0f), 86.0f * c.s, c.C(IM_COL32(0, 0, 0, 92)));
        wipe_detail::DrawLogo(c.dl, g_eqTex.homeLogo, c.P(1228.0f, logoY).x,
                              c.P(1228.0f, logoY).y, bigLogoSz, alpha);
    }
}
