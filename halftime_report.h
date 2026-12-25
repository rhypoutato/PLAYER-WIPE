#pragma once
// Phase 3: Halftime Report (C3 Hybrid — Full-Bleed Angled Hero + Quarter Scores + Tug-of-War Bars)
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
    g_htTex     = {};
    g_ht.data   = data;
    g_ht.start  = ImGui::GetTime();
    g_ht.active = true;
}

inline void Halftime_Dismiss() { g_ht.active = false; }

namespace halftime_detail {

inline void DrawTugBar(const lineup_detail::Canvas& c, float x, float y, float w,
                       const char* label, int awayVal, int homeVal, ImU32 awayCol, ImU32 homeCol) {
    const ImU32 kWhite = IM_COL32(255, 255, 255, 255);
    const ImU32 kMuted = IM_COL32(168, 176, 190, 255);
    const ImU32 kTrack = IM_COL32(42, 46, 56, 255);

    const float numW = 36.0f;
    const float lblW = 50.0f;
    const float barW = (w - numW * 2.0f - lblW) * 0.5f;
    const float barH = 9.0f;
    const float barY = y + 6.0f;
    const float midX = x + w * 0.5f;

    char aBuf[16], hBuf[16];
    std::snprintf(aBuf, sizeof(aBuf), "%d", awayVal);
    std::snprintf(hBuf, sizeof(hBuf), "%d", homeVal);

    c.Text(aBuf, x + numW - 8.0f, y, 18.0f, 0.0f, kWhite, 1.0f, numW, false);
    c.Text(label, midX, y + 1.0f, 15.0f, 0.4f, kMuted, 0.5f, lblW, false);
    c.Text(hBuf, x + w - numW + 8.0f, y, 18.0f, 0.0f, kWhite, 0.0f, numW, false);

    const float sum = static_cast<float>(std::max(1, awayVal + homeVal));
    const float aFrac = std::clamp(static_cast<float>(awayVal) / sum, 0.08f, 0.92f);
    const float hFrac = std::clamp(static_cast<float>(homeVal) / sum, 0.08f, 0.92f);

    // Left (away) bar grows inward toward center label
    const float lStart = midX - lblW * 0.5f - barW;
    const float lEnd   = midX - lblW * 0.5f;
    c.dl->AddRectFilled(c.P(lStart, barY), c.P(lEnd, barY + barH), c.C(kTrack), 4.5f * c.s);
    c.dl->AddRectFilled(c.P(lEnd - barW * aFrac, barY), c.P(lEnd, barY + barH), c.C(awayCol), 4.5f * c.s);

    // Right (home) bar grows outward from center label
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

    const ImU32 kWhite  = IM_COL32(255, 255, 255, 255);
    const ImU32 kMuted  = IM_COL32(168, 176, 190, 255);
    ImU32 awayCol = 0, homeCol = 0;
    report_detail::PickTeamColors(d.away, d.home, awayCol, homeCol);
    const ImU32 leadCol = awayLeads ? awayCol : homeCol;
    const ImU32 aBase   = d.away.primary ? d.away.primary : awayCol;
    const ImU32 hBase   = d.home.primary ? d.home.primary : homeCol;
    lineup_detail::Canvas hud = c;
    hud.font = ImGui::GetIO().FontDefault ? ImGui::GetIO().FontDefault : c.font;

    // 0) 1.5s HALFTIME intro bumper -> 0.30s diagonal white/team slash wipe (matches reference video)
    static constexpr double kHtIntroSec = 1.50;
    static constexpr double kHtWipeSec  = 0.30;
    if (elapsed < kHtIntroSec) {
        const float iT  = std::min(static_cast<float>(elapsed / 0.32), 1.0f);
        const float iE  = wipe_detail::EaseOutCubic(iT);
        const float fullL = -c.ox / c.s, fullR = (sz.x - c.ox) / c.s;
        const float fullT = -c.oy / c.s, fullB = (sz.y - c.oy) / c.s;
        const float push = (1.0f - iE) * 320.0f;

        c.dl->AddRectFilled(ImVec2(0, 0), sz, IM_COL32(10, 11, 14, 255));
        if (g_htTex.bgTex.id != 0) {
            c.dl->AddImage((ImTextureID)(uintptr_t)g_htTex.bgTex.id, ImVec2(0, 0), sz,
                           ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 200));
        }

        // Dynamic sweeping diagonal team ribbons (away left-bottom -> center, home right-top -> center)
        const ImVec2 lRib1[4] = { c.P(fullL - push, 490.0f), c.P(540.0f - push, 260.0f),
                                  c.P(610.0f - push, 305.0f), c.P(fullL + 110.0f - push, fullB) };
        const ImVec2 lRib2[4] = { c.P(fullL - push, 595.0f), c.P(440.0f - push, 390.0f),
                                  c.P(490.0f - push, 425.0f), c.P(fullL + 220.0f - push, fullB) };
        c.dl->AddConvexPolyFilled(lRib1, 4, wipe_detail::WithAlpha(aBase, 0.95f));
        c.dl->AddConvexPolyFilled(lRib2, 4, wipe_detail::WithAlpha(awayCol, 0.95f));

        const ImVec2 rRib1[4] = { c.P(740.0f + push, fullT), c.P(fullR + push, fullT),
                                  c.P(fullR + push, 260.0f), c.P(820.0f + push, 410.0f) };
        const ImVec2 rRib2[4] = { c.P(920.0f + push, fullT), c.P(fullR + push, fullT),
                                  c.P(fullR + push, 165.0f), c.P(900.0f + push, 305.0f) };
        c.dl->AddConvexPolyFilled(rRib1, 4, wipe_detail::WithAlpha(hBase, 0.95f));
        c.dl->AddConvexPolyFilled(rRib2, 4, wipe_detail::WithAlpha(kWhite, 0.85f));

        // Subtle crisp center white flash slash
        const ImVec2 midSlash[4] = { c.P(820.0f, 165.0f), c.P(842.0f, 165.0f),
                                     c.P(478.0f, 605.0f), c.P(456.0f, 605.0f) };
        c.dl->AddConvexPolyFilled(midSlash, 4, wipe_detail::WithAlpha(kWhite, 0.90f));

        // Top pill: 2K27 + crisp white REPORT tag
        const float pY = 230.0f + (1.0f - iE) * 18.0f;
        const float pW = 248.0f, pH = 44.0f, pL = 672.0f - pW * 0.5f;
        c.dl->AddRectFilled(c.P(pL, pY), c.P(pL + 150.0f, pY + pH),
                            IM_COL32(22, 25, 32, 245), 22.0f * c.s, ImDrawFlags_RoundCornersLeft);
        c.dl->AddRectFilled(c.P(pL + 148.0f, pY), c.P(pL + pW, pY + pH),
                            kWhite, 22.0f * c.s, ImDrawFlags_RoundCornersRight);
        c.dl->AddRect(c.P(pL, pY), c.P(pL + pW, pY + pH),
                      wipe_detail::WithAlpha(kWhite, 0.30f), 22.0f * c.s, 0, 1.2f * c.s);
        report_detail::DrawLogoLockup(c, big, {}, pL + 74.0f, pY + pH * 0.5f, 34.0f, 1.0f);
        hud.Text("REPORT", pL + 198.0f, pY + 11.0f, 19.0f, 1.0f, IM_COL32(16, 18, 24, 255), 0.5f, 92.0f, true);

        // Massive condensed italic HALFTIME headline
        big.Text("HALFTIME", 672.0f, 290.0f + (1.0f - iE) * 24.0f, 156.0f, 2.0f, kWhite, 0.5f, 920.0f, true);

        // Corner micro watermark
        report_detail::DrawLogoLockup(c, big, g_htTex.nba, 1214.0f, 692.0f, 24.0f, 0.65f);
        return;
    }

