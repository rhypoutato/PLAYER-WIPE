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
    CachedTexture logo2k27{};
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

inline CachedTexture Load2K27Lockup() {
    CachedTexture tex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "2k27", "logo_2k27");
    if (tex.id == 0) tex = Wipe_GetTexture(kPortraitDir, kPortraitDirAlt, "2k27", "logo_2k27_root");
    if (tex.id == 0) tex = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba2k27", "logo_nba2k27");
    return tex;
}

inline void Draw2K27Image(ImDrawList* dl, const CachedTexture& tex,
                          const ImVec2& center, float maxW, float maxH, float alpha) {
    if (!dl || tex.id == 0 || tex.h <= 0 || maxW <= 1.0f || maxH <= 1.0f) return;
    const float ar = static_cast<float>(tex.w) / static_cast<float>(tex.h);
    float drawH = maxH;
    float drawW = drawH * ar;
    if (drawW > maxW) {
        drawW = maxW;
        drawH = drawW / ar;
    }
    const ImVec2 p0(center.x - drawW * 0.5f, center.y - drawH * 0.5f);
    const ImVec2 p1(center.x + drawW * 0.5f, center.y + drawH * 0.5f);
    const ImU32 col = IM_COL32(255, 255, 255, static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f));
    dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(tex.id)),
                 p0, p1, ImVec2(0, 0), ImVec2(1, 1), col);
}

