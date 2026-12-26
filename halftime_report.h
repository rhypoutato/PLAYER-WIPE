#pragma once
// Phase 3: Halftime Intro (Option 2 — Parallel Split Wings + Curtain) & Halftime Report (Option A — Framed Card)
// Include after end_quarter.h (reuses ReportTeamStats, QuarterReportData, Canvas, and textures).
#include "end_quarter.h"

static constexpr double kHtMaxSec = 18.0; // auto-dismiss safety cap; also dismissed on EVT_QuarterStart(3)

struct HalftimeState {
    bool              active;
    double            start;
    QuarterReportData data;
};

struct HalftimeTexCache {
    bool          loaded = false;
    CachedTexture awayLogo{};
    CachedTexture homeLogo{};
    CachedTexture nba{};
    CachedTexture bgTex{};
    CachedTexture leaderPic{};
};

inline HalftimeState    g_ht    = {};
inline HalftimeTexCache g_htTex = {};

inline void Halftime_Trigger(const QuarterReportData& data) {
    EndQuarter_Dismiss();
    Wipe_Dismiss();
    Lineup_Dismiss();
    g_htTex     = {};
    g_ht.data   = data;
    g_ht.start  = ImGui::GetTime();
    g_ht.active = true;
}

inline void Halftime_Dismiss() { g_ht.active = false; }

namespace halftime_detail {

inline ImU32 ScaleRgb(ImU32 col, float k) {
    const int r = std::clamp(static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * k), 0, 255);
    const int g = std::clamp(static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * k), 0, 255);
    const int b = std::clamp(static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * k), 0, 255);
    const int a = (col >> IM_COL32_A_SHIFT) & 0xFF;
    return IM_COL32(r, g, b, a);
}

inline void SlantQuad(const lineup_detail::Canvas& c, float xMidL, float xMidR,
                      float yTop, float yBot, float slope, ImU32 col) {
    const ImVec2 q[4] = {
        c.P(xMidL + (yTop - 378.0f) * slope, yTop),
        c.P(xMidR + (yTop - 378.0f) * slope, yTop),
        c.P(xMidR + (yBot - 378.0f) * slope, yBot),
        c.P(xMidL + (yBot - 378.0f) * slope, yBot),
    };
    c.dl->AddConvexPolyFilled(q, 4, col);
}

inline void DrawCompareBar(const lineup_detail::Canvas& c, const lineup_detail::Canvas& dig,
                           float x, float y, float w,
                           const char* label, int awayVal, int homeVal,
                           ImU32 awayCol, ImU32 homeCol) {
    const ImU32 kWhite = IM_COL32(255, 255, 255, 255);
    const ImU32 kTrack = IM_COL32(58, 65, 80, 255);

    const float numW = 34.0f;
    const float lblW = 50.0f;
    const float barW = (w - numW * 2.0f - lblW) * 0.5f;
    const float barH = 9.0f;
    const float barY = y + 7.0f;
    const float midX = x + w * 0.5f;

    char aBuf[16], hBuf[16];
    std::snprintf(aBuf, sizeof(aBuf), "%d", awayVal);
    std::snprintf(hBuf, sizeof(hBuf), "%d", homeVal);

    dig.Text(aBuf, x + numW - 6.0f, y - 0.5f, 22.0f, 0.0f, kWhite, 1.0f, numW, false);
    c.Text(label, midX, y + 1.5f, 17.0f, 0.5f, IM_COL32(204, 212, 226, 255), 0.5f, lblW, false);
    dig.Text(hBuf, x + w - numW + 6.0f, y - 0.5f, 22.0f, 0.0f, kWhite, 0.0f, numW, false);

    const float sum = static_cast<float>(std::max(1, awayVal + homeVal));
    const float aFrac = std::clamp(static_cast<float>(awayVal) / sum, 0.08f, 0.92f);
    const float hFrac = std::clamp(static_cast<float>(homeVal) / sum, 0.08f, 0.92f);

    const float lStart = midX - lblW * 0.5f - barW;
    const float lEnd   = midX - lblW * 0.5f;
    c.dl->AddRectFilled(c.P(lStart, barY), c.P(lEnd, barY + barH), c.C(kTrack), 4.5f * c.s);
    c.dl->AddRectFilled(c.P(lEnd - barW * aFrac, barY), c.P(lEnd, barY + barH), c.C(awayCol), 4.5f * c.s);

    const float rStart = midX + lblW * 0.5f;
    const float rEnd   = midX + lblW * 0.5f + barW;
    c.dl->AddRectFilled(c.P(rStart, barY), c.P(rEnd, barY + barH), c.C(kTrack), 4.5f * c.s);
    c.dl->AddRectFilled(c.P(rStart, barY), c.P(rStart + barW * hFrac, barY + barH), c.C(homeCol), 4.5f * c.s);
}

} // namespace halftime_detail

