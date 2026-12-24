#pragma once
// Phase 2: End of Quarter (EQ1-C — Full-Width Edge-to-Edge Broadcast Ticker)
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
    int             quarter; // 1, 2, 3, or 4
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
    const float fSize = h * 0.92f;
    const float k2kW  = big.Width("2K", fSize, -1.0f);
    const float k27W  = big.Width("27", fSize, -1.0f);
    const float nbaW  = (nba.id != 0) ? (h * 0.56f) : 0.0f;
    const float gap   = (nba.id != 0) ? 7.0f : 0.0f;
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
    // Common NBA mascot/name abbreviations so the ticker reads cleanly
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

inline const char* QuarterLabel(int q) {
    switch (q) {
        case 1: return "END OF 1ST";
        case 2: return "END OF 2ND";
        case 3: return "END OF 3RD";
        case 4: return "END OF 4TH";
        default: return "END OF QTR";
    }
}

} // namespace report_detail

inline void EndQuarter_Draw() {
    if (!g_eq.active) return;
    const double elapsed = ImGui::GetTime() - g_eq.start;
    if (elapsed < 0.0 || elapsed >= kEqMaxSec) { g_eq.active = false; return; }

    const float in    = std::min(static_cast<float>(elapsed / 0.24), 1.0f);
    const float out   = std::min(static_cast<float>((kEqMaxSec - elapsed) / 0.24), 1.0f);
    const float alpha = std::max(0.0f, std::min(in, out));
    const float slide = (1.0f - wipe_detail::EaseOutCubic(in)) * 120.0f;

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
    const ImU32 awayCol = d.away.secondary ? d.away.secondary : IM_COL32(200, 32, 48, 255);
    const ImU32 homeCol = d.home.secondary ? d.home.secondary : IM_COL32(0, 140, 72, 255);
    const ImU32 kWhite  = IM_COL32(255, 255, 255, 255);
    const ImU32 kMuted  = IM_COL32(170, 178, 192, 255);

    // Full-width edge-to-edge bottom coordinates anchored flush to bottom
    const float barTop  = 576.0f + slide;
    const float subTop  = 706.0f + slide;
    const float barBot  = 756.0f + slide;
    const float barLeft = -c.ox / c.s;
    const float barRgt  = (sz.x - c.ox) / c.s;

    // Main matte #121419 ticker background
    c.dl->AddRectFilled(c.P(barLeft, barTop), c.P(barRgt, barBot), c.C(IM_COL32(18, 20, 25, 248)));
    // Darker bottom ticker sub-strip
    c.dl->AddRectFilled(c.P(barLeft, subTop), c.P(barRgt, barBot), c.C(IM_COL32(11, 13, 17, 252)));
    // Hairline top border & sub-strip divider
    c.dl->AddLine(c.P(barLeft, barTop), c.P(barRgt, barTop), c.C(kWhite, 0.16f), 1.0f * c.s);
    c.dl->AddLine(c.P(barLeft, subTop), c.P(barRgt, subTop), c.C(kWhite, 0.12f), 1.0f * c.s);

    // Diagonal left (away) and right (home) team accent caps
    const ImVec2 leftCap[4] = {
        c.P(barLeft, barTop), c.P(barLeft + 62.0f, barTop),
        c.P(barLeft + 92.0f, subTop), c.P(barLeft, subTop)
    };
    c.dl->AddConvexPolyFilled(leftCap, 4, c.C(awayCol));

    const ImVec2 rightCap[4] = {
        c.P(barRgt - 62.0f, barTop), c.P(barRgt, barTop),
        c.P(barRgt, subTop), c.P(barRgt - 92.0f, subTop)
    };
    c.dl->AddConvexPolyFilled(rightCap, 4, c.C(homeCol));

    // Raised overlapping center tab sitting slightly above top seam
    const float tabW = 410.0f, tabTop = barTop - 16.0f, tabBot = subTop;
    const float tabL = 672.0f - tabW * 0.5f, tabR = 672.0f + tabW * 0.5f;
    c.dl->AddRectFilled(c.P(tabL, tabTop), c.P(tabR, tabBot), c.C(IM_COL32(23, 26, 33, 255)), 6.0f * c.s,
                        ImDrawFlags_RoundCornersTop);
    c.dl->AddRect(c.P(tabL, tabTop), c.P(tabR, tabBot), c.C(kWhite, 0.18f), 6.0f * c.s,
                  ImDrawFlags_RoundCornersTop, 1.0f * c.s);
    // Split accent top hairline on raised tab
    c.dl->AddLine(c.P(tabL + 4.0f, tabTop), c.P(672.0f, tabTop), c.C(awayCol), 2.5f * c.s);
    c.dl->AddLine(c.P(672.0f, tabTop), c.P(tabR - 4.0f, tabTop), c.C(homeCol), 2.5f * c.s);

    // Inside raised center tab: red pill "END OF 1ST" + NBA 2K27 lockup
    const float pillX = tabL + 22.0f, pillY = barTop + 26.0f, pillW = 192.0f, pillH = 44.0f;
    c.dl->AddRectFilled(c.P(pillX, pillY), c.P(pillX + pillW, pillY + pillH),
                        c.C(IM_COL32(198, 28, 44, 255)), 22.0f * c.s);
    c.Text(report_detail::QuarterLabel(d.quarter), pillX + pillW * 0.5f, pillY + 9.0f, 26.0f, 0.8f,
           kWhite, 0.5f, pillW - 18.0f, true);
    report_detail::DrawLogoLockup(c, big, g_eqTex.nba, tabR - 102.0f, pillY + pillH * 0.5f, 38.0f, alpha);

    // Away side: logo + abbrev + huge score
    char awayScoreStr[12], homeScoreStr[12];
    std::snprintf(awayScoreStr, sizeof(awayScoreStr), "%d", d.away.score);
    std::snprintf(homeScoreStr, sizeof(homeScoreStr), "%d", d.home.score);
    const float midY = (barTop + subTop) * 0.5f;
    if (g_eqTex.awayLogo.id != 0)
        wipe_detail::DrawLogo(c.dl, g_eqTex.awayLogo, c.P(142, midY).x, c.P(142, midY).y, 82.0f * c.s, alpha);
    big.Text(d.away.abbrev, 206.0f, midY - 26.0f, 52.0f, 1.0f, kWhite, 0.0f, 118.0f, true);
    big.Text(awayScoreStr, 428.0f, midY - 46.0f, 92.0f, 0.0f, kWhite, 1.0f, 160.0f, true);

    // Home side: huge score + abbrev + logo
    big.Text(homeScoreStr, 916.0f, midY - 46.0f, 92.0f, 0.0f, kWhite, 0.0f, 160.0f, true);
    big.Text(d.home.abbrev, 1138.0f, midY - 26.0f, 52.0f, 1.0f, kWhite, 1.0f, 118.0f, true);
    if (g_eqTex.homeLogo.id != 0)
        wipe_detail::DrawLogo(c.dl, g_eqTex.homeLogo, c.P(1202, midY).x, c.P(1202, midY).y, 82.0f * c.s, alpha);

    // Bottom ticker strip: Away leader (left) | Q1–Q4 splits (center) | Home leader (right)
    const float subMidY = (subTop + barBot) * 0.5f;
    const float subTxtY = subMidY - 12.0f;

    if (d.away.leader.valid) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%s  %d PTS", d.away.leader.lastName, d.away.leader.pts);
        c.dl->AddCircleFilled(c.P(58.0f, subMidY), 4.5f * c.s, c.C(awayCol));
        c.Text(buf, 74.0f, subTxtY, 22.0f, 0.6f, kWhite, 0.0f, 300.0f, true);
    }

    if (d.home.leader.valid) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%s  %d PTS", d.home.leader.lastName, d.home.leader.pts);
        c.dl->AddCircleFilled(c.P(1286.0f, subMidY), 4.5f * c.s, c.C(homeCol));
        c.Text(buf, 1270.0f, subTxtY, 22.0f, 0.6f, kWhite, 1.0f, 300.0f, true);
    }

    // Center quarter split line: Q1 31–26 | Q2 – | Q3 – | Q4 –
    char qLine[128] = {};
    size_t pos = 0;
    for (int i = 0; i < 4; ++i) {
        if (i > 0 && pos < sizeof(qLine)) pos += std::snprintf(qLine + pos, sizeof(qLine) - pos, "   |   ");
        if (d.qFilled[i])
            pos += std::snprintf(qLine + pos, sizeof(qLine) - pos, "Q%d  %d–%d", i + 1, d.qAway[i], d.qHome[i]);
        else
            pos += std::snprintf(qLine + pos, sizeof(qLine) - pos, "Q%d  –", i + 1);
    }
    c.Text(qLine, 672.0f, subTxtY, 22.0f, 0.4f, kMuted, 0.5f, 540.0f, false);
}