inline void DrawLogoLockup(const lineup_detail::Canvas& c, const lineup_detail::Canvas& big,
                           const CachedTexture& nba, float cx, float cy, float h, float alpha,
                           const CachedTexture& lock2k = CachedTexture{}) {
    if (lock2k.id != 0 && lock2k.h > 0) {
        const float maxH = h * 1.18f * c.s;
        const float maxW = maxH * 2.85f;
        Draw2K27Image(c.dl, lock2k, c.P(cx, cy), maxW, maxH, alpha);
        return;
    }
    // Fallback: small NBA badge + tight red italic "2K" + white "27"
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

inline ImU32 LookupTeamMainColor(const char* logoKey, const char* teamName) {
    struct Entry { const char* key; ImU32 col; };
    static const Entry kTable[] = {
        {"hawks",      IM_COL32(200,  16,  46, 255)}, {"atl", IM_COL32(200,  16,  46, 255)},
        {"celtics",    IM_COL32(  0, 122,  51, 255)}, {"bos", IM_COL32(  0, 122,  51, 255)},
        {"nets",       IM_COL32( 35,  39,  47, 255)}, {"bkn", IM_COL32( 35,  39,  47, 255)},
        {"hornets",    IM_COL32(  0, 120, 140, 255)}, {"cha", IM_COL32(  0, 120, 140, 255)},
        {"bulls",      IM_COL32(206,  17,  65, 255)}, {"chi", IM_COL32(206,  17,  65, 255)},
        {"cavaliers",  IM_COL32(134,   0,  56, 255)}, {"cle", IM_COL32(134,   0,  56, 255)},
        {"mavericks",  IM_COL32(  0,  83, 140, 255)}, {"dal", IM_COL32(  0,  83, 140, 255)},
        {"nuggets",    IM_COL32( 14,  34,  64, 255)}, {"den", IM_COL32( 14,  34,  64, 255)},
        {"pistons",    IM_COL32(200,  16,  46, 255)}, {"det", IM_COL32(200,  16,  46, 255)},
        {"warriors",   IM_COL32( 29,  66, 138, 255)}, {"gsw", IM_COL32( 29,  66, 138, 255)},
        {"rockets",    IM_COL32(206,  17,  65, 255)}, {"hou", IM_COL32(206,  17,  65, 255)},
        {"pacers",     IM_COL32(  0,  45,  98, 255)}, {"ind", IM_COL32(  0,  45,  98, 255)},
        {"clippers",   IM_COL32( 29,  66, 138, 255)}, {"lac", IM_COL32( 29,  66, 138, 255)},
        {"lakers",     IM_COL32( 85,  37, 131, 255)}, {"lal", IM_COL32( 85,  37, 131, 255)},
        {"grizzlies",  IM_COL32( 93, 118, 169, 255)}, {"mem", IM_COL32( 93, 118, 169, 255)},
        {"heat",       IM_COL32(152,   0,  46, 255)}, {"mia", IM_COL32(152,   0,  46, 255)},
        {"bucks",      IM_COL32(  0,  71,  27, 255)}, {"mil", IM_COL32(  0,  71,  27, 255)},
        {"timberwolves", IM_COL32(12, 35,  64, 255)}, {"min", IM_COL32( 12,  35,  64, 255)},
        {"pelicans",   IM_COL32( 12,  35,  64, 255)}, {"nop", IM_COL32( 12,  35,  64, 255)},
        {"knicks",     IM_COL32(  0, 107, 182, 255)}, {"nyk", IM_COL32(  0, 107, 182, 255)},
        {"thunder",    IM_COL32(  0, 122, 193, 255)}, {"okc", IM_COL32(  0, 122, 193, 255)},
        {"magic",      IM_COL32(  0, 119, 192, 255)}, {"orl", IM_COL32(  0, 119, 192, 255)},
        {"76ers",      IM_COL32(  0, 107, 182, 255)}, {"phi", IM_COL32(  0, 107, 182, 255)},
        {"sixers",     IM_COL32(  0, 107, 182, 255)},
        {"suns",       IM_COL32( 29,  17,  96, 255)}, {"phx", IM_COL32( 29,  17,  96, 255)},
        {"blazers",    IM_COL32(224,  58,  62, 255)}, {"por", IM_COL32(224,  58,  62, 255)},
        {"kings",      IM_COL32( 90,  45, 129, 255)}, {"sac", IM_COL32( 90,  45, 129, 255)},
        {"spurs",      IM_COL32( 47,  53,  64, 255)}, {"sas", IM_COL32( 47,  53,  64, 255)},
        {"raptors",    IM_COL32(206,  17,  65, 255)}, {"tor", IM_COL32(206,  17,  65, 255)},
        {"jazz",       IM_COL32(  0,  43,  92, 255)}, {"uta", IM_COL32(  0,  43,  92, 255)},
        {"wizards",    IM_COL32(  0,  43,  92, 255)}, {"was", IM_COL32(  0,  43,  92, 255)},
    };
    auto match = [&](const char* s) -> ImU32 {
        if (!s || !s[0]) return 0;
        char low[64];
        size_t n = 0;
        for (const char* p = s; *p && n + 1 < sizeof(low); ++p)
            low[n++] = static_cast<char>(std::tolower(static_cast<unsigned char>(*p)));
        low[n] = '\0';
        for (const auto& e : kTable) {
            if (std::strstr(low, e.key) != nullptr) return e.col;
        }
        return 0;
    };
    ImU32 hit = match(logoKey);
    if (!hit) hit = match(teamName);
    return hit;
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
        g_eqTex.logo2k27 = report_detail::Load2K27Lockup();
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
    // Pick vibrant team colors (avoid black/near-black primary like POR/BKN washing out wings)
    ImU32 aBase = (awayCol && lineup_detail::Luma(awayCol) >= 42.0f) ? awayCol
                : ((d.away.primary && lineup_detail::Luma(d.away.primary) >= 42.0f) ? d.away.primary
                : IM_COL32(85, 37, 130, 255));
    auto validWingCol = [](ImU32 c) -> bool {
        if (!c) return false;
        const float l = lineup_detail::Luma(c);
        return (l >= 42.0f && l <= 205.0f);
    };
    // Fixed 30-team primary broadcast color overrides jersey tint (e.g. GSW always royal blue, TOR always red)
    const ImU32 aFixed = report_detail::LookupTeamMainColor(d.away.logoKey, d.away.teamName);
    const ImU32 hFixed = report_detail::LookupTeamMainColor(d.home.logoKey, d.home.teamName);
    aBase = aFixed ? aFixed : (validWingCol(awayCol) ? awayCol
          : (validWingCol(d.away.primary) ? d.away.primary : IM_COL32(28, 76, 178, 255)));
    ImU32 hBase = hFixed ? hFixed : (validWingCol(homeCol) ? homeCol
                : (validWingCol(d.home.primary) ? d.home.primary : IM_COL32(204, 34, 46, 255)));
    const ImU32 kWhite  = IM_COL32(255, 255, 255, 255);
    const ImU32 kCyan   = IM_COL32(42, 212, 248, 255);
    const ImU32 kRed2K  = IM_COL32(232, 42, 46, 255);
    const ImU32 kInk    = IM_COL32(16, 18, 24, 255);

    // Option B floating centered rectangle container (NOT full-screen) with clean bottom gap
    // Raise isStart slightly higher so it covers the stock START OF 2ND QTR bar top-to-bottom
    const float mL     = 92.0f;
    const float mR     = 1252.0f;
    const float yLift  = d.isStart ? 36.0f : 0.0f;
    const float barTop = 550.0f - yLift + slide;
    const float subTop = 668.0f - yLift + slide;
    const float barBot = 722.0f - yLift + slide; // slightly taller footer for +40% readable bottom text
    const float midX   = 672.0f;
    const float midY   = (barTop + subTop) * 0.5f;
    const float cardR  = 10.0f * c.s;

    // Soft floating drop shadow under rectangle container
    c.dl->AddRectFilled(c.P(mL - 4.0f, barTop + 8.0f), c.P(mR + 4.0f, barBot + 10.0f),
                        c.C(IM_COL32(0, 0, 0, 145)), cardR + 2.0f * c.s);

    // Variant 1 — Gradient Color wings: bright team primary fading into deeper shade toward center shield
    auto darkenCol = [](ImU32 col, float k) -> ImU32 {
        const int r = static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * k);
        const int g = static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * k);
        const int b = static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * k);
        return IM_COL32(std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(b, 0, 255), 255);
    };
    // Refined broadcast gradient: rich team color fading smoothly into deep obsidian-charcoal (no muddy brown/grey)
    auto mixObs = [](ImU32 col, float t) -> ImU32 {
        const float r = ((col >> IM_COL32_R_SHIFT) & 0xFF) * (1.0f - t) + 18.0f * t;
        const float g = ((col >> IM_COL32_G_SHIFT) & 0xFF) * (1.0f - t) + 22.0f * t;
        const float b = ((col >> IM_COL32_B_SHIFT) & 0xFF) * (1.0f - t) + 32.0f * t;
        return IM_COL32(std::clamp(static_cast<int>(r), 0, 255),
                        std::clamp(static_cast<int>(g), 0, 255),
                        std::clamp(static_cast<int>(b), 0, 255), 255);
    };
    const ImU32 aMid = mixObs(aBase, 0.68f);
    const ImU32 hMid = mixObs(hBase, 0.68f);

    c.dl->AddRectFilledMultiColor(
        c.P(mL, barTop), c.P(midX, subTop),
        c.C(aBase), c.C(aMid), c.C(mixObs(aBase, 0.80f)), c.C(darkenCol(aBase, 0.76f)));
    c.dl->AddRectFilledMultiColor(
        c.P(midX, barTop), c.P(mR, subTop),
        c.C(hMid), c.C(hBase), c.C(darkenCol(hBase, 0.76f)), c.C(mixObs(hBase, 0.80f)));

    // Proper alpha-preserving subtle diagonal accent facets (NO solid white glare bug)
    const ImVec2 lFacet[4] = { c.P(mL + 10.0f, barTop + 2.0f), c.P(mL + 120.0f, barTop + 2.0f),
                               c.P(mL + 52.0f, subTop), c.P(mL + 2.0f, subTop) };
    const ImVec2 rFacet[4] = { c.P(mR - 120.0f, barTop + 2.0f), c.P(mR - 10.0f, barTop + 2.0f),
                               c.P(mR - 2.0f, subTop), c.P(mR - 52.0f, subTop) };
    c.dl->AddConvexPolyFilled(lFacet, 4, wipe_detail::WithAlpha(kWhite, alpha * 0.10f));
    c.dl->AddConvexPolyFilled(rFacet, 4, wipe_detail::WithAlpha(kWhite, alpha * 0.10f));

    // Slim dark rounded footer bar inside floating rectangle (clean gap from screen bottom)
    c.dl->AddRectFilled(c.P(mL, subTop), c.P(mR, barBot),
                        c.C(IM_COL32(14, 16, 23, 250)), cardR, ImDrawFlags_RoundCornersBottom);
    c.dl->AddLine(c.P(mL, subTop), c.P(mR, subTop), c.C(kWhite, 0.14f), 1.0f * c.s);
    c.dl->AddRect(c.P(mL, barTop), c.P(mR, barBot), c.C(kWhite, 0.16f), cardR, 0, 1.0f * c.s);

    // Dark brushed-graphite center trapezoid shield with Option B glowing cyan top accent rim
    const float shTopW = 304.0f, shBotW = 248.0f;
    const float shTop  = barTop - 16.0f;
    const float shBot  = subTop + 10.0f;
    const ImVec2 shOut[4] = {
        c.P(midX - shTopW * 0.5f - 4.0f, shTop - 3.0f), c.P(midX + shTopW * 0.5f + 4.0f, shTop - 3.0f),
        c.P(midX + shBotW * 0.5f + 3.0f, shBot + 3.0f), c.P(midX - shBotW * 0.5f - 3.0f, shBot + 3.0f)
    };
    const ImVec2 shIn[4] = {
        c.P(midX - shTopW * 0.5f, shTop), c.P(midX + shTopW * 0.5f, shTop),
        c.P(midX + shBotW * 0.5f, shBot), c.P(midX - shBotW * 0.5f, shBot)
    };
    c.dl->AddConvexPolyFilled(shOut, 4, c.C(IM_COL32(0, 0, 0, 155)));
    c.dl->AddConvexPolyFilled(shIn, 4, c.C(IM_COL32(20, 23, 30, 255)));
    c.dl->AddPolyline(shIn, 4, c.C(kWhite, 0.18f), ImDrawFlags_Closed, 1.0f * c.s);
    // Refined brushed-silver/gold accent rim along top of center shield (matches 2K27 palette)
    c.dl->AddLine(c.P(midX - shTopW * 0.5f + 4.0f, shTop + 1.0f),
                  c.P(midX + shTopW * 0.5f - 4.0f, shTop + 1.0f), c.C(IM_COL32(236, 240, 248, 255), 0.72f), 2.0f * c.s);
    c.dl->AddLine(c.P(midX - shTopW * 0.5f + 16.0f, shTop + 4.0f),
                  c.P(midX + shTopW * 0.5f - 16.0f, shTop + 4.0f), c.C(IM_COL32(255, 210, 96, 255), 0.34f), 1.4f * c.s);

    // Real game-ready 2k27.png lockup (with fallback to NBA mark + red/white 2K27 text)
    if (g_eqTex.logo2k27.id != 0 && g_eqTex.logo2k27.h > 0) {
        report_detail::Draw2K27Image(c.dl, g_eqTex.logo2k27,
                                     c.P(midX, shTop + 44.0f), 226.0f * c.s, 72.0f * c.s, alpha);
    } else {
        const float lkY = shTop + 16.0f;
        if (g_eqTex.nba.id != 0) {
            const float nbaH = 54.0f * c.s;
            wipe_detail::DrawLogo(c.dl, g_eqTex.nba, c.P(midX - 84.0f, shTop + 44.0f).x,
                                  c.P(midX - 84.0f, shTop + 44.0f).y, nbaH, alpha);
            big.Text("2K", midX - 2.0f, lkY, 60.0f, 0.2f, kRed2K, 1.0f, 84.0f, true);
            big.Text("27", midX + 2.0f, lkY, 60.0f, 0.2f, kWhite, 0.0f, 84.0f, true);
        } else {
            big.Text("2K", midX - 2.0f, lkY, 62.0f, 0.2f, kRed2K, 1.0f, 88.0f, true);
            big.Text("27", midX + 2.0f, lkY, 62.0f, 0.2f, kWhite, 0.0f, 88.0f, true);
        }
    }

    // Wider cyan-trimmed dark pill with BIG bold END OF 1ST / START OF 2ND
    const bool tied = (d.away.score == d.home.score);
    const char* qTxt = report_detail::QuarterLabel(d.quarter, d.isStart, tied);
    const float qPillW = 228.0f, qPillH = 44.0f, qPillY = shBot - 52.0f;
    c.dl->AddRectFilled(c.P(midX - qPillW * 0.5f, qPillY), c.P(midX + qPillW * 0.5f, qPillY + qPillH),
                        c.C(IM_COL32(12, 16, 24, 248)), 22.0f * c.s);
    c.dl->AddRect(c.P(midX - qPillW * 0.5f, qPillY), c.P(midX + qPillW * 0.5f, qPillY + qPillH),
                  c.C(IM_COL32(236, 240, 248, 255), 0.45f), 22.0f * c.s, 0, 1.2f * c.s);
    big.Text(qTxt, midX, qPillY + 5.0f, 34.0f, 1.0f, kWhite, 0.5f, qPillW - 16.0f, true);

    // Bold upright condensed mascot names + giant crisp scores
    char awayScoreStr[12], homeScoreStr[12], awayMascot[32], homeMascot[32];
    std::snprintf(awayScoreStr, sizeof(awayScoreStr), "%d", d.away.score);
    std::snprintf(homeScoreStr, sizeof(homeScoreStr), "%d", d.home.score);
    report_detail::MakeMascot(d.away.teamName, d.away.logoKey, awayMascot, sizeof(awayMascot));
    report_detail::MakeMascot(d.home.teamName, d.home.logoKey, homeMascot, sizeof(homeMascot));

    const ImU32 aLabelCol = (lineup_detail::Luma(aBase) > 180.0f) ? kInk : kWhite;
    const ImU32 hLabelCol = (lineup_detail::Luma(hBase) > 180.0f) ? kInk : kWhite;
    // Soft single drop shadow + mirror-aligned mascots hugging each score symmetrically
    auto drawSoftMascot = [&](const char* s, float x, float y, ImU32 fillCol, float align) {
        const ImU32 shCol = (fillCol == kInk)
            ? wipe_detail::WithAlpha(kWhite, alpha * 0.42f)
            : IM_COL32(8, 10, 14, static_cast<int>(alpha * 120.0f));
        big.Text(s, x + 1.6f, y + 1.8f, 54.0f, 1.2f, shCol, align, 212.0f, false);
        big.Text(s, x,        y,        54.0f, 1.2f, fillCol, align, 212.0f, false);
    };
    drawSoftMascot(awayMascot, 404.0f, midY - 21.0f, aLabelCol, 1.0f);
    dig.Text(awayScoreStr, 466.0f, midY - 38.0f, 88.0f, 0.0f, kWhite, 0.5f, 120.0f, true);

    dig.Text(homeScoreStr, 878.0f, midY - 38.0f, 88.0f, 0.0f, kWhite, 0.5f, 120.0f, true);
    drawSoftMascot(homeMascot, 940.0f, midY - 21.0f, hLabelCol, 0.0f);

    // Bottom footer strip: left leader + clean Q1-Q4 line score + right leader
    const float subMidY = (subTop + barBot) * 0.5f;
    const float subTxtY = subMidY - 12.0f;

    if (d.away.leader.valid) {
        char buf[80];
        report_detail::FormatLeaderLine(d.away.leader, buf, sizeof(buf));
        hud.Text(buf, mL + 110.0f, subTxtY, 23.0f, 0.3f, kWhite, 0.0f, 320.0f, false);
    }
    if (d.home.leader.valid) {
        char buf[80];
        report_detail::FormatLeaderLine(d.home.leader, buf, sizeof(buf));
        hud.Text(buf, mR - 110.0f, subTxtY, 23.0f, 0.3f, kWhite, 1.0f, 320.0f, false);
    }

    char qLine[128] = "";
    char seg[32];
    for (int i = 0; i < 4; ++i) {
        if (i > 0) std::strncat(qLine, "  |  ", sizeof(qLine) - std::strlen(qLine) - 1);
        if (d.qFilled[i]) std::snprintf(seg, sizeof(seg), " Q%d: %d-%d ", i + 1, d.qAway[i], d.qHome[i]);
        else              std::snprintf(seg, sizeof(seg), "Q%d: --", i + 1);
        std::strncat(qLine, seg, sizeof(qLine) - std::strlen(qLine) - 1);
    }
    hud.Text(qLine, midX, subTxtY, 23.0f, 0.4f, IM_COL32(236, 240, 248, 255), 0.5f, 470.0f, true);

    // Much bigger overlapping 3D team logos, auto-equalized visually, ZERO black circle behind them
    const float visLogoSz = 188.0f * c.s;
    const float logoY     = midY - 12.0f;
    if (g_eqTex.awayLogo.id != 0) {
        const ImVec2 lp = c.P(mL + 28.0f, logoY);
        wipe_detail::DrawLogoNormalized(c.dl, g_eqTex.awayLogo, lp.x, lp.y, visLogoSz, alpha);
    }
    if (g_eqTex.homeLogo.id != 0) {
        const ImVec2 rp = c.P(mR - 28.0f, logoY);
        wipe_detail::DrawLogoNormalized(c.dl, g_eqTex.homeLogo, rp.x, rp.y, visLogoSz, alpha);
    }
}