inline void Halftime_Draw() {
    if (!g_ht.active) return;
    const double elapsed = ImGui::GetTime() - g_ht.start;
    if (elapsed < 0.0 || elapsed >= kHtMaxSec) { g_ht.active = false; return; }

    const float in    = std::min(static_cast<float>(elapsed / 0.28), 1.0f);
    const float out   = std::min(static_cast<float>((kHtMaxSec - elapsed) / 0.25), 1.0f);
    const float alpha = std::max(0.0f, std::min(in, out));
    const float ease  = wipe_detail::EaseOutCubic(in);

    const QuarterReportData& d = g_ht.data;
    const bool awayLeads = (d.away.leader.pts > d.home.leader.pts) ||
                           (d.away.leader.pts == d.home.leader.pts && d.away.score >= d.home.score);
    const ReportTeamStats& leadTeam = awayLeads ? d.away : d.home;
    const ReportPlayerLeader& lead  = leadTeam.leader;

    if (!g_htTex.loaded) {
        g_htTex.loaded   = true;
        g_htTex.awayLogo = Wipe_LoadTeamLogo(d.away.logoKey, d.away.teamName);
        g_htTex.homeLogo = Wipe_LoadTeamLogo(d.home.logoKey, d.home.teamName);
        g_htTex.nba      = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo");
        g_htTex.bgTex    = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "title_bg", "logo");
        if (lead.valid) {
            CachedTexture pic = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, lead.portraitKey, "ht");
            if (pic.id == 0 && lead.portraitId != 0) {
                char idKey[16];
                std::snprintf(idKey, sizeof(idKey), "%u", static_cast<unsigned>(lead.portraitId));
                pic = Wipe_GetPortrait(kStart5Dir, kStart5DirAlt, idKey, "htid");
            }
            if (pic.id == 0) pic = Wipe_GetPortrait(kPwipeDir, kPwipeDirAlt, lead.portraitKey, "htw");
            g_htTex.leaderPic = pic;
        }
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
    dig.font = g_wipeDigitFont ? g_wipeDigitFont : c.font;

    const ImU32 kWhite  = IM_COL32(255, 255, 255, 255);
    const ImU32 kMuted  = IM_COL32(174, 182, 196, 255);
    const ImU32 kDarkBg = IM_COL32(10, 11, 14, 255);
    ImU32 awayCol = 0, homeCol = 0;
    report_detail::PickTeamColors(d.away, d.home, awayCol, homeCol);
    const ImU32 leadCol = awayLeads ? awayCol : homeCol;
    const ImU32 aBase   = d.away.primary ? d.away.primary : awayCol;
    const ImU32 hBase   = d.home.primary ? d.home.primary : homeCol;

    char aScoreStr[12], hScoreStr[12];
    std::snprintf(aScoreStr, sizeof(aScoreStr), "%d", d.away.score);
    std::snprintf(hScoreStr, sizeof(hScoreStr), "%d", d.home.score);

    // -----------------------------------------------------------------------
    // 0) 1.50s HALFTIME INTRO BUMPER — Option 2 (Parallel '/' Split Wings)
    //    Matches Titlecard cohesion with visible curtain + bottom white mesh trim
    // -----------------------------------------------------------------------
    static constexpr double kHtIntroSec = 1.50;
    static constexpr double kHtWipeSec  = 0.30;
    if (elapsed < kHtIntroSec) {
        const float iT     = std::min(static_cast<float>(elapsed / 0.30), 1.0f);
        const float iE     = wipe_detail::EaseOutCubic(iT);
        const float fullL  = -c.ox / c.s, fullR = (sz.x - c.ox) / c.s;
        const float fullT  = -c.oy / c.s, fullB = (sz.y - c.oy) / c.s;
        const float kSlope = -235.0f / 756.0f;
        const float slideW = (1.0f - iE) * 260.0f;
        const float lSeam  = 312.0f - slideW;
        const float rSeam  = 1032.0f + slideW;

        c.dl->AddRectFilled(ImVec2(0, 0), sz, kDarkBg);

        // Left & right parallel '/' team wings with diagonal speed bands
        halftime_detail::SlantQuad(c, fullL - 120.0f, lSeam + 18.0f, fullT, fullB, kSlope, aBase);
        halftime_detail::SlantQuad(c, 52.0f - slideW, 134.0f - slideW, fullT, fullB, kSlope,
                                   wipe_detail::WithAlpha(awayCol, 0.92f));
        halftime_detail::SlantQuad(c, 152.0f - slideW, 198.0f - slideW, fullT, fullB, kSlope,
                                   wipe_detail::WithAlpha(halftime_detail::ScaleRgb(aBase, 1.24f), 0.34f));
        halftime_detail::SlantQuad(c, 224.0f - slideW, 250.0f - slideW, fullT, fullB, kSlope,
                                   wipe_detail::WithAlpha(halftime_detail::ScaleRgb(aBase, 0.68f), 0.45f));

        halftime_detail::SlantQuad(c, rSeam - 18.0f, fullR + 120.0f, fullT, fullB, kSlope, hBase);
        halftime_detail::SlantQuad(c, 1084.0f + slideW, 1134.0f + slideW, fullT, fullB, kSlope,
                                   IM_COL32(8, 9, 12, 230));
        halftime_detail::SlantQuad(c, 1152.0f + slideW, 1202.0f + slideW, fullT, fullB, kSlope,
                                   wipe_detail::WithAlpha(halftime_detail::ScaleRgb(hBase, 1.24f), 0.34f));
        halftime_detail::SlantQuad(c, 1218.0f + slideW, 1262.0f + slideW, fullT, fullB, kSlope,
                                   wipe_detail::WithAlpha(halftime_detail::ScaleRgb(hBase, 0.70f), 0.45f));

        // Oversized subtle team logos inside wings (masked by center curtain panel)
        const float logoSz = 490.0f * c.s;
        if (g_htTex.awayLogo.id != 0) {
            const ImVec2 lc = c.P(158.0f - slideW * 0.55f, 382.0f);
            wipe_detail::DrawLogo(c.dl, g_htTex.awayLogo, lc.x, lc.y, logoSz, 0.78f);
        }
        if (g_htTex.homeLogo.id != 0) {
            const ImVec2 rc = c.P(1186.0f + slideW * 0.55f, 382.0f);
            wipe_detail::DrawLogo(c.dl, g_htTex.homeLogo, rc.x, rc.y, logoSz, 0.78f);
        }

        // Center parallel '/' curtain parallelogram (full opacity so monograms & white mesh trim pop)
        const ImVec2 pTL = c.P(lSeam + (fullT - 378.0f) * kSlope, fullT);
        const ImVec2 pTR = c.P(rSeam + (fullT - 378.0f) * kSlope, fullT);
        const ImVec2 pBR = c.P(rSeam + (fullB - 378.0f) * kSlope, fullB);
        const ImVec2 pBL = c.P(lSeam + (fullB - 378.0f) * kSlope, fullB);
        const ImVec2 centerPoly[4] = { pTL, pTR, pBR, pBL };
        c.dl->AddConvexPolyFilled(centerPoly, 4, kDarkBg);
        if (g_htTex.bgTex.id != 0) {
            const ImVec2 uvTL((lSeam + (fullT - 378.0f) * kSlope) / 1344.0f, fullT / 756.0f);
            const ImVec2 uvTR((rSeam + (fullT - 378.0f) * kSlope) / 1344.0f, fullT / 756.0f);
            const ImVec2 uvBR((rSeam + (fullB - 378.0f) * kSlope) / 1344.0f, fullB / 756.0f);
            const ImVec2 uvBL((lSeam + (fullB - 378.0f) * kSlope) / 1344.0f, fullB / 756.0f);
            c.dl->AddImageQuad((ImTextureID)(uintptr_t)g_htTex.bgTex.id,
                               pTL, pTR, pBR, pBL,
                               uvTL, uvTR, uvBR, uvBL,
                               IM_COL32(255, 255, 255, 255));
        }
        // Darker readability band behind center lockup so text stays sharp over curtain folds
        c.dl->AddRectFilled(c.P(340.0f, 224.0f), c.P(1004.0f, 526.0f),
                            IM_COL32(8, 10, 14, 172), 16.0f * c.s);

        // Clean parallel inner seam slashes + stepped notches
        halftime_detail::SlantQuad(c, lSeam - 16.0f, lSeam + 10.0f, fullT, fullB, kSlope, awayCol);
        halftime_detail::SlantQuad(c, lSeam + 10.0f, lSeam + 28.0f, 520.0f, fullB, kSlope, awayCol);
        halftime_detail::SlantQuad(c, rSeam - 10.0f, rSeam + 16.0f, fullT, fullB, kSlope, homeCol);
        halftime_detail::SlantQuad(c, rSeam - 28.0f, rSeam - 10.0f, fullT, 236.0f, kSlope, homeCol);

        // Outer hairline frame + corner ticks
        c.dl->AddRect(c.P(30, 26), c.P(1314, 730), wipe_detail::WithAlpha(kWhite, 0.16f), 0.0f, 0, 1.0f * c.s);
        c.dl->AddLine(c.P(30, 26), c.P(74, 26), awayCol, 3.0f * c.s);
        c.dl->AddLine(c.P(30, 26), c.P(30, 62), awayCol, 3.0f * c.s);
        c.dl->AddLine(c.P(1270, 730), c.P(1314, 730), homeCol, 3.0f * c.s);
        c.dl->AddLine(c.P(1314, 694), c.P(1314, 730), homeCol, 3.0f * c.s);

        const float rise = (1.0f - iE) * 22.0f;

        // Top pill: 2K27 | HALFTIME REPORT
        const float pW = 342.0f, pH = 44.0f, pY = 238.0f + rise;
        const float pL = 672.0f - pW * 0.5f;
        c.dl->AddRectFilled(c.P(pL, pY), c.P(pL + pW, pY + pH),
                            IM_COL32(20, 24, 32, 242), 22.0f * c.s);
        c.dl->AddRect(c.P(pL, pY), c.P(pL + pW, pY + pH),
                      wipe_detail::WithAlpha(kWhite, 0.30f), 22.0f * c.s, 0, 1.3f * c.s);
        report_detail::DrawLogoLockup(c, big, g_htTex.nba, pL + 78.0f, pY + pH * 0.5f, 30.0f, 1.0f);
        c.dl->AddLine(c.P(pL + 148.0f, pY + 10.0f), c.P(pL + 148.0f, pY + pH - 10.0f),
                      wipe_detail::WithAlpha(kWhite, 0.32f), 1.5f * c.s);
        hud.Text("HALFTIME REPORT", pL + 245.0f, pY + 12.0f, 17.0f, 1.1f, kWhite, 0.5f, 178.0f, false);

        // Massive clean HALFTIME headline with crisp drop shadow
        big.Text("HALFTIME", 675.0f, 297.0f + rise, 134.0f, 1.5f, IM_COL32(0, 0, 0, 220), 0.5f, 640.0f, true);
        big.Text("HALFTIME", 672.0f, 294.0f + rise, 134.0f, 1.5f, kWhite, 0.5f, 640.0f, true);

        // Dual-tone team divider bar
        const float divY = 440.0f + rise;
        c.dl->AddRectFilled(c.P(474.0f, divY), c.P(672.0f, divY + 4.0f), awayCol);
        c.dl->AddRectFilled(c.P(672.0f, divY), c.P(870.0f, divY + 4.0f), homeCol);

        // Live compact halftime scoreline: NYK  8  —  13  PHI
        const float sY = 458.0f + rise;
        c.Text(d.away.abbrev, 558.0f, sY + 10.0f, 28.0f, 0.8f, kWhite, 1.0f, 92.0f, true);
        dig.Text(aScoreStr, 634.0f, sY + 2.0f, 44.0f, 0.0f, LiftTextColor(awayCol), 1.0f, 80.0f, true);
        c.dl->AddRectFilled(c.P(658.0f, sY + 24.0f), c.P(686.0f, sY + 28.0f),
                            wipe_detail::WithAlpha(kWhite, 0.65f));
        dig.Text(hScoreStr, 710.0f, sY + 2.0f, 44.0f, 0.0f, LiftTextColor(homeCol), 0.0f, 80.0f, true);
        c.Text(d.home.abbrev, 786.0f, sY + 10.0f, 28.0f, 0.8f, kWhite, 0.0f, 92.0f, true);
        return;
    }

    // -----------------------------------------------------------------------
    // 1) HALFTIME REPORT — Option A (Framed Player Card + Clean Obsidian Stats
    //    + Docked Bottom Box Score & Tug-of-War Bars over Visible Curtain)
    // -----------------------------------------------------------------------
    // Simple matte dark slate background with a very subtle upper gradient shade
    const ImU32 matteTop = wipe_detail::WithAlpha(IM_COL32(30, 34, 44, 255), alpha);
    const ImU32 matteMid = wipe_detail::WithAlpha(IM_COL32(14, 16, 21, 255), alpha);
    const ImU32 matteBot = wipe_detail::WithAlpha(IM_COL32(10, 11, 15, 255), alpha);
    const float gradSplitY = sz.y * 0.42f;
    c.dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(sz.x, gradSplitY),
                                  matteTop, matteTop, matteMid, matteMid);
    c.dl->AddRectFilledMultiColor(ImVec2(0, gradSplitY), sz,
                                  matteMid, matteMid, matteBot, matteBot);

    // 2) Sleek top scoreboard bar
    const float sbL = 62.0f, sbR = 1282.0f, sbT = 30.0f, sbB = 118.0f;
    const float sbMidY = (sbT + sbB) * 0.5f;
    c.dl->AddRectFilled(c.P(sbL, sbT), c.P(sbR, sbB), c.C(IM_COL32(16, 19, 25, 245)), 10.0f * c.s);
    c.dl->AddRect(c.P(sbL, sbT), c.P(sbR, sbB), c.C(kWhite, 0.18f), 10.0f * c.s, 0, 1.3f * c.s);
    c.dl->AddRectFilled(c.P(sbL, sbT), c.P(sbL + 8.0f, sbB), c.C(awayCol), 10.0f * c.s, ImDrawFlags_RoundCornersLeft);
    c.dl->AddRectFilled(c.P(sbR - 8.0f, sbT), c.P(sbR, sbB), c.C(homeCol), 10.0f * c.s, ImDrawFlags_RoundCornersRight);

    if (g_htTex.awayLogo.id != 0)
        wipe_detail::DrawLogo(c.dl, g_htTex.awayLogo, c.P(132, sbMidY).x, c.P(132, sbMidY).y, 62.0f * c.s, alpha);
    big.Text(d.away.abbrev, 182.0f, sbMidY - 24.0f, 48.0f, 1.0f, kWhite, 0.0f, 120.0f, true);
    dig.Text(aScoreStr, 314.0f, sbMidY - 31.0f, 62.0f, 0.0f, LiftTextColor(awayCol), 0.0f, 120.0f, true);

    dig.Text(hScoreStr, 1030.0f, sbMidY - 31.0f, 62.0f, 0.0f, LiftTextColor(homeCol), 1.0f, 120.0f, true);
    big.Text(d.home.abbrev, 1162.0f, sbMidY - 24.0f, 48.0f, 1.0f, kWhite, 1.0f, 120.0f, true);
    if (g_htTex.homeLogo.id != 0)
        wipe_detail::DrawLogo(c.dl, g_htTex.homeLogo, c.P(1212, sbMidY).x, c.P(1212, sbMidY).y, 62.0f * c.s, alpha);

    // Centered pill: NBA 2K27 | HALFTIME
    const float cpW = 336.0f, cpH = 44.0f, cpL = 672.0f - cpW * 0.5f, cpT = sbMidY - cpH * 0.5f;
    c.dl->AddRectFilled(c.P(cpL, cpT), c.P(cpL + cpW, cpT + cpH), c.C(IM_COL32(28, 32, 42, 255)), 22.0f * c.s);
    c.dl->AddRect(c.P(cpL, cpT), c.P(cpL + cpW, cpT + cpH), c.C(kWhite, 0.22f), 22.0f * c.s, 0, 1.2f * c.s);
    report_detail::DrawLogoLockup(c, big, g_htTex.nba, cpL + 84.0f, sbMidY, 28.0f, alpha);
    c.dl->AddLine(c.P(cpL + 158.0f, cpT + 10.0f), c.P(cpL + 158.0f, cpT + cpH - 10.0f),
                  c.C(kWhite, 0.30f), 1.3f * c.s);
    hud.Text("HALFTIME", cpL + 247.0f, cpT + 12.0f, 18.0f, 1.2f, kWhite, 0.5f, 152.0f, false);

    // 3) LEFT: Beveled Rectangular Framed Player Container Card (Option A)
    const float pSlide = (1.0f - ease) * -28.0f;
    const float fL = 62.0f + pSlide, fT = 142.0f, fR = 524.0f + pSlide, fB = 516.0f;
    const float fW = fR - fL, fH = fB - fT;
    c.dl->AddRectFilled(c.P(fL, fT), c.P(fR, fB), c.C(IM_COL32(14, 17, 23, 246)), 10.0f * c.s);
    c.dl->AddRect(c.P(fL, fT), c.P(fR, fB), c.C(kWhite, 0.16f), 10.0f * c.s, 0, 1.5f * c.s);
    // Bold team-color top/bottom frame accent bars + corner ticks
    c.dl->AddRectFilled(c.P(fL + 106.0f, fT - 2.0f), c.P(fR - 106.0f, fT + 4.0f), c.C(leadCol), 2.0f * c.s);
    c.dl->AddRectFilled(c.P(fL + 106.0f, fB - 4.0f), c.P(fR - 106.0f, fB + 2.0f), c.C(leadCol), 2.0f * c.s);
    c.dl->AddLine(c.P(fL + 6.0f, fT + 30.0f), c.P(fL + 30.0f, fT + 6.0f), c.C(leadCol), 3.0f * c.s);
    c.dl->AddLine(c.P(fR - 30.0f, fT + 6.0f), c.P(fR - 6.0f, fT + 30.0f), c.C(leadCol), 3.0f * c.s);
    c.dl->AddLine(c.P(fL + 6.0f, fB - 30.0f), c.P(fL + 30.0f, fB - 6.0f), c.C(leadCol), 3.0f * c.s);
    c.dl->AddLine(c.P(fR - 30.0f, fB - 6.0f), c.P(fR - 6.0f, fB - 30.0f), c.C(leadCol), 3.0f * c.s);

    // Subtle giant jersey watermark behind portrait inside the framed card
    const char* hash = std::strchr(lead.posNum, '#');
    char numBuf[12] = "";
    if (lead.valid && hash && hash[1]) std::snprintf(numBuf, sizeof(numBuf), "#%s", hash + 1);
    c.dl->PushClipRect(c.P(fL + 4.0f, fT + 4.0f), c.P(fR - 4.0f, fB - 4.0f), true);
    if (numBuf[0]) {
        dig.Text(numBuf + 1, (fL + fR) * 0.5f, fT + 18.0f, 250.0f, 0.0f,
                 wipe_detail::WithAlpha(leadCol, alpha * 0.52f), 0.5f, fW - 24.0f, false);
    }
    if (g_htTex.leaderPic.id != 0) {
        const CachedTexture& pic = g_htTex.leaderPic;
        const float boxW = fW - 20.0f, boxH = fH - 18.0f;
        const float boxAsp = boxW / boxH;
        const float imgAsp = static_cast<float>(pic.w) / static_cast<float>(pic.h);
        float u0 = 0.0f, v1 = 1.0f;
        if (imgAsp > boxAsp) u0 = (1.0f - boxAsp / imgAsp) * 0.5f;
        else                 v1 = imgAsp / boxAsp;
        const float px = fL + 10.0f, py = fT + 16.0f;
        c.dl->AddImage((ImTextureID)(uintptr_t)pic.id, c.P(px, py), c.P(px + boxW, fB - 2.0f),
                       ImVec2(u0, 0.0f), ImVec2(1.0f - u0, v1), c.C(kWhite));
    } else if (lead.valid) {
        const char initials[3] = { lead.firstName[0], lead.lastName[0], '\0' };
        big.Text(initials, (fL + fR) * 0.5f, fT + 115.0f, 132.0f, 2.0f, kWhite, 0.5f, fW - 28.0f, true);
    }
    c.dl->PopClipRect();

    // 4) RIGHT: Clean Elevated Obsidian Leader Card (upgraded font hierarchy!)
    const float rSlide = (1.0f - ease) * 28.0f;
    const float rL = 550.0f + rSlide, rT = 142.0f, rR = 1282.0f + rSlide, rB = 516.0f;
    const float rMidX = (rL + rR) * 0.5f;
    c.dl->AddRectFilled(c.P(rL, rT), c.P(rR, rB), c.C(IM_COL32(16, 19, 25, 245)), 10.0f * c.s);
    c.dl->AddRect(c.P(rL, rT), c.P(rR, rB), c.C(kWhite, 0.16f), 10.0f * c.s, 0, 1.3f * c.s);

    // Top-centered HALFTIME LEADER pill
    const float bW = 248.0f, bH = 34.0f;
    c.dl->AddRectFilled(c.P(rMidX - bW * 0.5f, rT + 26.0f), c.P(rMidX + bW * 0.5f, rT + 26.0f + bH),
                        c.C(leadCol), 17.0f * c.s);
    c.Text("HALFTIME LEADER", rMidX, rT + 33.0f, 19.0f, 1.1f,
           lineup_detail::OnColor(leadCol), 0.5f, bW - 20.0f, false);

    // Massive condensed italic last name (BarlowCondensed-BlackItalic)
    big.Text(lead.valid ? lead.lastName : leadTeam.teamName,
             rMidX, rT + 72.0f, 108.0f, 1.2f, kWhite, 0.5f, (rR - rL) - 48.0f, true);

    // Clean upright wide-tracked subtitle (Barlow-SemiBold)
    char subLine[96];
    if (lead.valid && hash)
        std::snprintf(subLine, sizeof(subLine), "%s  -  %s", hash, leadTeam.teamName);
    else
        std::snprintf(subLine, sizeof(subLine), "%s", leadTeam.teamName);
    hud.Text(subLine, rMidX, rT + 188.0f, 22.0f, 2.0f, kMuted, 0.5f, (rR - rL) - 48.0f, false);

    // Thin horizontal divider separating identity from 4 stat columns
    c.dl->AddLine(c.P(rL + 36.0f, rT + 230.0f), c.P(rR - 36.0f, rT + 230.0f), c.C(kWhite, 0.14f), 1.2f * c.s);

    // 4 crisp upright Oswald-Bold stat columns with hairline dividers
    const float stY = rT + 248.0f, colW = (rR - rL - 56.0f) * 0.25f;
    const int scoreDiff = std::abs(d.away.score - d.home.score);
    const bool pmValid  = (std::abs(lead.plusMinus) <= 60) && (std::abs(lead.plusMinus) <= scoreDiff + 25);
    const int safePm    = pmValid ? lead.plusMinus : 0;
    const int vals[4]   = { lead.pts, lead.reb, lead.ast, safePm };
    const char* lbls[4] = { "PTS", "REB", "AST", "+/-" };
    for (int i = 0; i < 4; ++i) {
        const float cx = rL + 28.0f + colW * 0.5f + i * colW;
        char vb[16];
        ImU32 vc = kWhite;
        if (i == 3) {
            if (!pmValid) {
                std::snprintf(vb, sizeof(vb), "-");
                vc = IM_COL32(203, 213, 225, 255);
            } else if (vals[i] > 0) {
                std::snprintf(vb, sizeof(vb), "+%d", vals[i]);
                vc = IM_COL32(34, 197, 94, 255);   // green for +
            } else if (vals[i] < 0) {
                std::snprintf(vb, sizeof(vb), "%d", vals[i]);
                vc = IM_COL32(239, 68, 68, 255);   // red for -
            } else {
                std::snprintf(vb, sizeof(vb), "0");
                vc = IM_COL32(203, 213, 225, 255); // neutral light gray for 0
            }
        } else {
            std::snprintf(vb, sizeof(vb), "%d", vals[i]);
        }
        dig.Text(vb, cx, stY, 72.0f, 0.0f, vc, 0.5f, colW - 14.0f, true);
        c.Text(lbls[i], cx, stY + 78.0f, 19.0f, 1.4f, kMuted, 0.5f, colW - 14.0f, false);
        if (i < 3) {
            const float dx = rL + 28.0f + (i + 1) * colW;
            c.dl->AddLine(c.P(dx, stY + 10.0f), c.P(dx, stY + 100.0f), c.C(kWhite, 0.20f), 1.3f * c.s);
        }
    }

    // 5) BOTTOM DOCKED STRIP: Quarter Scores (left) | 2-Col Comparison Bars (right)
    const float bL = 62.0f, bR = 1282.0f, bT = 538.0f, bB = 690.0f;
    const float splitX = 594.0f;
    c.dl->AddRectFilled(c.P(bL, bT), c.P(bR, bB), c.C(IM_COL32(16, 19, 25, 246)), 10.0f * c.s);
    c.dl->AddRect(c.P(bL, bT), c.P(bR, bB), c.C(kWhite, 0.16f), 10.0f * c.s, 0, 1.3f * c.s);
    c.dl->AddLine(c.P(splitX, bT + 14.0f), c.P(splitX, bB - 14.0f), c.C(kWhite, 0.14f), 1.0f * c.s);

    const float cols[6] = { bL + 36.0f, bL + 146.0f, bL + 220.0f, bL + 294.0f, bL + 368.0f, bL + 462.0f };
    const char* hdrs[6] = { "TEAM", "Q1", "Q2", "Q3", "Q4", "TOT" };
    for (int i = 0; i < 6; ++i)
        hud.Text(hdrs[i], cols[i], bT + 15.0f, 15.0f, 0.9f, kMuted, (i == 0 ? 0.0f : 0.5f), 0.0f, false);

    c.dl->AddLine(c.P(bL + 18.0f, bT + 44.0f), c.P(splitX - 18.0f, bT + 44.0f), c.C(kWhite, 0.12f), 1.0f * c.s);

    auto drawQRow = [&](float ry, const ReportTeamStats& ts, ImU32 col, const int qs[4]) {
        c.dl->AddRectFilled(c.P(bL + 1.0f, ry - 4.0f), c.P(bL + 7.0f, ry + 34.0f), c.C(col));
        c.Text(ts.abbrev, cols[0], ry + 1.0f, 26.0f, 0.4f, kWhite, 0.0f, 84.0f, false);
        for (int i = 0; i < 4; ++i) {
            if (d.qFilled[i]) {
                char qb[12];
                std::snprintf(qb, sizeof(qb), "%d", qs[i]);
                dig.Text(qb, cols[i + 1], ry + 1.0f, 26.0f, 0.0f, kWhite, 0.5f, 56.0f, false);
            } else {
                c.Text("-", cols[i + 1], ry + 3.0f, 24.0f, 0.0f, kMuted, 0.5f, 56.0f, false);
            }
        }
        char tb[12];
        std::snprintf(tb, sizeof(tb), "%d", ts.score);
        dig.Text(tb, cols[5], ry - 1.0f, 29.0f, 0.0f, kWhite, 0.5f, 74.0f, false);
    };
    drawQRow(bT + 54.0f, d.away, awayCol, d.qAway);
    c.dl->AddLine(c.P(bL + 18.0f, bT + 98.0f), c.P(splitX - 18.0f, bT + 98.0f), c.C(kWhite, 0.08f), 1.0f * c.s);
    drawQRow(bT + 106.0f, d.home, homeCol, d.qHome);

    const float tL = splitX + 18.0f;
    const float tColW = 315.0f;
    const float tGap = 22.0f;
    const float r0 = bT + 18.0f, rStep = 31.0f;
    halftime_detail::DrawCompareBar(c, dig, tL, r0 + 0 * rStep, tColW, "FGM", d.away.fgm, d.home.fgm, awayCol, homeCol);
    halftime_detail::DrawCompareBar(c, dig, tL, r0 + 1 * rStep, tColW, "AST", d.away.ast, d.home.ast, awayCol, homeCol);
    halftime_detail::DrawCompareBar(c, dig, tL, r0 + 2 * rStep, tColW, "3PM", d.away.tpm, d.home.tpm, awayCol, homeCol);
    halftime_detail::DrawCompareBar(c, dig, tL, r0 + 3 * rStep, tColW, "FTM", d.away.ftm, d.home.ftm, awayCol, homeCol);

    const float tR = tL + tColW + tGap;
    halftime_detail::DrawCompareBar(c, dig, tR, r0 + 0 * rStep, tColW, "STL", d.away.stl, d.home.stl, awayCol, homeCol);
    halftime_detail::DrawCompareBar(c, dig, tR, r0 + 1 * rStep, tColW, "BLK", d.away.blk, d.home.blk, awayCol, homeCol);
    halftime_detail::DrawCompareBar(c, dig, tR, r0 + 2 * rStep, tColW, "TO",  d.away.tov, d.home.tov, awayCol, homeCol);
    halftime_detail::DrawCompareBar(c, dig, tR, r0 + 3 * rStep, tColW, "REB", d.away.reb, d.home.reb, awayCol, homeCol);

    // Fast white + team-color diagonal slash wipe transitioning out of the HALFTIME intro bumper
    if (elapsed >= kHtIntroSec && elapsed < kHtIntroSec + kHtWipeSec) {
        const float wt = static_cast<float>((elapsed - kHtIntroSec) / kHtWipeSec);
        const float wx = -260.0f + wipe_detail::EaseOutCubic(wt) * 1880.0f;
        const float fullT = -c.oy / c.s, fullB = (sz.y - c.oy) / c.s;
        const ImVec2 ws1[4] = { c.P(wx - 90.0f, fullT), c.P(wx + 60.0f, fullT),
                                c.P(wx - 110.0f, fullB), c.P(wx - 260.0f, fullB) };
        const ImVec2 ws2[4] = { c.P(wx + 60.0f, fullT), c.P(wx + 115.0f, fullT),
                                c.P(wx - 55.0f, fullB), c.P(wx - 110.0f, fullB) };
        c.dl->AddConvexPolyFilled(ws1, 4, wipe_detail::WithAlpha(kWhite, (1.0f - wt) * 0.92f));
        c.dl->AddConvexPolyFilled(ws2, 4, wipe_detail::WithAlpha(leadCol, (1.0f - wt) * 0.85f));
    }
}
