#pragma once
// Real NBA TV Broadcast Halftime Intro & Report (ESPN/TNT style — matte graphite, 1px silver hairlines)
// Include after end_quarter.h (reuses ReportTeamStats, QuarterReportData, report_detail, and textures).
#include "end_quarter.h"

static constexpr double kHtMaxSec = 7.8; // tuned to match default 2K20 halftime studio pacing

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

inline ImU32 WithA(ImU32 col, float a) {
    const int ai = std::clamp(static_cast<int>(((col >> IM_COL32_A_SHIFT) & 0xFF) * a), 0, 255);
    return (col & 0x00FFFFFFu) | (static_cast<ImU32>(ai) << IM_COL32_A_SHIFT);
}

inline ImU32 ScaleRgb(ImU32 col, float k) {
    const int r = std::clamp(static_cast<int>(((col >> IM_COL32_R_SHIFT) & 0xFF) * k), 0, 255);
    const int g = std::clamp(static_cast<int>(((col >> IM_COL32_G_SHIFT) & 0xFF) * k), 0, 255);
    const int b = std::clamp(static_cast<int>(((col >> IM_COL32_B_SHIFT) & 0xFF) * k), 0, 255);
    return IM_COL32(r, g, b, (col >> IM_COL32_A_SHIFT) & 0xFF);
}

inline void DrawCentered(ImDrawList* dl, ImFont* f, float cx, float cy, float fsz, ImU32 col, const char* txt) {
    const ImVec2 ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt);
    dl->AddText(f, fsz, ImVec2(cx - ts.x * 0.5f, cy - ts.y * 0.5f), col, txt);
}

inline void DrawFitCentered(ImDrawList* dl, ImFont* f, float cx, float cy, float fsz, float maxW, ImU32 col, const char* txt) {
    ImVec2 ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt);
    if (ts.x > maxW && ts.x > 1.0f) {
        fsz *= (maxW / ts.x);
        ts = f->CalcTextSizeA(fsz, 10000.0f, 0.0f, txt);
    }
    dl->AddText(f, fsz, ImVec2(cx - ts.x * 0.5f, cy - ts.y * 0.5f), col, txt);
}

inline void DrawImageFit(ImDrawList* dl, const CachedTexture& tex, float cx, float cy, float maxW, float maxH, float alpha) {
    if (tex.id == 0 || tex.w <= 0 || tex.h <= 0) return;
    const float asp = static_cast<float>(tex.w) / static_cast<float>(tex.h);
    float w = maxW, h = maxW / asp;
    if (h > maxH) { h = maxH; w = maxH * asp; }
    dl->AddImage(static_cast<ImTextureID>(static_cast<uintptr_t>(tex.id)),
                 ImVec2(cx - w * 0.5f, cy - h * 0.5f),
                 ImVec2(cx + w * 0.5f, cy + h * 0.5f),
                 ImVec2(0, 0), ImVec2(1, 1), WithA(IM_COL32(255, 255, 255, 255), alpha));
}

inline void DrawStatBarRow(ImDrawList* dl, ImFont* fLbl, ImFont* fNum, float x0, float x1, float cy,
                           float u, const char* label, int aVal, int hVal, ImU32 aCol, ImU32 hCol, float alpha) {
    const float midX = (x0 + x1) * 0.5f;
    const float barY = cy + 11.0f * u;
    const float barH = 5.5f * u;
    const float halfW = (x1 - x0) * 0.48f;
    const float total = std::max(1.0f, static_cast<float>(aVal + hVal));
    const float aFrac = std::clamp(static_cast<float>(aVal) / total, 0.08f, 0.92f);
    const float hFrac = 1.0f - aFrac;

    char aBuf[16], hBuf[16];
    std::snprintf(aBuf, sizeof(aBuf), "%d", aVal);
    std::snprintf(hBuf, sizeof(hBuf), "%d", hVal);

    const ImVec2 aSz = fNum->CalcTextSizeA(22.0f * u, 10000.0f, 0.0f, aBuf);
    const ImVec2 hSz = fNum->CalcTextSizeA(22.0f * u, 10000.0f, 0.0f, hBuf);
    dl->AddText(fNum, 22.0f * u, ImVec2(x0, cy - 18.0f * u), WithA(IM_COL32(248, 250, 252, 255), alpha), aBuf);
    dl->AddText(fNum, 22.0f * u, ImVec2(x1 - hSz.x, cy - 18.0f * u), WithA(IM_COL32(248, 250, 252, 255), alpha), hBuf);
    (void)aSz;
    DrawCentered(dl, fLbl, midX, cy - 6.0f * u, 15.0f * u, WithA(IM_COL32(174, 184, 200, 255), alpha), label);

    // Flat crisp dual comparison bar (no glow, no rounded pill fluff)
    const float fullL = x0;
    const float fullR = x1;
    const float splitX = fullL + (fullR - fullL) * aFrac;
    (void)halfW; (void)hFrac;
    dl->AddRectFilled(ImVec2(fullL, barY), ImVec2(fullR, barY + barH), WithA(IM_COL32(34, 40, 52, 255), alpha));
    dl->AddRectFilled(ImVec2(fullL, barY), ImVec2(splitX - 1.5f * u, barY + barH), WithA(aCol, alpha));
    dl->AddRectFilled(ImVec2(splitX + 1.5f * u, barY), ImVec2(fullR, barY + barH), WithA(hCol, alpha));
}

} // namespace halftime_detail

