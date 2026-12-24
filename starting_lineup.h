#pragma once
// Phase 1: tip-off Starting Five (away, then home). Include after player_wipe.h.
#include "player_wipe.h"

static constexpr double kLineupTeamSec = 3.0;

struct LineupPlayer {
    char firstName[32];
    char lastName[32];
    char posNum[24];      // "PG | #30"
    char portraitKey[64];
};

struct LineupTeam {
    char         teamName[48];
    char         logoKey[48];
    ImU32        primary;
    ImU32        secondary;
    LineupPlayer players[5];
};

struct LineupData {
    LineupTeam away;
    LineupTeam home;
};

struct LineupState {
    bool       active;
    double     start;
    LineupData data;
};

inline LineupState g_lineup = {};
inline ImFont*     g_lineupFont = nullptr; // wide sans (system Roboto); narrow font if missing

inline void Lineup_Trigger(const LineupData& data) {
    Wipe_ClearTexCache(); // so the cache cannot flush mid-frame with 10 portraits
    g_lineup.data   = data;
    g_lineup.start  = ImGui::GetTime();
    g_lineup.active = true;
}

inline void Lineup_Dismiss() { g_lineup.active = false; }

namespace lineup_detail {

// Coordinates below are pixels of the 1344x756 target mockup
struct Canvas {
    ImDrawList* dl;
    ImFont*     font;
    float       s, ox, oy, alpha;
    ImVec2 P(float x, float y) const { return ImVec2(ox + x * s, oy + y * s); }
    ImU32 C(ImU32 col, float a = 1.0f) const { return wipe_detail::WithAlpha(col, alpha * a); }

    float Width(const char* text, float size, float space) const {
        float w = 0.0f;
        for (const char* p = text; *p;) {
            const char* e = p + 1;
            while ((*e & 0xC0) == 0x80) ++e; // one UTF-8 character
            w += font->CalcTextSizeA(size, FLT_MAX, 0.0f, p, e).x + space;
            p = e;
        }
        return w > 0.0f ? w - space : 0.0f;
    }

    // Letter-spaced text. align: 0 left, 0.5 center, 1 right. Shrinks to maxW.
    void Text(const char* text, float x, float y, float size, float space, ImU32 col,
              float align = 0.0f, float maxW = 0.0f, bool bold = false) const {
        float w = Width(text, size, space);
        if (maxW > 0.0f && w > maxW) { const float k = maxW / w; size *= k; space *= k; w = maxW; }
        float cx = x - w * align;
        for (const char* p = text; *p;) {
            const char* e = p + 1;
            while ((*e & 0xC0) == 0x80) ++e;
            dl->AddText(font, size * s, P(cx, y), C(col), p, e);
            if (bold) dl->AddText(font, size * s, P(cx + size * 0.03f, y), C(col), p, e);
            cx += font->CalcTextSizeA(size, FLT_MAX, 0.0f, p, e).x + space;
            p = e;
        }
    }
};

static constexpr ImU32 kWhite = IM_COL32(255, 255, 255, 255);
static constexpr ImU32 kGray  = IM_COL32(150, 155, 165, 255);

inline void Card(const Canvas& c, const LineupTeam& team, const LineupPlayer& p, float x, float y) {
    const float w = 212.0f, h = 282.0f, mid = x + w * 0.5f;
    const ImU32 accent = team.secondary;

    char pos[8] = "";
    for (int i = 0; i < 7 && p.posNum[i] && p.posNum[i] != ' ' && p.posNum[i] != '|'; ++i) pos[i] = p.posNum[i];
    const char* hash = std::strchr(p.posNum, '#');

    c.dl->AddCircleFilled(c.P(x + 4.0f, y - 24.0f), 4.5f * c.s, c.C(accent));
    c.Text(pos, x + 19.0f, y - 34.0f, 19.0f, 0.5f, kGray);

    const float ix = x + 8.0f, iy = y + 8.0f, iw = w - 16.0f, ih = h - 15.0f;
    c.dl->AddRectFilled(c.P(x, y), c.P(x + w, y + h), c.C(IM_COL32(24, 26, 32, 255)));
    c.dl->AddRectFilled(c.P(ix, iy), c.P(ix + iw, iy + ih), c.C(IM_COL32(32, 35, 43, 255)));

    const CachedTexture pic = Wipe_GetTexture(kPortraitDir, kPortraitDirAlt, p.portraitKey, "port");
    if (pic.id != 0) {
        // Cover the box, keeping the top of the image (the head)
        const float boxAsp = iw / ih;
        const float imgAsp = static_cast<float>(pic.w) / static_cast<float>(pic.h);
        float u0 = 0.0f, v1 = 1.0f;
        if (imgAsp > boxAsp) u0 = (1.0f - boxAsp / imgAsp) * 0.5f;
        else                 v1 = imgAsp / boxAsp;
        c.dl->AddImage((ImTextureID)(uintptr_t)pic.id, c.P(ix, iy), c.P(ix + iw, iy + ih),
                       ImVec2(u0, 0.0f), ImVec2(1.0f - u0, v1), c.C(kWhite));
    } else {
        const char initials[3] = { p.firstName[0], p.lastName[0], '\0' };
        c.Text(initials, mid, y + 100.0f, 72.0f, 2.0f, accent, 0.5f, iw, true);
    }

    c.dl->AddRect(c.P(x, y), c.P(x + w, y + h), c.C(kWhite, 0.28f), 0.0f, 0, 1.0f);
    c.dl->AddRectFilled(c.P(x, y), c.P(x + w, y + 5.0f), c.C(accent));
    c.dl->AddTriangleFilled(c.P(x + w - 11.0f, y + h), c.P(x + w, y + h - 11.0f), c.P(x + w, y + h), c.C(accent));

    c.Text(p.lastName, mid, y + 300.0f, 25.0f, 1.2f, kWhite, 0.5f, w, true);
    if (hash) {
        c.dl->AddRectFilled(c.P(mid - 28.0f, y + 333.0f), c.P(mid + 28.0f, y + 360.0f), c.C(IM_COL32(36, 39, 48, 255)), 13.5f * c.s);
        c.dl->AddRect(c.P(mid - 28.0f, y + 333.0f), c.P(mid + 28.0f, y + 360.0f), c.C(kWhite, 0.14f), 13.5f * c.s);
        c.Text(hash, mid, y + 337.0f, 18.0f, 0.0f, kGray, 0.5f, 50.0f);
    }
}

} // namespace lineup_detail