    // 1) Full-bleed matte dark charcoal backdrop (#121419)
    c.dl->AddRectFilled(ImVec2(0, 0), sz, wipe_detail::WithAlpha(IM_COL32(18, 20, 25, 255), alpha));

    // 2) Full-bleed sharp diagonal accent wash behind hero portrait (zero blur)
    const float washShift = (1.0f - ease) * -80.0f;
    const ImVec2 slash[4] = {
        c.P(210.0f + washShift, 0.0f),   c.P(530.0f + washShift, 0.0f),
        c.P(345.0f + washShift, 756.0f), c.P(25.0f + washShift, 756.0f)
    };
    c.dl->AddConvexPolyFilled(slash, 4, c.C(leadCol, 0.72f));
    // Subtle dark secondary slash for depth
    const ImVec2 slash2[4] = {
        c.P(110.0f + washShift, 0.0f),   c.P(210.0f + washShift, 0.0f),
        c.P(25.0f + washShift, 756.0f),  c.P(-75.0f + washShift, 756.0f)
    };
    c.dl->AddConvexPolyFilled(slash2, 4, c.C(leadCol, 0.28f));

    // 3) Subtle opposite team logo watermark on far right
    const CachedTexture& oppLogo = awayLeads ? g_htTex.homeLogo : g_htTex.awayLogo;
    if (oppLogo.id != 0)
        wipe_detail::DrawLogo(c.dl, oppLogo, c.P(1120, 390).x, c.P(1120, 390).y, 440.0f * c.s, alpha * 0.06f);