inline void Halftime_Draw() {
    if (!g_ht.active) return;
    const double elapsed = ImGui::GetTime() - g_ht.start;
    if (elapsed < 0.0 || elapsed >= kHtMaxSec) { g_ht.active = false; return; }

    static constexpr double kIntroSec = 2.00;
    static constexpr double kFadeOut  = 0.25;

    const float inA  = std::min(static_cast<float>(elapsed / 0.24), 1.0f);
    const float outA = std::min(static_cast<float>((kHtMaxSec - elapsed) / kFadeOut), 1.0f);
    const float alpha = std::max(0.0f, std::min(inA, outA));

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
    const float W = sz.x, H = sz.y;
    const float u = std::clamp(H / 720.0f, 0.55f, 2.0f);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* fLbl = g_sbCondFont ? g_sbCondFont : (g_wipeNarrowFont ? g_wipeNarrowFont : ImGui::GetFont());
    ImFont* fBig = g_sbWideFont ? g_sbWideFont : (g_wipeDigitFont ? g_wipeDigitFont : fLbl);

    ImU32 awayCol = 0, homeCol = 0;
    report_detail::PickTeamColors(d.away, d.home, awayCol, homeCol);
    const ImU32 aCol = (awayCol && lineup_detail::Luma(awayCol) >= 40.0f) ? awayCol : IM_COL32(42, 82, 138, 255);
    const ImU32 hCol = (homeCol && lineup_detail::Luma(homeCol) >= 40.0f) ? homeCol : IM_COL32(20, 118, 198, 255);
    const ImU32 kWhite  = IM_COL32(248, 250, 253, 255);
    const ImU32 kMuted  = IM_COL32(168, 178, 194, 255);
    const ImU32 kRule   = IM_COL32(255, 255, 255, 62);

    // Matte studio slate backdrop (no wallpaper pattern)
    dl->AddRectFilledMultiColor(
        ImVec2(0, 0), ImVec2(W, H),
        halftime_detail::WithA(halftime_detail::ScaleRgb(aCol, 0.16f), alpha),
        halftime_detail::WithA(IM_COL32(13, 16, 22, 255), alpha),
        halftime_detail::WithA(IM_COL32(10, 12, 16, 255), alpha),
        halftime_detail::WithA(halftime_detail::ScaleRgb(hCol, 0.14f), alpha)
    );

    char qLine[64];
    std::snprintf(qLine, sizeof(qLine), "Q1 %d-%d   |   Q2 %d-%d",
                  d.qAway[0], d.qHome[0], d.qAway[1], d.qHome[1]);

    // =========================================================================
    // PHASE 1: REAL NBA TV HALFTIME INTRO (0.0s - 2.0s)
    // =========================================================================
    if (elapsed < kIntroSec) {
        const float midY = H * 0.5f;
        const float bandH = 196.0f * u;
        const float yTop = midY - bandH * 0.5f;
        const float yBot = midY + bandH * 0.5f;
        const float barW = 18.0f * u;

        // Horizontal center studio band
        dl->AddRectFilled(ImVec2(0, yTop), ImVec2(W, yBot), halftime_detail::WithA(IM_COL32(16, 20, 28, 250), alpha));
        dl->AddLine(ImVec2(0, yTop), ImVec2(W, yTop), halftime_detail::WithA(IM_COL32(236, 240, 246, 175), alpha), 1.5f * u);
        dl->AddLine(ImVec2(0, yBot), ImVec2(W, yBot), halftime_detail::WithA(IM_COL32(236, 240, 246, 175), alpha), 1.5f * u);

        // Clean team-color vertical edge bars
        dl->AddRectFilled(ImVec2(0, yTop), ImVec2(barW, yBot), halftime_detail::WithA(aCol, alpha));
        dl->AddRectFilled(ImVec2(W - barW, yTop), ImVec2(W, yBot), halftime_detail::WithA(hCol, alpha));

        // Top eyebrow label inside band
        const float hdrY = yTop + 42.0f * u;
        halftime_detail::DrawCentered(dl, fBig, W * 0.5f, hdrY, 36.0f * u,
                                      halftime_detail::WithA(kWhite, alpha), "HALFTIME");
        dl->AddLine(ImVec2(W * 0.14f, yTop + 72.0f * u), ImVec2(W * 0.86f, yTop + 72.0f * u),
                    halftime_detail::WithA(kRule, alpha), 1.0f * u);

        // Matchup line: [LOGO] MEM 48  —  54 OKC [LOGO]
        const float rowY = yTop + 124.0f * u;
        char aSc[12], hSc[12];
        std::snprintf(aSc, sizeof(aSc), "%d", d.away.score);
        std::snprintf(hSc, sizeof(hSc), "%d", d.home.score);

        halftime_detail::DrawImageFit(dl, g_htTex.awayLogo, W * 0.25f, rowY, 82.0f * u, 74.0f * u, alpha);
        halftime_detail::DrawCentered(dl, fLbl, W * 0.34f, rowY, 30.0f * u, halftime_detail::WithA(kMuted, alpha), d.away.abbrev);
        halftime_detail::DrawCentered(dl, fBig, W * 0.43f, rowY, 56.0f * u, halftime_detail::WithA(kWhite, alpha), aSc);

        dl->AddLine(ImVec2(W * 0.482f, rowY), ImVec2(W * 0.518f, rowY),
                    halftime_detail::WithA(kMuted, alpha), 2.5f * u);

        halftime_detail::DrawCentered(dl, fBig, W * 0.57f, rowY, 56.0f * u, halftime_detail::WithA(kWhite, alpha), hSc);
        halftime_detail::DrawCentered(dl, fLbl, W * 0.66f, rowY, 30.0f * u, halftime_detail::WithA(kMuted, alpha), d.home.abbrev);
        halftime_detail::DrawImageFit(dl, g_htTex.homeLogo, W * 0.75f, rowY, 82.0f * u, 74.0f * u, alpha);

        // Minimal bottom line-score ticker
        halftime_detail::DrawCentered(dl, fLbl, W * 0.5f, yBot + 26.0f * u, 19.0f * u,
                                      halftime_detail::WithA(kMuted, alpha), qLine);
        return;
    }

    // =========================================================================
    // PHASE 2: REAL NBA TV HALFTIME REPORT (2.0s - 7.8s)
    // =========================================================================
    const float rIn = std::min(static_cast<float>((elapsed - kIntroSec) / 0.24), 1.0f);
    const float ra = alpha * rIn;

    const float padX = 48.0f * u;
    const float topH = 68.0f * u;
    const float botH = 42.0f * u;

    // Top broadcast header bar
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, topH), halftime_detail::WithA(IM_COL32(16, 20, 28, 255), ra));
    dl->AddLine(ImVec2(0, topH), ImVec2(W, topH), halftime_detail::WithA(IM_COL32(236, 240, 246, 150), ra), 1.2f * u);

    const ImVec2 hTs = fBig->CalcTextSizeA(25.0f * u, 10000.0f, 0.0f, "HALFTIME REPORT");
    dl->AddText(fBig, 25.0f * u, ImVec2(padX, (topH - hTs.y) * 0.5f), halftime_detail::WithA(kWhite, ra), "HALFTIME REPORT");

    // Center matchup scoreboard pill inside header
    {
        const float boxW = 280.0f * u;
        const float bx0 = (W - boxW) * 0.5f;
        const float bx1 = bx0 + boxW;
        dl->AddRectFilled(ImVec2(bx0, 10.0f * u), ImVec2(bx0 + 62.0f * u, topH - 10.0f * u), halftime_detail::WithA(aCol, ra));
        dl->AddRectFilled(ImVec2(bx1 - 62.0f * u, 10.0f * u), ImVec2(bx1, topH - 10.0f * u), halftime_detail::WithA(hCol, ra));
        dl->AddRectFilled(ImVec2(bx0 + 62.0f * u, 10.0f * u), ImVec2(bx1 - 62.0f * u, topH - 10.0f * u),
                          halftime_detail::WithA(IM_COL32(22, 26, 36, 255), ra));
        dl->AddRect(ImVec2(bx0, 10.0f * u), ImVec2(bx1, topH - 10.0f * u), halftime_detail::WithA(kRule, ra), 0.0f, 0, 1.0f * u);
        halftime_detail::DrawCentered(dl, fLbl, bx0 + 31.0f * u, topH * 0.5f, 18.0f * u, halftime_detail::WithA(kWhite, ra), d.away.abbrev);
        halftime_detail::DrawCentered(dl, fLbl, bx1 - 31.0f * u, topH * 0.5f, 18.0f * u, halftime_detail::WithA(kWhite, ra), d.home.abbrev);
        char midSc[32];
        std::snprintf(midSc, sizeof(midSc), "%d  -  %d", d.away.score, d.home.score);
        halftime_detail::DrawCentered(dl, fBig, W * 0.5f, topH * 0.5f, 27.0f * u, halftime_detail::WithA(kWhite, ra), midSc);
    }

    const ImVec2 qTs = fLbl->CalcTextSizeA(18.0f * u, 10000.0f, 0.0f, qLine);
    dl->AddText(fLbl, 18.0f * u, ImVec2(W - padX - qTs.x, (topH - qTs.y) * 0.5f), halftime_detail::WithA(kMuted, ra), qLine);

    // Split vertical rule separating Left (Leader Highlight) and Right (Team Comparison)
    const float splitX = W * 0.45f;
    const float bodyY0 = topH + 22.0f * u;
    const float bodyY1 = H - botH - 16.0f * u;
    dl->AddLine(ImVec2(splitX, bodyY0), ImVec2(splitX, bodyY1), halftime_detail::WithA(kRule, ra), 1.0f * u);

    // --- LEFT COLUMN: HALFTIME LEADER ---
    {
        const float lx0 = padX;
        const float lx1 = splitX - 28.0f * u;
        const float lcx = (lx0 + lx1) * 0.5f;
        const ImU32 leadCol = awayLeads ? aCol : hCol;

        // Subtle team accent header strip
        dl->AddRectFilled(ImVec2(lx0, bodyY0), ImVec2(lx0 + 5.0f * u, bodyY0 + 28.0f * u), halftime_detail::WithA(leadCol, ra));
        dl->AddText(fLbl, 18.0f * u, ImVec2(lx0 + 14.0f * u, bodyY0 + 4.0f * u),
                    halftime_detail::WithA(kMuted, ra), "GAME LEADER");

        // Portrait frame
        const float picCy = bodyY0 + (bodyY1 - bodyY0) * 0.41f;
        const float picH  = (bodyY1 - bodyY0) * 0.58f;
        if (g_htTex.leaderPic.id != 0) {
            halftime_detail::DrawImageFit(dl, g_htTex.leaderPic, lcx, picCy, lx1 - lx0 - 16.0f * u, picH, ra);
        } else {
            halftime_detail::DrawImageFit(dl, awayLeads ? g_htTex.awayLogo : g_htTex.homeLogo, lcx, picCy, 180.0f * u, 180.0f * u, ra);
        }

        // Player name + team/pos
        char nmBuf[64], subBuf[64];
        std::snprintf(nmBuf, sizeof(nmBuf), "%s", lead.lastName[0] ? lead.lastName : (leadTeam.abbrev[0] ? leadTeam.abbrev : "LEADER"));
        for (int i = 0; nmBuf[i]; ++i) nmBuf[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(nmBuf[i])));
        std::snprintf(subBuf, sizeof(subBuf), "%s  |  %s", leadTeam.abbrev, lead.posNum[0] ? lead.posNum : "STARTER");

        const float nameY = bodyY1 - 96.0f * u;
        halftime_detail::DrawFitCentered(dl, fBig, lcx, nameY, 34.0f * u, lx1 - lx0 - 10.0f * u,
                                         halftime_detail::WithA(kWhite, ra), nmBuf);
        halftime_detail::DrawCentered(dl, fLbl, lcx, nameY + 26.0f * u, 16.5f * u,
                                      halftime_detail::WithA(kMuted, ra), subBuf);

        // Clean hairline-separated stat row: PTS | REB | AST | FGM
        const float rowTop = bodyY1 - 54.0f * u;
        dl->AddLine(ImVec2(lx0, rowTop), ImVec2(lx1, rowTop), halftime_detail::WithA(kRule, ra), 1.0f * u);
        const float cellW = (lx1 - lx0) / 4.0f;
        const char* sLbls[4] = { "PTS", "REB", "AST", "FGM" };
        const int   sVals[4] = { lead.pts, lead.reb, lead.ast, lead.fgm };
        for (int i = 0; i < 4; ++i) {
            const float ccx = lx0 + cellW * (i + 0.5f);
            if (i > 0) {
                dl->AddLine(ImVec2(lx0 + cellW * i, rowTop + 10.0f * u),
                            ImVec2(lx0 + cellW * i, bodyY1 - 4.0f * u),
                            halftime_detail::WithA(kRule, ra), 1.0f * u);
            }
            char vBuf[16];
            std::snprintf(vBuf, sizeof(vBuf), "%d", sVals[i]);
            halftime_detail::DrawCentered(dl, fBig, ccx, rowTop + 22.0f * u, 28.0f * u, halftime_detail::WithA(kWhite, ra), vBuf);
            halftime_detail::DrawCentered(dl, fLbl, ccx, rowTop + 44.0f * u, 13.5f * u, halftime_detail::WithA(kMuted, ra), sLbls[i]);
        }
    }

    // --- RIGHT COLUMN: TEAM COMPARISON ---
    {
        const float rx0 = splitX + 32.0f * u;
        const float rx1 = W - padX;
        halftime_detail::DrawCentered(dl, fBig, (rx0 + rx1) * 0.5f, bodyY0 + 18.0f * u, 24.0f * u,
                                      halftime_detail::WithA(kWhite, ra), "TEAM COMPARISON");
        dl->AddLine(ImVec2(rx0, bodyY0 + 42.0f * u), ImVec2(rx1, bodyY0 + 42.0f * u),
                    halftime_detail::WithA(kRule, ra), 1.0f * u);

        // Team abbrev row above bars
        dl->AddText(fLbl, 17.0f * u, ImVec2(rx0, bodyY0 + 50.0f * u), halftime_detail::WithA(aCol, ra), d.away.abbrev);
        const ImVec2 hbSz = fLbl->CalcTextSizeA(17.0f * u, 10000.0f, 0.0f, d.home.abbrev);
        dl->AddText(fLbl, 17.0f * u, ImVec2(rx1 - hbSz.x, bodyY0 + 50.0f * u), halftime_detail::WithA(hCol, ra), d.home.abbrev);

        const float listTop = bodyY0 + 96.0f * u;
        const float stepY   = (bodyY1 - listTop) / 6.0f;
        halftime_detail::DrawStatBarRow(dl, fLbl, fBig, rx0, rx1, listTop + stepY * 0, u, "FIELD GOALS MADE", d.away.fgm, d.home.fgm, aCol, hCol, ra);
        halftime_detail::DrawStatBarRow(dl, fLbl, fBig, rx0, rx1, listTop + stepY * 1, u, "3-PT MADE",        d.away.tpm, d.home.tpm, aCol, hCol, ra);
        halftime_detail::DrawStatBarRow(dl, fLbl, fBig, rx0, rx1, listTop + stepY * 2, u, "REBOUNDS",         d.away.reb, d.home.reb, aCol, hCol, ra);
        halftime_detail::DrawStatBarRow(dl, fLbl, fBig, rx0, rx1, listTop + stepY * 3, u, "ASSISTS",          d.away.ast, d.home.ast, aCol, hCol, ra);
        halftime_detail::DrawStatBarRow(dl, fLbl, fBig, rx0, rx1, listTop + stepY * 4, u, "STEALS",           d.away.stl, d.home.stl, aCol, hCol, ra);
        halftime_detail::DrawStatBarRow(dl, fLbl, fBig, rx0, rx1, listTop + stepY * 5, u, "TURNOVERS",        d.away.tov, d.home.tov, aCol, hCol, ra);
    }

    // Bottom broadcast ticker bar
    dl->AddLine(ImVec2(0, H - botH), ImVec2(W, H - botH), halftime_detail::WithA(kRule, ra), 1.0f * u);
    char foot[96];
    std::snprintf(foot, sizeof(foot), "UP NEXT: %s AT %s  -  SECOND HALF COMING UP",
                  d.away.teamName[0] ? d.away.teamName : d.away.abbrev,
                  d.home.teamName[0] ? d.home.teamName : d.home.abbrev);
    halftime_detail::DrawCentered(dl, fLbl, W * 0.5f, H - botH * 0.5f, 16.5f * u,
                                  halftime_detail::WithA(kMuted, ra), foot);
}