inline void Lineup_Draw() {
    if (!g_lineup.active) return;
    const double elapsed = ImGui::GetTime() - g_lineup.start;
    if (elapsed < 0.0 || elapsed >= 2.0 * kLineupTeamSec) { g_lineup.active = false; return; }

    const bool  home = elapsed >= kLineupTeamSec;
    const float t    = static_cast<float>(home ? elapsed - kLineupTeamSec : elapsed);
    const float in   = std::min(t / 0.20f, 1.0f);
    const float out  = std::min((static_cast<float>(kLineupTeamSec) - t) / 0.20f, 1.0f);
    // Background stays up between the two teams so the game does not flash through
    const float bgA = elapsed < 0.20 ? in : (elapsed > 2.0 * kLineupTeamSec - 0.20 ? out : 1.0f);

    using lineup_detail::kWhite;
    using lineup_detail::kGray;
    const LineupTeam& team = home ? g_lineup.data.home : g_lineup.data.away;
    const ImVec2 sz = ImGui::GetIO().DisplaySize;

    lineup_detail::Canvas c;
    c.dl    = ImGui::GetForegroundDrawList();
    c.font  = g_lineupFont ? g_lineupFont : (g_wipeNarrowFont ? g_wipeNarrowFont : ImGui::GetFont());
    c.s     = std::min(sz.x / 1344.0f, sz.y / 756.0f);
    c.ox    = (sz.x - 1344.0f * c.s) * 0.5f;
    c.oy    = (sz.y - 756.0f * c.s) * 0.5f;
    c.alpha = std::max(0.0f, std::min(in, out));

    c.dl->AddRectFilled(ImVec2(0, 0), sz, wipe_detail::WithAlpha(IM_COL32(19, 20, 25, 255), bgA * 0.97f));

    const CachedTexture logo = Wipe_LoadTeamLogo(team.logoKey, team.teamName);
    if (logo.id != 0) wipe_detail::DrawLogo(c.dl, logo, c.P(672, 330).x, c.P(672, 330).y, 520.0f * c.s, c.alpha * 0.07f);

    // Frame lines with team-color corner ticks
    for (const float x : {42.0f, 1302.0f}) {
        c.dl->AddLine(c.P(x, 0), c.P(x, 756), c.C(kWhite, 0.10f), 1.0f);
        c.dl->AddLine(c.P(x, 0), c.P(x, 27), c.C(team.secondary), 2.0f * c.s);
        c.dl->AddLine(c.P(x, 729), c.P(x, 756), c.C(team.secondary), 2.0f * c.s);
    }
    for (const float y : {41.0f, 714.0f}) {
        c.dl->AddLine(c.P(0, y), c.P(1344, y), c.C(kWhite, 0.10f), 1.0f);
        c.dl->AddLine(c.P(0, y), c.P(27, y), c.C(team.secondary), 2.0f * c.s);
        c.dl->AddLine(c.P(1317, y), c.P(1344, y), c.C(team.secondary), 2.0f * c.s);
    }

    const CachedTexture nba = Wipe_GetTexture(kLogoDir, kLogoDirAlt, "nba", "logo");
    if (nba.id != 0) wipe_detail::DrawLogo(c.dl, nba, c.P(96, 92).x, c.P(96, 92).y, 52.0f * c.s, c.alpha);
    c.Text("2K27", 126.0f, 82.0f, 20.0f, 1.0f, IM_COL32(225, 40, 50, 255));

    c.Text(team.teamName, 1198.0f, 82.0f, 20.0f, 1.6f, kGray, 1.0f, 500.0f);
    if (logo.id != 0) wipe_detail::DrawLogo(c.dl, logo, c.P(1237, 92).x, c.P(1237, 92).y, 46.0f * c.s, c.alpha);

    c.Text("STARTING FIVE", 84.0f, 143.0f, 90.0f, 8.0f, IM_COL32(240, 241, 244, 255), 0.0f, 730.0f);
    c.dl->AddLine(c.P(84, 252), c.P(1260, 252), c.C(kWhite, 0.28f), 1.0f);

    const float slide = (1.0f - wipe_detail::EaseOutCubic(in)) * 30.0f;
    for (int i = 0; i < 5; ++i)
        lineup_detail::Card(c, team, team.players[i], 84.0f + i * 241.0f, 333.0f + slide);
}