    // 4) Sleek top scoreboard strip
    const float sbL = 62.0f, sbR = 1282.0f, sbT = 34.0f, sbB = 132.0f;
    const float sbMidY = (sbT + sbB) * 0.5f;
    c.dl->AddRectFilled(c.P(sbL, sbT), c.P(sbR, sbB), c.C(IM_COL32(22, 25, 32, 240)), 10.0f * c.s);
    c.dl->AddRect(c.P(sbL, sbT), c.P(sbR, sbB), c.C(kWhite, 0.14f), 10.0f * c.s, 0, 1.2f * c.s);
    // Thin side team accents
    c.dl->AddRectFilled(c.P(sbL, sbT), c.P(sbL + 8.0f, sbB), c.C(awayCol), 10.0f * c.s, ImDrawFlags_RoundCornersLeft);
    c.dl->AddRectFilled(c.P(sbR - 8.0f, sbT), c.P(sbR, sbB), c.C(homeCol), 10.0f * c.s, ImDrawFlags_RoundCornersRight);

    char aScoreStr[12], hScoreStr[12];
    std::snprintf(aScoreStr, sizeof(aScoreStr), "%d", d.away.score);
    std::snprintf(hScoreStr, sizeof(hScoreStr), "%d", d.home.score);

    if (g_htTex.awayLogo.id != 0)
        wipe_detail::DrawLogo(c.dl, g_htTex.awayLogo, c.P(136, sbMidY).x, c.P(136, sbMidY).y, 68.0f * c.s, alpha);
    big.Text(d.away.abbrev, 186.0f, sbMidY - 25.0f, 50.0f, 1.0f, kWhite, 0.0f, 120.0f, true);
    lineup_detail::Canvas dig = c; dig.font = g_wipeDigitFont ? g_wipeDigitFont : hud.font;
    dig.Text(aScoreStr, 314.0f, sbMidY - 30.0f, 60.0f, 0.0f, LiftTextColor(awayCol), 0.0f, 130.0f, true);

    dig.Text(hScoreStr, 1030.0f, sbMidY - 30.0f, 60.0f, 0.0f, LiftTextColor(homeCol), 1.0f, 130.0f, true);
    big.Text(d.home.abbrev, 1158.0f, sbMidY - 25.0f, 50.0f, 1.0f, kWhite, 1.0f, 120.0f, true);
    if (g_htTex.homeLogo.id != 0)
        wipe_detail::DrawLogo(c.dl, g_htTex.homeLogo, c.P(1208, sbMidY).x, c.P(1208, sbMidY).y, 68.0f * c.s, alpha);

    // Centered pill: NBA + HALFTIME + 2K27
    const float cpW = 316.0f, cpH = 48.0f, cpL = 672.0f - cpW * 0.5f, cpT = sbMidY - cpH * 0.5f;
    c.dl->AddRectFilled(c.P(cpL, cpT), c.P(cpL + cpW, cpT + cpH), c.C(IM_COL32(34, 38, 48, 255)), 24.0f * c.s);
    c.dl->AddRect(c.P(cpL, cpT), c.P(cpL + cpW, cpT + cpH), c.C(kWhite, 0.16f), 24.0f * c.s, 0, 1.0f * c.s);
    if (g_htTex.nba.id != 0)
        wipe_detail::DrawLogo(c.dl, g_htTex.nba, c.P(cpL + 28.0f, sbMidY).x, c.P(cpL + 28.0f, sbMidY).y, 30.0f * c.s, alpha);
    c.Text("HALFTIME", cpL + 50.0f, cpT + 11.0f, 26.0f, 1.0f, kWhite, 0.0f, 134.0f, true);
    report_detail::DrawLogoLockup(c, big, {}, cpL + cpW - 58.0f, sbMidY, 30.0f, alpha);

