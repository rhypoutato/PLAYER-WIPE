#pragma once
// Phase 2: End of Quarter (EQ1-C Final — Simple Clean Broadcast Ticker, Oversized Overlapping Logos)
// Include after starting_lineup.h (uses player_wipe.h textures/fonts + lineup_detail::Canvas).
#include "starting_lineup.h"

static constexpr double kEqMaxSec = 10.0; // auto-dismiss safety cap; also dismissed on EVT_QuarterStart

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
        {"hornets",    IM_COL32(  0, 120, 140, 255)}, {"cha", IM_COL32(  0, 120, 140, 255)},
        {"nets",       IM_COL32( 35,  39,  47, 255)}, {"bkn", IM_COL32( 35,  39,  47, 255)},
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
        {"hawks","ATL"},{"celtics","BOS"},{"hornets","CHA"},{"nets","BKN"},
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
    const double maxDur  = g_eq.data.isStart ? 5.5 : kEqMaxSec;
    if (elapsed < 0.0 || elapsed >= maxDur) { g_eq.active = false; return; }

    const double inDur  = 0.22;
    const double outDur = 0.22;
    const float inT   = std::min(static_cast<float>(elapsed / inDur), 1.0f);
    const float outT  = std::min(static_cast<float>((maxDur - elapsed) / outDur), 1.0f);
    const float eIn   = wipe_detail::EaseOutCubic(inT);
    const float eOut  = (outT < 1.0f) ? (1.0f - wipe_detail::EaseInCubic(1.0f - outT)) : 1.0f;
    const float alpha = std::max(0.0f, std::min(eIn, eOut));
    const float slideX = (1.0f - eIn) * -28.0f + (1.0f - eOut) * -18.0f;

    if (!g_eqTex.loaded) {
        g_eqTex.loaded   = true;
        g_eqTex.awayLogo = Wipe_LoadTeamLogo3D(g_eq.data.away.logoKey, g_eq.data.away.teamName);
        g_eqTex.homeLogo = Wipe_LoadTeamLogo3D(g_eq.data.home.logoKey, g_eq.data.home.teamName);
        g_eqTex.nba      = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo");
        g_eqTex.logo2k27 = report_detail::Load2K27Lockup();
    }

    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    const float u = std::clamp(sz.y / 720.0f, 0.55f, 2.0f);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* fLbl = g_sbCondFont ? g_sbCondFont : (g_wipeNarrowFont ? g_wipeNarrowFont : ImGui::GetFont());
    ImFont* fNum = g_sbWideFont ? g_sbWideFont : (g_wipeDigitFont ? g_wipeDigitFont : fLbl);

    auto A = [alpha](ImU32 col) -> ImU32 {
        const int a = static_cast<int>(((col >> IM_COL32_A_SHIFT) & 0xFF) * alpha);
        return (col & 0x00FFFFFFu) | (static_cast<ImU32>(std::clamp(a, 0, 255)) << IM_COL32_A_SHIFT);
    };
    auto ScaleCol = [](ImU32 col, float k) -> ImU32 {
        const int r = std::clamp(static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * k), 0, 255);
        const int g = std::clamp(static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * k), 0, 255);
        const int b = std::clamp(static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * k), 0, 255);
        return IM_COL32(r, g, b, (col >> IM_COL32_A_SHIFT) & 0xFF);
    };
    auto DrawCentered = [&](ImFont* f, float cx, float cy, float fsz, ImU32 col, const char* txt) {
        const ImVec2 ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt);
        dl->AddText(f, fsz, ImVec2(cx - ts.x * 0.5f, cy - ts.y * 0.5f), A(col), txt);
    };

    const QuarterReportData& d = g_eq.data;
    ImU32 awayCol = 0, homeCol = 0;
    report_detail::PickTeamColors(d.away, d.home, awayCol, homeCol);
    const ImU32 aCol = (awayCol && lineup_detail::Luma(awayCol) >= 34.0f) ? awayCol : IM_COL32(42, 82, 138, 255);
    const ImU32 hCol = (homeCol && lineup_detail::Luma(homeCol) >= 34.0f) ? homeCol : IM_COL32(148, 36, 52, 255);

    // Compact metallic-slate corner box (1000030010.png style) — bottom-left anchor
    const float cardW = 248.0f * u;
    const float hdrH  = 29.0f * u;
    const float bodyH = 122.0f * u;
    const float cardH = hdrH + bodyH;
    const float x0    = std::floor(30.0f * u + slideX * u);
    const float y0    = std::floor(sz.y - 28.0f * u - cardH);
    const float x1    = x0 + cardW;
    const float y1    = y0 + cardH;
    const float midX  = x0 + cardW * 0.5f;

    // Grounded soft shadow
    dl->AddRectFilled(ImVec2(x0 + 3.0f * u, y0 + 5.0f * u), ImVec2(x1 + 3.0f * u, y1 + 5.0f * u),
                      A(IM_COL32(0, 0, 0, 140)), 3.0f * u);

    // Brushed metallic top header bar ("END OF 1ST QTR" / "HALFTIME" / "START OF 2ND QTR")
    dl->AddRectFilledMultiColor(
        ImVec2(x0, y0), ImVec2(midX, y0 + hdrH),
        A(IM_COL32(152, 158, 168, 252)), A(IM_COL32(232, 236, 242, 252)),
        A(IM_COL32(194, 200, 210, 252)), A(IM_COL32(124, 130, 140, 252))
    );
    dl->AddRectFilledMultiColor(
        ImVec2(midX, y0), ImVec2(x1, y0 + hdrH),
        A(IM_COL32(232, 236, 242, 252)), A(IM_COL32(152, 158, 168, 252)),
        A(IM_COL32(124, 130, 140, 252)), A(IM_COL32(194, 200, 210, 252))
    );

    char hdr[48];
    const int q = std::max(1, d.quarter);
    static const char* kOrd[4] = { "1ST", "2ND", "3RD", "4TH" };
    if (d.isStart) {
        if (q <= 4) std::snprintf(hdr, sizeof(hdr), "START OF %s QTR", kOrd[q - 1]);
        else        std::snprintf(hdr, sizeof(hdr), "START OF OT%d", q - 4);
    } else {
        if (q == 2)      std::snprintf(hdr, sizeof(hdr), "HALFTIME");
        else if (q < 4)  std::snprintf(hdr, sizeof(hdr), "END OF %s QTR", kOrd[q - 1]);
        else if (q == 4) std::snprintf(hdr, sizeof(hdr), "FINAL");
        else             std::snprintf(hdr, sizeof(hdr), "END OF OT%d", q - 4);
    }
    DrawCentered(fLbl, midX, y0 + hdrH * 0.5f, 16.5f * u, IM_COL32(14, 17, 22, 255), hdr);

    // Split two-team slate body
    const float by0 = y0 + hdrH;
    dl->AddRectFilledMultiColor(
        ImVec2(x0, by0), ImVec2(midX, y1),
        A(ScaleCol(aCol, 0.55f)), A(IM_COL32(28, 32, 40, 245)),
        A(IM_COL32(12, 14, 18, 250)), A(ScaleCol(aCol, 0.30f))
    );
    dl->AddRectFilledMultiColor(
        ImVec2(midX, by0), ImVec2(x1, y1),
        A(IM_COL32(28, 32, 40, 245)), A(ScaleCol(hCol, 0.55f)),
        A(ScaleCol(hCol, 0.30f)), A(IM_COL32(12, 14, 18, 250))
    );

    // Header shadow lip + crisp hairline divider & outer frame
    dl->AddRectFilledMultiColor(
        ImVec2(x0, by0), ImVec2(x1, by0 + 4.0f * u),
        A(IM_COL32(0, 0, 0, 95)), A(IM_COL32(0, 0, 0, 95)),
        A(IM_COL32(0, 0, 0, 0)),  A(IM_COL32(0, 0, 0, 0))
    );
    dl->AddLine(ImVec2(midX, by0 + 8.0f * u), ImVec2(midX, y1 - 8.0f * u), A(IM_COL32(255, 255, 255, 68)), 1.0f * u);
    dl->AddLine(ImVec2(x0, by0), ImVec2(x1, by0), A(IM_COL32(255, 255, 255, 130)), 1.2f * u);
    dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), A(IM_COL32(230, 236, 245, 195)), 2.0f * u, 0, 1.5f * u);

    // Draw both teams: crisp metallic ring + larger logo + readable ABBREV + heavy score
    auto DrawSide = [&](float cx, const ReportTeamStats& tm, const CachedTexture& logo, ImU32 tCol) {
        const float ringCy = by0 + 42.0f * u;
        const float rOuter = 33.0f * u;
        dl->AddCircleFilled(ImVec2(cx, ringCy), rOuter, A(IM_COL32(12, 15, 22, 225)), 36);
        dl->AddCircle(ImVec2(cx, ringCy), rOuter - 1.5f * u, A(IM_COL32(255, 255, 255, 42)), 36, 1.0f * u);
        dl->AddCircle(ImVec2(cx, ringCy), rOuter, A(ScaleCol(tCol, 1.25f)), 36, 2.4f * u);
        if (logo.id != 0 && logo.w > 0 && logo.h > 0) {
            const float maxD = 58.0f * u;
            const float asp = static_cast<float>(logo.w) / static_cast<float>(logo.h);
            float lw = maxD, lh = maxD / asp;
            if (lh > maxD) { lh = maxD; lw = maxD * asp; }
            dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(logo.id)),
                         ImVec2(cx - lw * 0.5f, ringCy - lh * 0.5f),
                         ImVec2(cx + lw * 0.5f, ringCy + lh * 0.5f),
                         ImVec2(0, 0), ImVec2(1, 1), A(IM_COL32(255, 255, 255, 255)));
        }
        char abBuf[12], scBuf[12];
        std::snprintf(abBuf, sizeof(abBuf), "%s", tm.abbrev[0] ? tm.abbrev : "TM");
        std::snprintf(scBuf, sizeof(scBuf), "%d", tm.score);
        DrawCentered(fLbl, cx, by0 + 84.0f * u, 20.0f * u, IM_COL32(226, 232, 242, 255), abBuf);
        DrawCentered(fNum, cx, by0 + 106.0f * u, 33.0f * u, IM_COL32(255, 255, 255, 255), scBuf);
    };

    DrawSide(x0 + cardW * 0.25f, d.away, g_eqTex.awayLogo, aCol);
    DrawSide(x0 + cardW * 0.75f, d.home, g_eqTex.homeLogo, hCol);
}