    // 5) Center hero section (borderless, full-bleed)
    const float pSlide = (1.0f - ease) * -28.0f;
    const float px = 150.0f + pSlide, py = 152.0f, pw = 368.0f, ph = 408.0f;
    if (g_htTex.leaderPic.id != 0) {
        const CachedTexture& pic = g_htTex.leaderPic;
        const float boxAsp = pw / ph;
        const float imgAsp = static_cast<float>(pic.w) / static_cast<float>(pic.h);
        float u0 = 0.0f, v1 = 1.0f;
        if (imgAsp > boxAsp) u0 = (1.0f - boxAsp / imgAsp) * 0.5f;
        else                 v1 = imgAsp / boxAsp;
        c.dl->AddImage((ImTextureID)(uintptr_t)pic.id, c.P(px, py), c.P(px + pw, py + ph),
                       ImVec2(u0, 0.0f), ImVec2(1.0f - u0, v1), c.C(kWhite));
    } else if (lead.valid) {
        const char initials[3] = { lead.firstName[0], lead.lastName[0], '\0' };
        big.Text(initials, px + pw * 0.5f, py + 120.0f, 132.0f, 2.0f, kWhite, 0.5f, pw - 20.0f, true);
    }

    // Right side of hero: HALFTIME LEADER badge, big name, #num - TEAM, borderless stats
    const float rX = 590.0f + (1.0f - ease) * 30.0f;
    c.dl->AddRectFilled(c.P(rX, 210.0f), c.P(rX + 194.0f, 240.0f), c.C(leadCol), 5.0f * c.s);
    c.Text("HALFTIME LEADER", rX + 97.0f, 215.0f, 19.0f, 0.8f,
           lineup_detail::OnColor(leadCol), 0.5f, 178.0f, false);

    big.Text(lead.valid ? lead.lastName : leadTeam.teamName, rX, 250.0f, 92.0f, 1.5f, kWhite, 0.0f, 680.0f, true);

    char subLine[96];
    const char* hash = std::strchr(lead.posNum, '#');
    if (lead.valid && hash)
        std::snprintf(subLine, sizeof(subLine), "%s  -  %s", hash, leadTeam.teamName);
    else
        std::snprintf(subLine, sizeof(subLine), "%s", leadTeam.teamName);
    c.Text(subLine, rX, 344.0f, 24.0f, 1.0f, kMuted, 0.0f, 660.0f, false);

    // 4 borderless stat columns with vertical dividers
    const float stY = 398.0f, colW = 136.0f;
    const int vals[4] = { lead.pts, lead.reb, lead.ast, lead.plusMinus };
    const char* lbls[4] = { "PTS", "REB", "AST", "+/-" };
    for (int i = 0; i < 4; ++i) {
        const float cx = rX + colW * 0.5f + i * colW;
        char vb[16];
        if (i == 3 && vals[i] > 0) std::snprintf(vb, sizeof(vb), "+%d", vals[i]);
        else                       std::snprintf(vb, sizeof(vb), "%d", vals[i]);
        const ImU32 vc = (i == 3) ? leadCol : kWhite;
        big.Text(vb, cx, stY, 64.0f, 0.0f, vc, 0.5f, colW - 12.0f, true);
        c.Text(lbls[i], cx, stY + 68.0f, 18.0f, 1.2f, kMuted, 0.5f, colW - 12.0f, false);
        if (i < 3) {
            const float dx = rX + (i + 1) * colW;
            c.dl->AddLine(c.P(dx, stY + 8.0f), c.P(dx, stY + 88.0f), c.C(kWhite, 0.22f), 1.5f * c.s);
        }
    }

    // 6) Sleek bottom strip: Quarter Scores (left) | 2-Column Tug-of-War Bars (right)
    const float bL = 62.0f, bR = 1282.0f, bT = 560.0f, bB = 716.0f;
    const float splitX = 636.0f;
    c.dl->AddRectFilled(c.P(bL, bT), c.P(bR, bB), c.C(IM_COL32(20, 23, 30, 245)), 8.0f * c.s);
    c.dl->AddRect(c.P(bL, bT), c.P(bR, bB), c.C(kWhite, 0.14f), 8.0f * c.s, 0, 1.2f * c.s);
    c.dl->AddLine(c.P(splitX, bT + 14.0f), c.P(splitX, bB - 14.0f), c.C(kWhite, 0.14f), 1.0f * c.s);

    // Left panel: TEAM | Q1 | Q2 | Q3 | Q4 | TOTAL
    const float cols[6] = { bL + 36.0f, bL + 150.0f, bL + 230.0f, bL + 310.0f, bL + 390.0f, bL + 492.0f };
    const char* hdrs[6] = { "TEAM", "Q1", "Q2", "Q3", "Q4", "TOTAL" };
    for (int i = 0; i < 6; ++i)
        c.Text(hdrs[i], cols[i], bT + 16.0f, 16.0f, 0.8f, kMuted, (i == 0 ? 0.0f : 0.5f), 0.0f, false);

    c.dl->AddLine(c.P(bL + 18.0f, bT + 46.0f), c.P(splitX - 18.0f, bT + 46.0f), c.C(kWhite, 0.12f), 1.0f * c.s);

    auto drawQRow = [&](float ry, const ReportTeamStats& ts, ImU32 col, const int qs[4]) {
        c.dl->AddRectFilled(c.P(bL + 1.0f, ry - 4.0f), c.P(bL + 8.0f, ry + 34.0f), c.C(col));
        c.Text(ts.abbrev, cols[0], ry + 2.0f, 26.0f, 0.4f, kWhite, 0.0f, 90.0f, false);
        for (int i = 0; i < 4; ++i) {
            if (d.qFilled[i]) {
                char qb[12];
                std::snprintf(qb, sizeof(qb), "%d", qs[i]);
                c.Text(qb, cols[i + 1], ry + 3.0f, 26.0f, 0.0f, kWhite, 0.5f, 60.0f, false);
            } else {
                c.Text("-", cols[i + 1], ry + 3.0f, 24.0f, 0.0f, kMuted, 0.5f, 60.0f, false);
            }
        }
        char tb[12];
        std::snprintf(tb, sizeof(tb), "%d", ts.score);
        c.Text(tb, cols[5], ry + 1.0f, 28.0f, 0.0f, kWhite, 0.5f, 80.0f, false);
    };
    drawQRow(bT + 56.0f, d.away, awayCol, d.qAway);
    c.dl->AddLine(c.P(bL + 18.0f, bT + 102.0f), c.P(splitX - 18.0f, bT + 102.0f), c.C(kWhite, 0.08f), 1.0f * c.s);
    drawQRow(bT + 110.0f, d.home, homeCol, d.qHome);

    // Right panel: 2-column Tug-of-War team stat bars
    const float tL = splitX + 18.0f;
    const float tColW = 294.0f;
    const float tGap = 22.0f;
    const float r0 = bT + 20.0f, rStep = 32.0f;
    halftime_detail::DrawTugBar(c, tL, r0 + 0 * rStep, tColW, "REB", d.away.reb, d.home.reb, awayCol, homeCol);
    halftime_detail::DrawTugBar(c, tL, r0 + 1 * rStep, tColW, "AST", d.away.ast, d.home.ast, awayCol, homeCol);
    halftime_detail::DrawTugBar(c, tL, r0 + 2 * rStep, tColW, "3PM", d.away.tpm, d.home.tpm, awayCol, homeCol);
    halftime_detail::DrawTugBar(c, tL, r0 + 3 * rStep, tColW, "FTM", d.away.ftm, d.home.ftm, awayCol, homeCol);

    const float tR = tL + tColW + tGap;
    halftime_detail::DrawTugBar(c, tR, r0 + 0 * rStep, tColW, "STL", d.away.stl, d.home.stl, awayCol, homeCol);
    halftime_detail::DrawTugBar(c, tR, r0 + 1 * rStep, tColW, "BLK", d.away.blk, d.home.blk, awayCol, homeCol);
    halftime_detail::DrawTugBar(c, tR, r0 + 2 * rStep, tColW, "TO",  d.away.tov, d.home.tov, awayCol, homeCol);
    halftime_detail::DrawTugBar(c, tR, r0 + 3 * rStep, tColW, "FGM", d.away.fgm, d.home.fgm, awayCol, homeCol);

    // Fast white + team-color diagonal slash wipe transitioning out of the HALFTIME intro bumper
    if (elapsed >= kHtIntroSec && elapsed < kHtIntroSec + kHtWipeSec) {
        const float wt = static_cast<float>((elapsed - kHtIntroSec) / kHtWipeSec);
        const float wx = -260.0f + wipe_detail::EaseOutCubic(wt) * 1880.0f;
        const float fullT = -c.oy / c.s, fullB = (sz.y - c.oy) / c.s;
        const ImVec2 ws1[4] = { c.P(wx - 90.0f, fullT), c.P(wx + 60.0f, fullT),
                                c.P(wx - 110.0f, fullB), c.P(wx - 260.0f, fullB) };
        const ImVec2 ws2[4] = { c.P(wx + 60.0f, fullT), c.P(wx + 115.0f, fullT),
                                c.P(wx - 55.0f, fullB), c.P(wx - 110.0f, fullB) };
        c.dl->AddConvexPolyFilled(ws1, 4, wipe_detail::WithAlpha(IM_COL32(255, 255, 255, 255), (1.0f - wt) * 0.92f));
        c.dl->AddConvexPolyFilled(ws2, 4, wipe_detail::WithAlpha(leadCol, (1.0f - wt) * 0.85f));
    }
}
