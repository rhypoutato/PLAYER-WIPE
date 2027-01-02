#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/input.h>
#include <android/log.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <dlfcn.h>
#include <link.h>
#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"
#include "hud_font_data.h"
#include "narrow_font_data.h"
#include "name_font_data.h"
#include "eurostile_font_data.h"
#include "barlow_cond_font_data.h"
#include "montserrat_bold_font_data.h"
#include "montserrat_italic_font_data.h"
#include "player_wipe.h"
#include "halftime_report.h"
#include "scorebug.h"
#include "title_card.h"
#include "mod_menu.h"
#include "mod_hub.h"
#include "sub_menu.h"
#include "pause_menu.h"

#define LOG_TAG "libpwipe"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)

// Set to false once verified in-game to restore 0% idle overhead & remove debug strip
static constexpr bool kDebugMode = false;

// Skip calling original Wipe_Draw so the game's default logo wipe is completely removed
static constexpr bool kHideDefaultWipe = true;

// Force PregameStartingLineups_GetMode() -> 0 so the game skips its default pregame lineup
// and goes Titlecard -> custom Starting Five -> pregame ritual immediately
static constexpr bool kHideDefaultLineup = true;
// Skip default HalftimeShowState_Menu_Draw when custom Halftime Report is active
static constexpr bool kHideDefaultHalftime = true;
// Suppress default 2K scorebug, flyouts, violations & substitution popup
static constexpr bool kHideDefaultScorebug = true;

// Exact hook symbol observed in original libpwipe.so
static const char* kWipeDrawSym = "_Z9Wipe_DrawP4WIPE";

using WipeDraw_t = void (*)(void* wipe);
static WipeDraw_t g_origWipeDraw = nullptr;

using EglSwap_t = EGLBoolean (*)(EGLDisplay, EGLSurface);
static std::atomic<bool>      g_swap_hooked{false};
static std::atomic<EglSwap_t> g_orig_swap{nullptr};
static std::atomic<EglSwap_t> g_court_swap{nullptr};
static std::atomic<uintptr_t> g_court_base{0};
static std::atomic<uintptr_t> g_court_rx{0};
static std::atomic<uintptr_t> g_jersey_base{0};
static std::atomic<uintptr_t> g_ctrl_base{0};
// what the controller calls next (jersey); set by SpliceController
static std::atomic<EGLBoolean (*)(EGLDisplay, EGLSurface)> g_below_ctrl{nullptr};

// Verified live game lookup symbols from pwipe_syms.txt, pwipe_check2.txt & pwipe_team2.txt
using GetLastScorer_t  = void* (*)();
using GetStatInt_t     = int (*)(const void* playerData);
using GetJerseyNum_t   = int (*)(const void* playerData);
using GetPlayerName_t  = const void* (*)(const void* playerData);
using GetTeamByIndex_t = const void* (*)(int index);

static GetLastScorer_t  g_getLastScorer  = nullptr;
static GetStatInt_t     g_getPts         = nullptr;
static GetStatInt_t     g_getPlayerOvr   = nullptr;
static GetStatInt_t     g_getReb         = nullptr;
static GetStatInt_t     g_getAst         = nullptr;
static GetStatInt_t     g_getStl         = nullptr;
static GetStatInt_t     g_getBlk         = nullptr;
static GetStatInt_t     g_getTo          = nullptr;
static GetStatInt_t     g_getFgm         = nullptr;
static GetStatInt_t     g_get3pm         = nullptr;
static GetStatInt_t     g_getFtm         = nullptr;
using GetPlayerStatFloat_t = float (*)(const void*, int, int, int);
static GetPlayerStatFloat_t g_statGetPlayerStat = nullptr;
using GetStatIntPeriod_t = int (*)(const void*, int);
static GetStatInt_t       g_getPm          = nullptr;
static GetStatIntPeriod_t g_getAiPm        = nullptr;
static GetJerseyNum_t   g_getJersey      = nullptr;
static GetPlayerName_t  g_getFirstName   = nullptr;
static GetPlayerName_t  g_getLastName    = nullptr;
static GetTeamByIndex_t g_getTeamByIndex = nullptr;

// The game's text lookup: VCLocalize()->GetString(string_crc)
using VCLocalize_t    = void* (*)();
using LocalizeGet_t   = const uint16_t* (*)(void* self, uint32_t crc);
static VCLocalize_t  g_vcLocalize  = nullptr;
static LocalizeGet_t g_localizeGet = nullptr;

// Starting Five. Event hooks return uintptr_t so x0 passes through; real return types are unknown.
using GameEvent_t    = uintptr_t (*)();
using QuarterStart_t = uintptr_t (*)(int quarter);
using GetTeam_t      = const void* (*)();
using GetStarter_t   = const void* (*)(const void* teamData, int slot);
using GetScore_t     = int (*)();
static GameEvent_t    g_origHuddleBreak  = nullptr;
static GameEvent_t    g_origJumpBall     = nullptr;
using LineupPlayerFn_t = uintptr_t (*)(int index);
static GameEvent_t      g_origLineupInit   = nullptr;
static LineupPlayerFn_t g_origLineupPlayer = nullptr;
using HalftimeDraw_t = void (*)(void* proc);
static QuarterStart_t g_origQuarterStart   = nullptr;
static QuarterStart_t g_origQuarterEnded   = nullptr;
static GameEvent_t    g_origHalfTimeStart  = nullptr;
static QuarterStart_t g_origGameEndedInt   = nullptr;
static GameEvent_t    g_origGameEndedVoid  = nullptr;
static HalftimeDraw_t g_origHalftimeDraw   = nullptr;
static GetTeam_t      g_getHomeTeam      = nullptr;
static GetTeam_t      g_getAwayTeam      = nullptr;

// Association / MyLeague / Playoff getters (safe dlsym, graceful no-op in Quick Play)
using AssocGetDate_t        = uint32_t (*)();
using AssocFindGameOff_t    = const void* (*)(uint32_t date, int offset, const void* team);
using AssocFindNextGame_t   = const void* (*)(uint32_t date, const void* team);
using AssocGameBool_t       = bool (*)(const void* game);
using AssocGamePtr_t        = const void* (*)(const void* game);
using AssocGameOpp_t        = const void* (*)(const void* game, const void* team);
using AssocGameScore_t      = int (*)(const void* game, int teamSide);
using AssocGameInt_t        = int (*)(const void* game);
using AssocTeamFloat_t      = float (*)(const void* team);
using AssocTeamInt_t        = int (*)(const void* team);
using AssocTeamIntArg_t     = int (*)(const void* team, int arg);
using AssocTeamConfRank_t   = int (*)(const void* team, int* outRank, bool* outTied);
using AssocMatchupInt_t     = int (*)(const void* teamA, const void* teamB);

static AssocGetDate_t      g_assocGetDate      = nullptr;
static AssocFindGameOff_t  g_assocFindGameOff  = nullptr;
static AssocFindNextGame_t g_assocFindNextGame = nullptr;
static AssocGameBool_t     g_assocGamePlayed   = nullptr;
static AssocGameBool_t     g_assocGamePlayoff  = nullptr;
static AssocGamePtr_t      g_assocGameHome     = nullptr;
static AssocGamePtr_t      g_assocGameAway     = nullptr;
static AssocGamePtr_t      g_assocGameWinner   = nullptr;
static AssocGameOpp_t      g_assocGameOpp      = nullptr;
static AssocGameScore_t    g_assocGameScore    = nullptr;
static AssocGameBool_t     g_assocGameOT       = nullptr;
static AssocGameInt_t      g_assocPlayoffRound = nullptr;
static AssocGameInt_t      g_assocSeriesLen    = nullptr;
static AssocGameInt_t      g_assocSeriesGameNo = nullptr;
static AssocTeamInt_t      g_assocPlayoffSeed  = nullptr;
static AssocTeamFloat_t    g_assocWinPct       = nullptr;
static AssocTeamInt_t      g_assocWinStreak    = nullptr;
static AssocTeamInt_t      g_assocLoseStreak   = nullptr;
static AssocTeamIntArg_t   g_assocLast10W      = nullptr;
static AssocTeamIntArg_t   g_assocLast10L      = nullptr;
static AssocTeamConfRank_t g_assocConfRank     = nullptr;
static AssocTeamInt_t      g_assocConf         = nullptr;
static AssocTeamFloat_t    g_assocGamesBack    = nullptr;
static AssocMatchupInt_t   g_assocMatchupW     = nullptr;
static AssocMatchupInt_t   g_assocMatchupL     = nullptr;
using GetUserTeam_t        = const void* (*)();
using GetUserTeamFlag_t    = int (*)(const void* team);
using GetPlayerPos_t       = int (*)(const void* pd);
static GetUserTeam_t       g_getUserTeam       = nullptr;
static GetUserTeamFlag_t   g_getUserTeamFlag   = nullptr;
static GetPlayerPos_t      g_getPlayerPos      = nullptr;
using PauseVoidFn_t        = void (*)(void* proc);
using PauseBoolFn_t        = bool (*)();
static PauseVoidFn_t       g_pauseResume       = nullptr;
static PauseBoolFn_t       g_pauseIsMain       = nullptr;
static PauseBoolFn_t       g_pauseTimeoutOk    = nullptr;
static PauseVoidFn_t       g_pauseCallTimeout  = nullptr;
static PauseBoolFn_t       g_assocIsPlayoffs   = nullptr;
static PauseBoolFn_t       g_refInPregame      = nullptr;
static PauseBoolFn_t       g_crowdReady        = nullptr;
using PauseEndFn_t         = void (*)(int reason);
static PauseEndFn_t        g_pauseEndFn        = nullptr;
using PauseEvtVoidFn_t     = void (*)();
using PauseMenuItemFn_t    = void (*)(void* proc, void* item);
static PauseEvtVoidFn_t    g_evtPauseEnd       = nullptr;
static PauseBoolFn_t       g_cameraMenuActive  = nullptr;
static PauseBoolFn_t       g_replayNike        = nullptr;
static PauseBoolFn_t       g_replayInstPlay    = nullptr;
static PauseBoolFn_t       g_replayInstTape    = nullptr;
static PauseBoolFn_t       g_replayLoaded      = nullptr;
static PauseBoolFn_t       g_replayCommentary  = nullptr;
static bool IsAnyReplayActive() {
    for (PauseBoolFn_t fn : { g_replayNike, g_replayInstPlay, g_replayInstTape, g_replayLoaded,
                              g_replayCommentary, g_cameraMenuActive }) {
        if (fn && fn()) return true;
    }
    return false;
}
static PauseVoidFn_t       g_instantReplayInit = nullptr;
// Note: SlideOnNav_OptionsMenu_ActivateItem_* only mutate [x1+off] flags (crash on nullptr); removed.
using PausePopupFn_t       = void (*)(void* proc, const void* menu);
static PauseEvtVoidFn_t    g_evtPauseStart     = nullptr;
static PauseVoidFn_t       g_pauseGameFn       = nullptr;
static PausePopupFn_t      g_pausePopupFn      = nullptr;
static PausePopupFn_t      g_pausePushCascadeFn = nullptr;
static PausePopupFn_t      g_procPopSwitchTo   = nullptr;
static const void*         g_menuBoxScoreInGame = nullptr;
static const void*         g_menuPauseTeamStats = nullptr;
static const void*         g_menuOptionsGamePlay = nullptr;
static const void*         g_menuOptionsGameRules = nullptr;
static const void*         g_menuOptionsPresentation = nullptr;
static const void*         g_menuOptionsVideo  = nullptr;
static const void*         g_menuControllerCfg = nullptr;
static const void*         g_menuAdvControls   = nullptr;
static const void*         g_menuChooseSide    = nullptr;
static const void*         g_menuCamera        = nullptr;
static const void*         g_menuInstantReplay = nullptr;
static void*               g_lastPauseProc     = nullptr;
static bool                g_pauseSubScreenActive = false;
static bool                g_pregameObserversInstalled = false;
static double              g_titleBarDelayUntil = 0.0;
// Safe 4-byte atomic runtime NOP toggle at Menu_CommonDraw bl 0xf2e4f0 (leaves sigx_app @ 0xf3462c untouched)
// v27.8: zero .text mprotect at startup (keeps auto-load 100% healthy).
// Sites are patched lazily on demand with immediate PROT_READ|PROT_EXEC restore.
static uintptr_t g_gameBase            = 0;
static void ForceCreditsDoneState();
static uint32_t* g_commonDrawCallSite  = nullptr;
static bool      g_commonDrawPatched   = false;
static constexpr uint32_t kCommonDrawOrigWord = 0x97ffe792u; // bl 0xf2e4f0
static constexpr uint32_t kArm64NopWord       = 0xd503201fu; // nop
// Game_DrawCommon2D Test-B sites (hide EOQ/SOQ/halftime/titlecard; auto-restore during live play)
static constexpr uintptr_t kDraw2DOffsets[3]   = { 0x157da8cu, 0x157da90u, 0x157daacu };
static constexpr uint32_t  kDraw2DExpected[3]  = { 0x97d84c31u, 0x97d8ee1cu, 0x97d84ce1u }; // verified from libnba2k20_clean_opt.so
static uint32_t  g_draw2DOrigWords[3]  = { 0, 0, 0 };
static bool      g_draw2DOrigSaved     = false;
static bool      g_draw2DPatched       = false;
using AudioVoidFn_t        = void (*)();
using AudioGetFloatFn_t    = float (*)();
struct AudioChannelSyms {
    AudioGetFloatFn_t get;
    AudioVoidFn_t     inc;
    AudioVoidFn_t     dec;
};
static AudioChannelSyms    g_audioCh[8]        = {};
static AudioVoidFn_t       g_globalUpdateAudio = nullptr;
static AudioVoidFn_t       g_gameUpdateAudio   = nullptr;
using MainGetInst_t        = void* (*)();
using MenuGetCtrlId_t      = int (*)(const void* proc);
using CtrlGetInt_t         = int (*)(int ctrlId);
using CtrlVoidInt_t        = void (*)(int ctrlId);
using CtrlSetInt_t         = void (*)(int ctrlId, int val);
static MainGetInst_t       g_mainGetInst       = nullptr;
static MenuGetCtrlId_t     g_menuGetCtrlId     = nullptr;
static CtrlGetInt_t        g_gdGetCtrlCfg      = nullptr;
static CtrlVoidInt_t       g_gdIncCtrlCfg      = nullptr;
static CtrlVoidInt_t       g_gdDecCtrlCfg      = nullptr;
static CtrlGetInt_t        g_gdGetCtrlSize     = nullptr;
static CtrlSetInt_t        g_gdSetCtrlSize     = nullptr;
static CtrlGetInt_t        g_gdGetCtrlLS       = nullptr;
static CtrlVoidInt_t       g_gdIncCtrlLS       = nullptr;
static CtrlVoidInt_t       g_gdDecCtrlLS       = nullptr;
static CtrlGetInt_t        g_gdGetCtrlRSS      = nullptr;
static CtrlSetInt_t        g_gdSetCtrlRSS      = nullptr;
using SwitchMenuFn_t       = void (*)(void* proc, const void* sub);
static SwitchMenuFn_t      g_switchGameRules   = nullptr;
static SwitchMenuFn_t      g_switchPres        = nullptr;
// Safe zeroed dummy MENU_NAVIGATION_SUBITEM buffer (prevents 0x2c SIGSEGV when launching directly)
alignas(16) static uint8_t s_dummySubItem[256] = {};
static void*               g_pauseProc         = nullptr;

static int LookupNbaConferenceByAbbrev(const char* abbrev) {
    if (!abbrev || !abbrev[0]) return -1;
    // Returns 0 = EAST, 1 = WEST (exact 30-team NBA table; avoids inverted engine enum)
    static const char* kEast[] = {
        "ATL", "BOS", "BKN", "BRK", "CHA", "CHO", "CHI", "CLE",
        "DET", "IND", "MIA", "MIL", "NYK", "ORL", "PHI", "TOR", "WAS", "WSH"
    };
    for (const char* e : kEast) {
        if (strcasecmp(abbrev, e) == 0) return 0;
    }
    static const char* kWest[] = {
        "DAL", "DEN", "GSW", "HOU", "LAC", "LAL", "MEM", "MIN",
        "NOP", "NOH", "OKC", "PHX", "PHO", "POR", "SAC", "SAS", "UTA"
    };
    for (const char* w : kWest) {
        if (strcasecmp(abbrev, w) == 0) return 1;
    }
    return -1;
}

static bool IsPlausiblePtr(const void* p);
static bool IsMapped(const void* p, size_t n);

static void UpdateAssocState(double now) {
    static double s_lastAssocPoll = -10.0;
    static const void* s_lastHome = nullptr;
    static const void* s_lastAway = nullptr;
    // Strict loading-screen safety: require real mapped teams + loaded abbreviations before calling any Association getter
    if (!g_sb.away.abbrev[0] || !g_sb.home.abbrev[0]) {
        g_assoc.valid = false;
        return;
    }
    const void* home = g_getHomeTeam ? g_getHomeTeam() : nullptr;
    const void* away = g_getAwayTeam ? g_getAwayTeam() : nullptr;
    if (!IsPlausiblePtr(home) || !IsMapped(home, 0x100) ||
        !IsPlausiblePtr(away) || !IsMapped(away, 0x100)) {
        g_assoc.valid = false;
        return;
    }
    const bool teamsChanged = (home != s_lastHome || away != s_lastAway);
    const double minPoll = g_assoc.valid ? 2.0 : 0.30;
    if (!teamsChanged && (now - s_lastAssocPoll) < minPoll) return;
    s_lastAssocPoll = now;
    s_lastHome = home;
    s_lastAway = away;

    SbAssocState out{};
    const uint32_t curDate = g_assocGetDate ? g_assocGetDate() : 0u;
    out.currentDate = curDate;
    if (curDate == 0u) {
        g_assoc = out;
        return;
    }

    auto fillTeam = [&](SbAssocTeam& dst, const void* team, const void* opp) {
        dst.valid = true;
        const int exactConf = LookupNbaConferenceByAbbrev(team == away ? g_sb.away.abbrev : g_sb.home.abbrev);
        if (exactConf >= 0) dst.conf = exactConf;
        else if (g_assocConf) dst.conf = (g_assocConf(team) == 0) ? 1 : 0;
        if (g_assocConfRank) {
            int rk = 0; bool tied = false;
            g_assocConfRank(team, &rk, &tied);
            if (rk >= 0 && rk < 30) dst.confRank = rk + 1;
        }
        if (g_assocPlayoffSeed) {
            const int sd = g_assocPlayoffSeed(team);
            if (sd > 0 && sd <= 16) dst.seed = sd;
        }
        if (g_assocWinPct) {
            const float wp = g_assocWinPct(team);
            if (wp >= 0.0f && wp <= 1.0f) dst.winPct = wp;
        }
        if (g_assocGamesBack) {
            const float gb = g_assocGamesBack(team);
            if (gb >= 0.0f && gb < 82.0f) dst.gamesBack = gb;
        }
        if (g_assocWinStreak) dst.winStreak = g_assocWinStreak(team);
        if (g_assocLoseStreak) dst.loseStreak = g_assocLoseStreak(team);
        if (g_assocLast10W && g_assocLast10L) {
            const int w10 = g_assocLast10W(team, 0);
            const int l10 = g_assocLast10L(team, 0);
            if (w10 >= 0 && l10 >= 0 && (w10 + l10) <= 10) {
                dst.l10W = w10;
                dst.l10L = l10;
            }
        }
        if (g_assocMatchupW && g_assocMatchupL) {
            const int mw = g_assocMatchupW(team, opp);
            const int ml = g_assocMatchupL(team, opp);
            if (mw >= 0 && ml >= 0 && (mw + ml) <= 82) {
                dst.h2hWins = mw;
                dst.h2hLosses = ml;
            }
        }

        // Last 5 played games -> exact PPG / OPP PPG + last game result
        if (g_assocFindGameOff && g_assocGamePlayed && g_assocGameScore && g_assocGameWinner && g_assocGameHome) {
            int sumFor = 0, sumOpp = 0, cnt = 0;
            for (int off = -1; off >= -5; --off) {
                const void* gm = g_assocFindGameOff(curDate, off, team);
                if (!gm || !g_assocGamePlayed(gm)) continue;
                const bool isHome = (g_assocGameHome(gm) == team);
                const int scFor = g_assocGameScore(gm, isHome ? 1 : 0);
                const int scOpp = g_assocGameScore(gm, isHome ? 0 : 1);
                if (scFor <= 0 && scOpp <= 0) continue;
                sumFor += scFor;
                sumOpp += scOpp;
                const bool won = (g_assocGameWinner(gm) == team);
                if (won) dst.l5W++; else dst.l5L++;
                if (cnt == 0) {
                    const bool ot = g_assocGameOT ? g_assocGameOT(gm) : false;
                    std::snprintf(dst.lastGame, sizeof(dst.lastGame), "%s %d-%d%s",
                                  won ? "W" : "L", scFor, scOpp, ot ? " (OT)" : "");
                }
                cnt++;
            }
            if (cnt > 0) {
                dst.l5Ppg = static_cast<float>(sumFor) / static_cast<float>(cnt);
                dst.l5OppPpg = static_cast<float>(sumOpp) / static_cast<float>(cnt);
            }
        }

        // Compact, high-contrast 720p-readable lines
        const char* confStr = (dst.conf == 0) ? "EAST" : ((dst.conf == 1) ? "WEST" : "");
        const int rkShow = (dst.seed > 0) ? dst.seed : dst.confRank;
        char stkBuf[12] = {};
        if (dst.winStreak > 0) std::snprintf(stkBuf, sizeof(stkBuf), "W%d", dst.winStreak);
        else if (dst.loseStreak > 0) std::snprintf(stkBuf, sizeof(stkBuf), "L%d", dst.loseStreak);

        if (rkShow > 0 && dst.winPct >= 0.0f) {
            const int pct3 = static_cast<int>(dst.winPct * 1000.0f + 0.5f);
            if (dst.l10W >= 0 && dst.l10L >= 0) {
                std::snprintf(dst.summaryLine, sizeof(dst.summaryLine), "#%d%s%s · .%03d · L10 %d-%d%s%s",
                              rkShow, confStr[0] ? " " : "", confStr, pct3, dst.l10W, dst.l10L,
                              stkBuf[0] ? " · " : "", stkBuf);
            } else {
                std::snprintf(dst.summaryLine, sizeof(dst.summaryLine), "#%d%s%s · .%03d%s%s",
                              rkShow, confStr[0] ? " " : "", confStr, pct3,
                              stkBuf[0] ? " · " : "", stkBuf);
            }
            std::snprintf(dst.compactTag, sizeof(dst.compactTag), "#%d%s%s", rkShow, stkBuf[0] ? " · " : "", stkBuf);
        }
    };

    fillTeam(out.away, away, home);
    fillTeam(out.home, home, away);

    if (g_assocFindNextGame && g_assocGamePlayoff) {
        const void* nextGm = g_assocFindNextGame(curDate, home);
        if (nextGm && g_assocGamePlayoff(nextGm)) {
            out.isPlayoff = true;
            if (g_assocPlayoffRound) out.playoffRound = g_assocPlayoffRound(nextGm);
            if (g_assocSeriesLen)    out.seriesLength = g_assocSeriesLen(nextGm);
            if (g_assocSeriesGameNo) out.seriesGameNum = g_assocSeriesGameNo(nextGm);
        }
    }

    const bool hasSeasonActivity =
        out.isPlayoff ||
        (g_assocIsPlayoffs && g_assocIsPlayoffs()) ||
        (out.away.l10W + out.away.l10L) > 0 ||
        (out.home.l10W + out.home.l10L) > 0 ||
        (out.away.l5W + out.away.l5L) > 0 ||
        (out.home.l5W + out.home.l5L) > 0 ||
        out.away.winStreak > 0 || out.away.loseStreak > 0 ||
        out.home.winStreak > 0 || out.home.loseStreak > 0;
    out.valid = hasSeasonActivity;

    if (out.valid) {
        if (out.isPlayoff) {
            const int aw = out.away.h2hWins, hw = out.home.h2hWins;
            const char* aAb = g_sb.away.abbrev[0] ? g_sb.away.abbrev : "AWY";
            const char* hAb = g_sb.home.abbrev[0] ? g_sb.home.abbrev : "HME";
            char leadBuf[32];
            if (aw > hw)      std::snprintf(leadBuf, sizeof(leadBuf), "%s LEADS %d-%d", aAb, aw, hw);
            else if (hw > aw) std::snprintf(leadBuf, sizeof(leadBuf), "%s LEADS %d-%d", hAb, hw, aw);
            else              std::snprintf(leadBuf, sizeof(leadBuf), "TIED %d-%d", aw, hw);

            const bool isWest = (out.home.conf == 1);
            const char* rStr = "PLAYOFFS";
            if      (out.playoffRound == 1) rStr = isWest ? "WQF" : "EQF";
            else if (out.playoffRound == 2) rStr = isWest ? "WSF" : "ESF";
            else if (out.playoffRound == 3) rStr = isWest ? "WCF" : "ECF";
            else if (out.playoffRound == 4) rStr = "NBA FINALS";
            if (out.seriesGameNum > 0)
                std::snprintf(out.footerBanner, sizeof(out.footerBanner), "%s · GM %d · %s", rStr, out.seriesGameNum, leadBuf);
            else
                std::snprintf(out.footerBanner, sizeof(out.footerBanner), "%s · %s", rStr, leadBuf);
        } else {
            const SbAssocTeam& h = out.home;
            const SbAssocTeam& a = out.away;
            const char* aConf = (a.conf == 0) ? "EAST" : ((a.conf == 1) ? "WEST" : "");
            const char* hConf = (h.conf == 0) ? "EAST" : ((h.conf == 1) ? "WEST" : "");
            const int aRk = (a.seed > 0) ? a.seed : a.confRank;
            const int hRk = (h.seed > 0) ? h.seed : h.confRank;
            if (aRk > 0 && hRk > 0) {
                std::snprintf(out.footerBanner, sizeof(out.footerBanner), "%s #%d%s%s  |  %s #%d%s%s",
                              g_sb.away.abbrev[0] ? g_sb.away.abbrev : "AWY", aRk, aConf[0] ? " · " : "", aConf,
                              g_sb.home.abbrev[0] ? g_sb.home.abbrev : "HME", hRk, hConf[0] ? " · " : "", hConf);
            } else if (h.summaryLine[0]) {
                std::snprintf(out.footerBanner, sizeof(out.footerBanner), "%s", h.summaryLine);
            }
        }
    }
    g_assoc = out;
}
using GetPeriodAndTime_t = void (*)(int*, float*);
static GetPeriodAndTime_t g_getPeriodAndTime = nullptr;
static double         g_sbLastClockTickAt = 0.0;
static double         g_sbLastShotEvtAt   = 0.0;
static double         g_sbLastFoulEvtAt   = -100.0;
static std::atomic<int> g_sbAwayFoulsAtom{0};
static std::atomic<int> g_sbHomeFoulsAtom{0};
static GetStarter_t   g_getStarter       = nullptr;
static GetStarter_t   g_getTeamPlayer    = nullptr;
static GetScore_t     g_getHomeScore     = nullptr;
static GetScore_t     g_origPregameGetMode = nullptr;
static GetScore_t     g_getAwayScore     = nullptr;

// Phase 4 Scorebug getters & hooks (verified from sb_syms.txt & hide_sb_syms.txt)
using GetShotClock_t    = float (*)();
using InBonus_t         = bool (*)(const void* teamData);
using TeamStatInt_t     = int (*)(int isHome, int period);
using SbVoidFn_t        = void (*)(void* self);
using SbUpdateFn_t      = void (*)(void* self, float dt);
using PauseInit_t       = void (*)(void* proc);
using PauseExitItem_t   = void (*)(void* proc, const void* item);
using SbFlyout_t        = void (*)(void* self, int panel, int text, float a, float b);
using SbViolReq_t       = void (*)(void* self, float a, float b, uint32_t c1, uint32_t c2, uint32_t c3);
using SbSetupFlyout_t   = void (*)(void* self, int panel, int text);
using ClockTick2_t      = void (*)(int a, int b);
using ShotClockTick_t   = void (*)(int sec);
using ShotClockReset_t  = void (*)(float sec);
using PerformSub_t      = void (*)(void* aiTeam, const void* p1, const void* p2);
using TimeoutCalled_t   = void (*)(void* aiTeam, int a, int b, int c, int d);
using VoidNoArg_t       = void (*)();
using ViolPlayer_t      = void (*)(void* aiPlayer);
using ViolTeam_t        = void (*)(void* aiTeam);
using HistSingleSub_t   = void (*)(const void* pOut, const void* pIn);
using RefTimeout_t      = void (*)(void* aiTeam, int type, int reason, bool b);

static GetShotClock_t    g_getShotClock        = nullptr;
static InBonus_t         g_inBonus             = nullptr;
using GetPlayerDataFromAi_t = const void* (*)(const void*);
using IsOnCourt_t = bool (*)(const void*);
static IsOnCourt_t g_isPlayerOnCourt = nullptr;
static GetStatInt_t          g_getPlayerFouls      = nullptr;
static GetPlayerDataFromAi_t g_defGetPlayerData    = nullptr;
static TeamStatInt_t         g_getTeamFouls        = nullptr;
static TeamStatInt_t         g_getTeamTO           = nullptr;

static SbVoidFn_t        g_origSbAutoShow      = nullptr;
static SbVoidFn_t        g_origSbShowInternal  = nullptr;
static SbVoidFn_t        g_origSbHideInternal  = nullptr;
static bool              g_sbVtablePatched     = false;

static PauseInit_t       g_origPauseMainInit   = nullptr;
static PauseInit_t       g_origPauseMainDeinit = nullptr;
static PauseInit_t       g_origPauseSlideInit  = nullptr;
static PauseExitItem_t   g_origPauseSlideExit  = nullptr;
static SbFlyout_t        g_origSbFlyoutReq     = nullptr;
static SbViolReq_t       g_origSbViolReq       = nullptr;
static SbSetupFlyout_t   g_origSbSetupFlyout   = nullptr;
static VoidNoArg_t       g_origSubOverlayShow  = nullptr;

static ClockTick2_t      g_origGameClockTick   = nullptr;
static ShotClockTick_t   g_origShotClockTick   = nullptr;
static ShotClockReset_t  g_origShotClockReset  = nullptr;
static PerformSub_t      g_origPerformSub      = nullptr;
static TimeoutCalled_t   g_origTimeoutCalled   = nullptr;
static VoidNoArg_t       g_origTimeoutEnd      = nullptr;
static VoidNoArg_t       g_origViolShotClock   = nullptr;
static VoidNoArg_t       g_origViolBackcourt   = nullptr;
static ViolPlayer_t      g_origViolThreeSec    = nullptr;
static ViolPlayer_t      g_origViolFiveSec     = nullptr;
static VoidNoArg_t       g_origViolEightSec    = nullptr;
static ViolPlayer_t      g_origViolDefInKey    = nullptr;
static ViolPlayer_t      g_origViolCloselyG    = nullptr;
static ViolPlayer_t      g_origViol5sBack      = nullptr;
static HistSingleSub_t   g_origHistSingleSub   = nullptr;
static ViolTeam_t        g_origEvtGShotClock   = nullptr;
static VoidNoArg_t       g_origEvtGBackcourt   = nullptr;
static ViolPlayer_t      g_origEvtGThreeSec    = nullptr;
static ViolPlayer_t      g_origEvtGFiveSec     = nullptr;
static VoidNoArg_t       g_origEvtGEightSec    = nullptr;
static ViolPlayer_t      g_origEvtGDefInKey    = nullptr;
static ViolTeam_t        g_origEvtGTimeout     = nullptr;
static VoidNoArg_t       g_origEvtGTimeoutEnd  = nullptr;
static RefTimeout_t      g_origRefTimeout      = nullptr;

using FoulTwoP_t         = void (*)(void*, void*);
using FoulTwoPBool_t     = void (*)(void*, void*, int);
using StateVoid_t        = void (*)(void*);
using StateExit_t        = void (*)(void*, int);

static FoulTwoPBool_t    g_origEvtGShootFoul   = nullptr;
static FoulTwoPBool_t    g_origEvtGBlockFoul   = nullptr;
static FoulTwoP_t        g_origEvtGChargeFoul  = nullptr;
static FoulTwoP_t        g_origEvtGCharge      = nullptr;
static FoulTwoP_t        g_origEvtGReachFoul   = nullptr;
static FoulTwoP_t        g_origEvtGLooseFoul   = nullptr;
static FoulTwoP_t        g_origEvtGOverBack    = nullptr;
static FoulTwoPBool_t    g_origEvtGIntentFoul  = nullptr;
static ViolPlayer_t      g_origEvtGTechFoul    = nullptr;
static FoulTwoP_t        g_origEvtDefOffball   = nullptr;
static ViolPlayer_t      g_origEvtGTravel      = nullptr;
static ViolPlayer_t      g_origEvtDblDribble   = nullptr;
static ViolPlayer_t      g_origEvtGGoaltend    = nullptr;
static ViolPlayer_t      g_origEvtGKickBall    = nullptr;
using EvtGBallOob_t        = void (*)(bool, int);
using EvtBallOob_t         = void (*)(void*, bool, int);
using EvtHandlerOob_t      = void (*)(void*, uint32_t);
using QtrOverlayName_t     = const char* (*)(void*);

static EvtGBallOob_t     g_origEvtGBallOob     = nullptr;
static EvtBallOob_t      g_origEvtBallOob      = nullptr;
static EvtHandlerOob_t   g_origEvtHandlerOob   = nullptr;
static QuarterStart_t    g_origEvtGQuarterStart = nullptr;
static QtrOverlayName_t  g_origQtrReturnOvl    = nullptr;
static bool              g_tipOffShownForGame  = false;
static bool              g_tipOffPending       = false;
static bool              g_tipOffDismiss       = false;
static int               g_lastQtrStartFired   = -1;
static double            g_lastQtrStartAt      = 0.0;

static StateVoid_t       g_origQtrStartEnter   = nullptr;
static StateExit_t       g_origQtrStartExit    = nullptr;
static StateVoid_t       g_origQtrSubEnter     = nullptr;
static StateExit_t       g_origQtrSubExit      = nullptr;
static bool              g_qtrVtablePatched    = false;

static bool g_imguiInitialized = false;
static volatile bool g_hookedEgl    = false;
static volatile bool g_hookedWipe   = false;
static volatile bool g_foundScorer  = false;
static volatile bool g_foundStats   = false;
static volatile bool g_foundTeam    = false;
static volatile int  g_wipeCalls    = 0;
static volatile int  g_eglFrames    = 0;
static volatile double g_lastWipeAt = -1.0;

// Cached live player snapshot for the current wipe burst
struct LiveScorerData {
    char  firstName[32];
    char  lastName[32];
    char  teamName[48];
    char  posNum[24];
    char     portraitKey[64];
    char     logoKey[48];
    uint16_t portraitId;
    int   pts;
    int   reb;
    int   ast;
    ImU32 primaryColor;
    ImU32 secondaryColor;
    bool  valid;
};

// Edge-detection state to split continuous per-frame Wipe_Draw calls into clean Intro & Outro bursts
static pthread_mutex_t g_wipeMutex = PTHREAD_MUTEX_INITIALIZER;
static bool           g_pendingTrigger    = false;
static int            g_pendingMode       = WIPE_MODE_INTRO_AND_CARD;
static LiveScorerData g_pendingData       = {};
static bool              g_eqPending      = false;
static bool              g_eqDismiss      = false;
static QuarterReportData g_eqPendingData  = {};
static bool              g_htPending      = false;
static bool              g_htDoneForGame  = false;
static bool              g_htMenuStarted  = false;
static int               g_htAwayFga      = 0;
static int               g_htHomeFga      = 0;
static bool              g_htCachedValid  = false;
static QuarterReportData g_htCachedData   = {};
static bool              g_htDelayArmed   = false;
static bool              g_htOutroPending = false;
static double            g_htDelayUntil   = 0.0;
static bool              g_eqWaitForWipe  = false;
static bool              g_htDismiss      = false;
static QuarterReportData g_htPendingData  = {};
static double            g_lastHtAt       = -100.0;
static double            g_lastEqAt       = -100.0;
static int               g_qAway[4]       = {};
static int               g_qHome[4]       = {};
static bool              g_qFilled[4]     = {};
static int               g_prevAwayScore  = 0;
static int               g_prevHomeScore  = 0;

// Phase 4 Scorebug pending event state (guarded by g_wipeMutex)
static bool         g_sbPendingInGame  = false;
static bool         g_sbInGameSet      = false;
static bool         g_sbPendingPaused  = false;
static bool         g_sbPausedSet      = false;
static bool         g_sbQtrBreakSet    = false;
static bool         g_sbPendingQtrBrk  = false;
static int          g_sbPendingQtr     = 1;
static int          g_sbPendingClock   = -1;
static int          g_sbPendingShot    = -1;
static std::atomic<bool> g_deadBallFlag{false};
struct PendingSbSubEvt {
    bool         isAway = true;
    SbPlayerSlot inP    = {};
    SbPlayerSlot outP   = {};
};
static PendingSbSubEvt g_sbSubQueue[4]  = {};
static int             g_sbSubQueueCnt  = 0;
static bool         g_sbPillPending    = false;
static SbPillMode   g_sbPendingPillMode = SB_PILL_NONE;
static char         g_sbPendingPillTxt[64] = "";
static double       g_sbPendingPillDur = 3.0;
// Phase 3: Top-right Foul / Violation toast (guarded by g_wipeMutex)
static bool         g_sbToastPending    = false;
static bool         g_sbToastDismiss    = false;
static bool         g_sbToastIsFoul     = false;
static bool         g_sbToastInBonus    = false;
static char         g_sbToastLabel[48]  = "";
static char         g_sbToastBadge[12]  = "PF";
static double       g_sbToastDur        = 3.2;
static int          g_sbToastPF         = -1;
static int          g_sbToastTF         = -1;
static int          g_sbToastSide       = 0; // 0=infer from color, 1=away(left), 2=home(right)
static ImU32        g_sbToastTeamCol    = IM_COL32(0, 119, 192, 255);
static SbPlayerSlot g_sbToastPlayer     = {};
static bool         g_sbTimeoutDismiss = false;
static bool         g_sbResetScores    = false;
static int          g_sbPrevAwayScore  = -1;
// Broadcast insight trackers (pure score + clock math, reset on new game)
static int          g_insRunSide       = 0;     // 1=away, 2=home
static int          g_insRunPts        = 0;
static int          g_insLastRunFire   = 0;
static int          g_insAwayLastClk   = -1;    // clock sec of last away score
static int          g_insHomeLastClk   = -1;    // clock sec of last home score
static int          g_insAwayLastQtr   = 0;
static int          g_insHomeLastQtr   = 0;
static int          g_insLeadSide      = 0;     // 0=tie, 1=away, 2=home
static int          g_insLeadChanges   = 0;
static int          g_insMaxAwayLead   = 0;
static int          g_insMaxHomeLead   = 0;
static int          g_insLastKind      = -1;
static double       g_insLastAt        = -100.0;
static double       g_insLastAwayDrt   = -100.0;
static double       g_insLastHomeDrt   = -100.0;
static int          g_insBasketsSince  = 0;
static double       g_insNextAutoAt    = 0.0;
// QUARTER_RETURN_STATE vtable originals
static void (*g_origQtrRetEnter)(void*) = nullptr;
static void (*g_origQtrRetExit)(void*, int) = nullptr;
static int          g_sbPrevHomeScore  = -1;
static int          g_sbPendAwayScore  = -1;
static double       g_sbPendAwayAt     = 0.0;
static int          g_sbPendHomeScore  = -1;
static double       g_sbPendHomeAt     = 0.0;
static double       g_sbLastScoreAt    = -100.0;
static double       g_sbLastShotClkAt  = -100.0;
static double       g_sbLastRefreshAt  = -100.0;
static double         g_lastWipeCallSec   = -100.0;
static double         g_lastIntroStartSec = -100.0;

// Guarded by g_wipeMutex
static bool       g_titlePending  = false;
static bool       g_titleDismiss  = false;
static bool       g_lineupPending = false;
static bool       g_lineupDismiss = false;
static LineupData g_lineupData    = {};
static double     g_lineupAt      = -100.0;
static bool       g_lineupEarly   = false; // started by the stock lineup scene, waiting for tip-off
static bool       g_titleShownForGame  = false;
static bool       g_lineupShownForGame = false;
static const char* g_lineupSource = "-";   // shown in the debug bar

static char g_dbgScorer[128] = "NONE";
static int  g_teamIdx = -1; // matched team slot for the debug bar, -1 = miss

static double MonotonicNowSec() {
    struct timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<double>(ts.tv_sec) + static_cast<double>(ts.tv_nsec) * 1e-9;
}

static bool IsPlausiblePtr(const void* p) {
    uintptr_t a = reinterpret_cast<uintptr_t>(p);
    return a >= 0x10000000ULL && a < 0x0000800000000000ULL && (a & 0x1) == 0;
}

static bool IsMapped(const void* p, size_t n);

// Safely reads a UTF-16LE string pointer into uppercase ASCII buffer
static bool SafeReadUtf16Upper(const void* rawPtr, char* out, size_t outCap) {
    if (!IsPlausiblePtr(rawPtr) || outCap < 2 || !IsMapped(rawPtr, 4)) return false;
    const uint16_t* u16 = reinterpret_cast<const uint16_t*>(rawPtr);
    size_t n = 0;
    for (size_t i = 0; i < outCap - 1; ++i) {
        uint16_t ch = u16[i];
        if (ch == 0) break;
        if (ch < 32 || ch > 126) return false;
        out[n++] = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    if (n < 2) return false;
    out[n] = '\0';
    return true;
}

// Builds lowercase filename key with underscores: e.g. "DARIUS" + "ACUFF JR." -> "darius_acuff_jr"
static void MakeCleanKey(const char* a, const char* b, char* out, size_t outCap) {
    size_t n = 0;
    auto pushSep = [&]() {
        if (n > 0 && out[n - 1] != '_' && n + 1 < outCap) out[n++] = '_';
    };
    auto pushClean = [&](const char* s) {
        for (; s && *s && n + 1 < outCap; ++s) {
            unsigned char c = static_cast<unsigned char>(*s);
            if (std::isalnum(c)) out[n++] = static_cast<char>(std::tolower(c));
            else if (c == ' ' || c == '-' || c == '_') pushSep();
        }
    };
    pushClean(a);
    if (b && b[0]) { pushSep(); pushClean(b); }
    while (n > 0 && out[n - 1] == '_') --n;
    out[n] = '\0';
}

static const char* PositionLabel(uint64_t posCode) {
    switch (posCode & 0x7u) {
        case 0: return "PG";
        case 1: return "SG";
        case 2: return "SF";
        case 3: return "PF";
        case 4: return "C";
        default: return "G";
    }
}

// True if the pages holding [p, p+n) are mapped (guards out-of-range team slots)
static bool IsMapped(const void* p, size_t n) {
    const uintptr_t page = static_cast<uintptr_t>(sysconf(_SC_PAGESIZE));
    const uintptr_t start = reinterpret_cast<uintptr_t>(p) & ~(page - 1);
    return msync(reinterpret_cast<void*>(start), reinterpret_cast<uintptr_t>(p) + n - start, MS_ASYNC) == 0;
}

// Matches scorer PLAYERDATA*: checks active Away/Home teams FIRST to avoid roster collisions (e.g. PODZIEMSKI->SUNS), then 0..127
static const void* FindTeamForPlayer(const void* pd) {
    g_teamIdx = -1;
    if (!IsPlausiblePtr(pd)) return nullptr;
    const uint8_t* pb = reinterpret_cast<const uint8_t*>(pd);
    const uint16_t scorerUid = *reinterpret_cast<const uint16_t*>(pb + 0x192);
    char fn[32] = "", ln[32] = "";
    const bool hasName = SafeReadUtf16Upper(*reinterpret_cast<const void* const*>(pb + 0x08), fn, sizeof(fn)) &&
                         SafeReadUtf16Upper(*reinterpret_cast<const void* const*>(pb + 0x00), ln, sizeof(ln));

    auto matchInTeam = [&](const void* team, bool& outUid, bool& outName) -> bool {
        outUid = false;
        outName = false;
        if (!IsPlausiblePtr(team) || !IsMapped(team, 0xe2)) return false;
        const uint8_t* tb = reinterpret_cast<const uint8_t*>(team);
        const uint8_t count = tb[0xe1];
        if (count == 0 || count > 20) return false;
        const void* const* roster = reinterpret_cast<const void* const*>(tb);
        for (int i = 0; i < static_cast<int>(count); ++i) {
            const void* rp = roster[i];
            if (rp == pd) return true;
            if (!IsPlausiblePtr(rp) || !IsMapped(rp, 0x194)) continue;
            const uint8_t* rb = reinterpret_cast<const uint8_t*>(rp);
            if (scorerUid != 0 && *reinterpret_cast<const uint16_t*>(rb + 0x192) == scorerUid) outUid = true;
            char rfn[32] = "", rln[32] = "";
            if (hasName &&
                SafeReadUtf16Upper(*reinterpret_cast<const void* const*>(rb + 0x08), rfn, sizeof(rfn)) &&
                SafeReadUtf16Upper(*reinterpret_cast<const void* const*>(rb + 0x00), rln, sizeof(rln)) &&
                std::strcmp(fn, rfn) == 0 && std::strcmp(ln, rln) == 0) {
                outName = true;
            }
        }
        return false;
    };

    // Pass 1: active Away/Home teams (prevents wrong-team wipe matches)
    const void* activeTeams[2] = {
        g_getAwayTeam ? g_getAwayTeam() : nullptr,
        g_getHomeTeam ? g_getHomeTeam() : nullptr
    };
    const void* activeUid = nullptr;
    const void* activeName = nullptr;
    for (int k = 0; k < 2; ++k) {
        if (!activeTeams[k]) continue;
        bool u = false, n = false;
        if (matchInTeam(activeTeams[k], u, n)) return activeTeams[k];
        if (u && !activeUid) activeUid = activeTeams[k];
        if (n && !activeName) activeName = activeTeams[k];
    }
    if (activeUid) return activeUid;
    if (activeName) return activeName;

    // Pass 2: fallback scan across all teams 0..127
    if (!g_getTeamByIndex) return nullptr;
    const void* uidTeam  = nullptr;
    const void* nameTeam = nullptr;
    int uidIdx = -1, nameIdx = -1;
    for (int tIdx = 0; tIdx < 128; ++tIdx) {
        const void* team = g_getTeamByIndex(tIdx);
        bool u = false, n = false;
        if (matchInTeam(team, u, n)) { g_teamIdx = tIdx; return team; }
        if (u && !uidTeam) { uidTeam = team; uidIdx = tIdx; }
        if (n && !nameTeam) { nameTeam = team; nameIdx = tIdx; }
    }
    g_teamIdx = uidTeam ? uidIdx : nameIdx;
    return uidTeam ? uidTeam : nameTeam;
}

struct NbaTeamColors {
    const char* key;
    ImU32 primary;
    ImU32 secondary;
};

static const NbaTeamColors kNbaColors[] = {
    { "warriors",     IM_COL32(29,  66, 138, 255), IM_COL32(255, 199,  44, 255) },
    { "gs",           IM_COL32(29,  66, 138, 255), IM_COL32(255, 199,  44, 255) },
    { "lakers",       IM_COL32(85,  37, 131, 255), IM_COL32(253, 185,  39, 255) },
    { "lal",          IM_COL32(85,  37, 131, 255), IM_COL32(253, 185,  39, 255) },
    { "celtics",      IM_COL32(0,  122,  51, 255), IM_COL32(186, 150,  83, 255) },
    { "bos",          IM_COL32(0,  122,  51, 255), IM_COL32(186, 150,  83, 255) },
    { "bulls",        IM_COL32(206, 17,  65, 255), IM_COL32(255, 255, 255, 255) },
    { "chi",          IM_COL32(206, 17,  65, 255), IM_COL32(255, 255, 255, 255) },
    { "heat",         IM_COL32(152,  0,  46, 255), IM_COL32(249, 160,  27, 255) },
    { "mia",          IM_COL32(152,  0,  46, 255), IM_COL32(249, 160,  27, 255) },
    { "bucks",        IM_COL32(0,   71,  27, 255), IM_COL32(240, 235, 210, 255) },
    { "mil",          IM_COL32(0,   71,  27, 255), IM_COL32(240, 235, 210, 255) },
    { "suns",         IM_COL32(29,  17,  96, 255), IM_COL32(229,  95,  32, 255) },
    { "phx",          IM_COL32(29,  17,  96, 255), IM_COL32(229,  95,  32, 255) },
    { "nuggets",      IM_COL32(13,  34,  64, 255), IM_COL32(254, 197,  36, 255) },
    { "den",          IM_COL32(13,  34,  64, 255), IM_COL32(254, 197,  36, 255) },
    { "mavericks",    IM_COL32(0,   83, 188, 255), IM_COL32(184, 196, 202, 255) },
    { "dal",          IM_COL32(0,   83, 188, 255), IM_COL32(184, 196, 202, 255) },
    { "timberwolves", IM_COL32(12,  35,  64, 255), IM_COL32(120, 190,  32, 255) },
    { "min",          IM_COL32(12,  35,  64, 255), IM_COL32(120, 190,  32, 255) },
    { "kings",        IM_COL32(91,  43, 130, 255), IM_COL32(190, 196, 200, 255) },
    { "sac",          IM_COL32(91,  43, 130, 255), IM_COL32(190, 196, 200, 255) },
    { "raptors",      IM_COL32(206, 17,  65, 255), IM_COL32(180, 151,  90, 255) },
    { "tor",          IM_COL32(206, 17,  65, 255), IM_COL32(180, 151,  90, 255) },
    { "knicks",       IM_COL32(0,  107, 182, 255), IM_COL32(245, 132,  38, 255) },
    { "ny",           IM_COL32(0,  107, 182, 255), IM_COL32(245, 132,  38, 255) },
    { "sixers",       IM_COL32(0,  107, 182, 255), IM_COL32(237,  23,  76, 255) },
    { "76ers",        IM_COL32(0,  107, 182, 255), IM_COL32(237,  23,  76, 255) },
    { "phi",          IM_COL32(0,  107, 182, 255), IM_COL32(237,  23,  76, 255) },
    { "cavaliers",    IM_COL32(134,  0,  56, 255), IM_COL32(253, 187,  48, 255) },
    { "cle",          IM_COL32(134,  0,  56, 255), IM_COL32(253, 187,  48, 255) },
    { "clippers",     IM_COL32(29,  66, 138, 255), IM_COL32(200,  16,  46, 255) },
    { "lac",          IM_COL32(29,  66, 138, 255), IM_COL32(200,  16,  46, 255) },
    { "thunder",      IM_COL32(0,  125, 195, 255), IM_COL32(239,  59,  36, 255) },
    { "okc",          IM_COL32(0,  125, 195, 255), IM_COL32(239,  59,  36, 255) },
    { "rockets",      IM_COL32(206, 17,  65, 255), IM_COL32(196, 206, 211, 255) },
    { "hou",          IM_COL32(206, 17,  65, 255), IM_COL32(196, 206, 211, 255) },
    { "spurs",        IM_COL32(45,  50,  56, 255), IM_COL32(196, 206, 212, 255) },
    { "sa",           IM_COL32(45,  50,  56, 255), IM_COL32(196, 206, 212, 255) },
    { "grizzlies",    IM_COL32(93, 118, 169, 255), IM_COL32(245, 177,  18, 255) },
    { "mem",          IM_COL32(93, 118, 169, 255), IM_COL32(245, 177,  18, 255) },
    { "hawks",        IM_COL32(200, 16,  46, 255), IM_COL32(253, 185,  39, 255) },
    { "atl",          IM_COL32(200, 16,  46, 255), IM_COL32(253, 185,  39, 255) },
    { "pacers",       IM_COL32(0,   45,  98, 255), IM_COL32(253, 187,  48, 255) },
    { "ind",          IM_COL32(0,   45,  98, 255), IM_COL32(253, 187,  48, 255) },
    { "magic",        IM_COL32(0,  125, 197, 255), IM_COL32(196, 206, 211, 255) },
    { "orl",          IM_COL32(0,  125, 197, 255), IM_COL32(196, 206, 211, 255) },
    { "pistons",      IM_COL32(29,  66, 138, 255), IM_COL32(200,  16,  46, 255) },
    { "det",          IM_COL32(29,  66, 138, 255), IM_COL32(200,  16,  46, 255) },
    { "hornets",      IM_COL32(29,  17,  96, 255), IM_COL32(0,  120, 140, 255) },
    { "cha",          IM_COL32(29,  17,  96, 255), IM_COL32(0,  120, 140, 255) },
    { "pelicans",     IM_COL32(0,   22,  65, 255), IM_COL32(180, 151,  90, 255) },
    { "no",           IM_COL32(0,   22,  65, 255), IM_COL32(180, 151,  90, 255) },
    { "blazers",      IM_COL32(224, 58,  62, 255), IM_COL32(255, 255, 255, 255) },
    { "por",          IM_COL32(224, 58,  62, 255), IM_COL32(255, 255, 255, 255) },
    { "jazz",         IM_COL32(0,   43,  92, 255), IM_COL32(249, 160,  27, 255) },
    { "utah",         IM_COL32(0,   43,  92, 255), IM_COL32(249, 160,  27, 255) },
    { "wizards",      IM_COL32(0,   43,  92, 255), IM_COL32(227,  24,  55, 255) },
    { "wsh",          IM_COL32(0,   43,  92, 255), IM_COL32(227,  24,  55, 255) },
    { "nets",         IM_COL32(38,  42,  48, 255), IM_COL32(255, 255, 255, 255) },
    { "bkn",          IM_COL32(38,  42,  48, 255), IM_COL32(255, 255, 255, 255) }
};

struct NbaNick { const char* text; const char* key; };
static const NbaNick kNicks[] = {
    {"76ERS","76ers"}, {"SIXERS","76ers"}, {"BUCKS","bucks"}, {"BULLS","bulls"}, {"CAVALIERS","cavaliers"}, {"CAVS","cavaliers"},
    {"CELTICS","celtics"}, {"CLIPPERS","clippers"}, {"GRIZZLIES","grizzlies"}, {"HAWKS","hawks"}, {"HEAT","heat"},
    {"HORNETS","hornets"}, {"JAZZ","jazz"}, {"KINGS","kings"}, {"KNICKS","knicks"}, {"LAKERS","lakers"}, {"MAGIC","magic"},
    {"MAVERICKS","mavericks"}, {"MAVS","mavericks"}, {"NETS","nets"}, {"NUGGETS","nuggets"}, {"PACERS","pacers"},
    {"PELICANS","pelicans"}, {"PISTONS","pistons"}, {"RAPTORS","raptors"}, {"ROCKETS","rockets"}, {"SPURS","spurs"},
    {"SUNS","suns"}, {"THUNDER","thunder"}, {"TIMBERWOLVES","timberwolves"}, {"WOLVES","timberwolves"},
    {"TRAIL BLAZERS","blazers"}, {"BLAZERS","blazers"}, {"WARRIORS","warriors"}, {"WIZARDS","wizards"}
};

// Matches "WARRIORS" or "GOLDEN STATE WARRIORS"
static const NbaNick* MatchNick(const char* s) {
    const size_t n = std::strlen(s);
    for (const auto& nick : kNicks) {
        const size_t k = std::strlen(nick.text);
        if (n >= k && std::strcmp(s + n - k, nick.text) == 0 && (n == k || s[n - k - 1] == ' ')) return &nick;
    }
    return nullptr;
}

// Same logic as TeamData_GetShortTeamName / GetTeamName: a text ID at idOff, else a UTF-16 pointer at ptrOff
static bool ReadTeamName(const uint8_t* tb, size_t idOff, size_t ptrOff, char* out, size_t cap) {
    const uint32_t id = *reinterpret_cast<const uint32_t*>(tb + idOff);
    if (id == 0) return SafeReadUtf16Upper(*reinterpret_cast<const void* const*>(tb + ptrOff), out, cap);
    if (!g_vcLocalize || !g_localizeGet) return false;
    void* loc = g_vcLocalize();
    return loc && SafeReadUtf16Upper(g_localizeGet(loc, id | 1u), out, cap);
}

static void FillTeamInfo(const void* pd, LiveScorerData& out) {
    std::strncpy(out.teamName, "NBA 2K27", sizeof(out.teamName) - 1);
    std::strncpy(out.logoKey,  "nba",      sizeof(out.logoKey)  - 1);
    out.primaryColor   = IM_COL32(29, 66, 138, 255);
    out.secondaryColor = IM_COL32(255, 255, 255, 255);

    const void* team = FindTeamForPlayer(pd);
    if (!IsPlausiblePtr(team)) return;
    const uint8_t* tb = reinterpret_cast<const uint8_t*>(team);
    char shortName[48] = "", fullName[48] = "";
    const bool hasShort = ReadTeamName(tb, 0xc4, 0xa8, shortName, sizeof(shortName));
    const bool hasFull  = ReadTeamName(tb, 0xc0, 0xa0, fullName, sizeof(fullName));
    LOGI("team names: short='%s' full='%s'", shortName, fullName);

    const NbaNick* nick = hasShort ? MatchNick(shortName) : nullptr;
    if (!nick && hasFull) nick = MatchNick(fullName);
    if (!nick) {
        // Custom or non-NBA team: show the game's name, keep default colors
        if (hasShort || hasFull) {
            const char* name = hasShort ? shortName : fullName;
            std::snprintf(out.teamName, sizeof(out.teamName), "%s", name);
            MakeCleanKey(name, nullptr, out.logoKey, sizeof(out.logoKey));
        }
        return;
    }

    // "WOLVES"/"CAVS" style aliases display and load as the full nickname
    size_t i = 0;
    for (; nick->key[i] && i + 1 < sizeof(out.teamName); ++i)
        out.teamName[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(nick->key[i])));
    out.teamName[i] = '\0';
    std::snprintf(out.logoKey, sizeof(out.logoKey), "%s", nick->key);

    for (const auto& entry : kNbaColors) {
        if (std::strcmp(out.logoKey, entry.key) == 0) {
            out.primaryColor   = entry.primary;
            out.secondaryColor = entry.secondary;
            return;
        }
    }
}

static bool ReadPlayerDataSnapshot(const void* pd, LiveScorerData& out) {
    if (!IsPlausiblePtr(pd) || !IsMapped(pd, 0x194)) return false;

    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(pd);
    const void* lastPtr  = *reinterpret_cast<const void* const*>(bytes + 0x00);
    const void* firstPtr = *reinterpret_cast<const void* const*>(bytes + 0x08);

    char fn[32] = "";
    char ln[32] = "";
    // Confirmed from name4_hex.txt: [pd+0x14] = first-name CRC, [pd+0x10] = last-name CRC
    const uint32_t lastCrc  = *reinterpret_cast<const uint32_t*>(bytes + 0x10);
    const uint32_t firstCrc = *reinterpret_cast<const uint32_t*>(bytes + 0x14);
    void* loc = g_vcLocalize ? g_vcLocalize() : nullptr;

    bool okF = false;
    if (loc && g_localizeGet && firstCrc != 0) okF = SafeReadUtf16Upper(g_localizeGet(loc, firstCrc), fn, sizeof(fn));
    if (!okF && loc && g_localizeGet && firstCrc != 0) okF = SafeReadUtf16Upper(g_localizeGet(loc, firstCrc | 1u), fn, sizeof(fn));
    if (!okF && g_getFirstName) okF = SafeReadUtf16Upper(g_getFirstName(pd), fn, sizeof(fn));
    if (!okF) okF = SafeReadUtf16Upper(firstPtr, fn, sizeof(fn));

    bool okL = false;
    if (loc && g_localizeGet && lastCrc != 0) okL = SafeReadUtf16Upper(g_localizeGet(loc, lastCrc), ln, sizeof(ln));
    if (!okL && loc && g_localizeGet && lastCrc != 0) okL = SafeReadUtf16Upper(g_localizeGet(loc, lastCrc | 1u), ln, sizeof(ln));
    if (!okL && g_getLastName) okL = SafeReadUtf16Upper(g_getLastName(pd), ln, sizeof(ln));
    if (!okL) okL = SafeReadUtf16Upper(lastPtr, ln, sizeof(ln));
    if (!okF && !okL) return false;

    std::strncpy(out.firstName, okF ? fn : "", sizeof(out.firstName) - 1);
    std::strncpy(out.lastName,  okL ? ln : "", sizeof(out.lastName)  - 1);

    int jersey = 0;
    if (g_getJersey) {
        jersey = g_getJersey(pd);
        if (jersey < 0 || jersey > 99) jersey = 0;
    } else {
        uint64_t raw2c = 0;
        std::memcpy(&raw2c, bytes + 0x2c, sizeof(raw2c));
        jersey = static_cast<int>((raw2c >> 45) & 0x7Fu);
    }

    uint64_t raw58 = *reinterpret_cast<const uint64_t*>(bytes + 0x58);
    const char* pos = PositionLabel((raw58 >> 8) & 0x7u);
    std::snprintf(out.posNum, sizeof(out.posNum), "%s | #%d", pos, jersey);

    out.pts = g_getPts ? g_getPts(pd) : 0;
    out.reb = g_getReb ? g_getReb(pd) : 0;
    out.ast = g_getAst ? g_getAst(pd) : 0;
    if (out.pts < 0 || out.pts > 200) out.pts = 0;
    if (out.reb < 0 || out.reb > 100) out.reb = 0;
    if (out.ast < 0 || out.ast > 100) out.ast = 0;

    out.portraitId = *reinterpret_cast<const uint16_t*>(bytes + 0x2c);
    MakeCleanKey(out.firstName, out.lastName, out.portraitKey, sizeof(out.portraitKey));
    FillTeamInfo(pd, out);
    out.valid = true;
    return true;
}

static LiveScorerData CaptureLastScorer() {
    LiveScorerData data{};
    std::strncpy(data.firstName,   "PLAYER",           sizeof(data.firstName)   - 1);
    std::strncpy(data.lastName,    "HIGHLIGHT",        sizeof(data.lastName)    - 1);
    std::strncpy(data.teamName,    "NBA 2K27",         sizeof(data.teamName)    - 1);
    std::strncpy(data.posNum,      "POS | #0",         sizeof(data.posNum)      - 1);
    std::strncpy(data.portraitKey, "default",          sizeof(data.portraitKey) - 1);
    std::strncpy(data.logoKey,     "nba",              sizeof(data.logoKey)     - 1);
    data.primaryColor   = IM_COL32(29, 66, 138, 255);
    data.secondaryColor = IM_COL32(255, 199, 44, 255);

    if (!g_getLastScorer) return data;
    void* scorer = g_getLastScorer();
    if (!IsPlausiblePtr(scorer)) {
        std::snprintf(g_dbgScorer, sizeof(g_dbgScorer), "NULL");
        return data;
    }

    if (ReadPlayerDataSnapshot(scorer, data)) {
        std::snprintf(g_dbgScorer, sizeof(g_dbgScorer), "%s %s | %s (%s) %d/%d/%d",
                      data.firstName, data.lastName, data.teamName, data.logoKey,
                      data.pts, data.reb, data.ast);
        return data;
    }

    std::snprintf(g_dbgScorer, sizeof(g_dbgScorer), "RAW=%p (no match)", scorer);
    return data;
}

static bool ReadLineupTeam(const void* team, LineupTeam& out) {
    if (!IsPlausiblePtr(team) || !IsMapped(team, 0xe2)) return false;
    for (int i = 0; i < 5; ++i) {
        const void* pd = g_getStarter(team, i);
        LiveScorerData p{};
        if (!IsPlausiblePtr(pd) || !IsMapped(pd, 0x194) || !ReadPlayerDataSnapshot(pd, p)) return false;
        LineupPlayer& q = out.players[i];
        std::snprintf(q.firstName,   sizeof(q.firstName),   "%s", p.firstName);
        std::snprintf(q.lastName,    sizeof(q.lastName),    "%s", p.lastName);
        std::snprintf(q.posNum,      sizeof(q.posNum),      "%s", p.posNum);
        std::snprintf(q.portraitKey, sizeof(q.portraitKey), "%s", p.portraitKey);
        q.portraitId = p.portraitId;
        q.ovr = g_getPlayerOvr ? std::clamp(g_getPlayerOvr(pd), 0, 99) : 0;
        if (i == 0) {
            std::snprintf(out.teamName, sizeof(out.teamName), "%s", p.teamName);
            std::snprintf(out.logoKey,  sizeof(out.logoKey),  "%s", p.logoKey);
            out.primary   = p.primaryColor;
            out.secondary = p.secondaryColor;
        }
    }
    return true;
}

// Both tip-off events land here. Once per tip-off: score must be 0-0 (skips overtime) and 60 s since the last one.
static void TriggerLineup(const char* event, bool early) {
    const double t = MonotonicNowSec();
    LOGI("lineup event: %s (early=%d)", event, early ? 1 : 0);
    if (!g_getHomeTeam || !g_getAwayTeam || !g_getStarter || !g_getHomeScore || !g_getAwayScore) return;
    if (g_getHomeScore() != 0 || g_getAwayScore() != 0) return;

    pthread_mutex_lock(&g_wipeMutex);
    if (t - g_lineupAt > 120.0) {
        g_titleShownForGame  = false;
        g_lineupShownForGame = false;
        g_tipOffShownForGame = false;
        g_lineupEarly        = false;
    }
    const bool alreadyShown = g_lineupShownForGame || (early && g_titleShownForGame);
    pthread_mutex_unlock(&g_wipeMutex);
    if (alreadyShown) return;

    LineupData data{};
    const bool away = ReadLineupTeam(g_getAwayTeam(), data.away);
    const bool home = ReadLineupTeam(g_getHomeTeam(), data.home);
    LOGI("lineup read: away=%d '%s' home=%d '%s'", away ? 1 : 0, data.away.teamName, home ? 1 : 0, data.home.teamName);
    if (!away || !home) return;

    pthread_mutex_lock(&g_wipeMutex);
    g_lineupData      = data;
    g_sbInGameSet     = true;
    g_sbPendingInGame = false;
    if (early) {
        // v27.22 flow: fire VS Title Card immediately (crowd-ready check + short cap in swap loop)
        g_titleShownForGame  = true;
        g_titlePending       = true;
        g_titleDismiss       = false;
        g_titleBarDelayUntil = t + 1.2; // safety cap only; fires earlier once Crowd_IsInitialized() is true
        g_tipOffDismiss      = false;
        g_lineupDismiss      = false;
    } else {
        // Late lineup event: start VS Title Card if nothing has played yet; otherwise let the chain advance
        if (!g_titleShownForGame && !g_tipoff.active && !g_title.active && !g_lineup.active) {
            g_titleShownForGame  = true;
            g_titlePending       = true;
            g_titleDismiss       = false;
            g_titleBarDelayUntil = t + 0.5;
        }
        if (!g_lineupShownForGame) {
            g_lineupPending = true;
            g_lineupDismiss = false;
        }
    }
    g_lineupAt     = t;
    g_lineupEarly  = early;
    g_lineupSource = event;
    pthread_mutex_unlock(&g_wipeMutex);
}

static int hooked_PregameGetMode() {
    if (kHideDefaultLineup) {
        TriggerLineup("PregameGetMode", true);
        return 0;
    }
    return g_origPregameGetMode ? g_origPregameGetMode() : 0;
}

static uintptr_t hooked_LineupInit() {
    const uintptr_t r = g_origLineupInit ? g_origLineupInit() : 0;
    TriggerLineup("LineupInit", true);
    return r;
}

static uintptr_t hooked_LineupPlayer(int index) {
    TriggerLineup("LineupPlayer", true);
    return g_origLineupPlayer ? g_origLineupPlayer(index) : 0;
}

static uintptr_t hooked_HuddleBreak() {
    TriggerLineup("HuddleBreakToTipoff", false);
    return g_origHuddleBreak ? g_origHuddleBreak() : 0;
}

static uintptr_t hooked_JumpBall() {
    TriggerLineup("JumpBallStart", false);
    return g_origJumpBall ? g_origJumpBall() : 0;
}


static bool ReadTeamBoxScore(const void* team, int score, ReportTeamStats& out) {
    out = {};
    out.score = score;
    if (!IsPlausiblePtr(team) || !IsMapped(team, 0xe2)) return false;

    const void* seen[16] = {};
    int seenN = 0;
    auto visitPlayer = [&](const void* pd) {
        if (!IsPlausiblePtr(pd) || !IsMapped(pd, 0x194)) return;
        for (int s = 0; s < seenN; ++s) {
            if (seen[s] == pd) return;
        }
        if (seenN < 16) seen[seenN++] = pd;

        LiveScorerData p{};
        if (!ReadPlayerDataSnapshot(pd, p)) return;

        if (!out.teamName[0]) {
            std::snprintf(out.teamName, sizeof(out.teamName), "%s", p.teamName);
            std::snprintf(out.logoKey,  sizeof(out.logoKey),  "%s", p.logoKey);
            out.primary   = p.primaryColor;
            out.secondary = p.secondaryColor;
            report_detail::MakeAbbrev(out.teamName, out.logoKey, out.abbrev, sizeof(out.abbrev));
        }

        const int pts = std::max(0, g_getPts ? g_getPts(pd) : p.pts);
        const int reb = std::max(0, g_getReb ? g_getReb(pd) : p.reb);
        const int ast = std::max(0, g_getAst ? g_getAst(pd) : p.ast);
        const int stl = std::max(0, g_getStl ? g_getStl(pd) : 0);
        const int blk = std::max(0, g_getBlk ? g_getBlk(pd) : 0);
        const int tov = std::max(0, g_getTo  ? g_getTo(pd)  : 0);
        const int fgm = std::max(0, g_getFgm ? g_getFgm(pd) : 0);
        const int tpm = std::max(0, g_get3pm ? g_get3pm(pd) : 0);
        const int ftm = std::max(0, g_getFtm ? g_getFtm(pd) : 0);
        const int pmRaw = g_getPm ? g_getPm(pd) : 0;
        const int maxPmBound = std::max(1, out.score + ((g_getAwayScore && g_getHomeScore) ? std::max(0, g_getAwayScore() + g_getHomeScore()) : 0));
        const int pm = (pmRaw >= -maxPmBound && pmRaw <= maxPmBound) ? pmRaw : 0;

        // Skip dummy/sentinel slots that return impossible shooting stats (e.g. fgm=1, 3pm=1, ftm=1 with pts=0)
        const bool statsValid = (fgm * 2 <= pts) && (tpm * 3 <= pts) && (ftm <= pts);
        if (statsValid) {
            out.reb += reb; out.ast += ast; out.stl += stl; out.blk += blk;
            out.tov += tov; out.fgm += fgm; out.tpm += tpm; out.ftm += ftm;
        }

        const bool better = statsValid && (
                            !out.leader.valid ||
                            pts > out.leader.pts ||
                            (pts == out.leader.pts && ast > out.leader.ast));
        if (better) {
            std::snprintf(out.leader.firstName,   sizeof(out.leader.firstName),   "%s", p.firstName);
            std::snprintf(out.leader.lastName,    sizeof(out.leader.lastName),    "%s", p.lastName);
            std::snprintf(out.leader.posNum,      sizeof(out.leader.posNum),      "%s", p.posNum);
            std::snprintf(out.leader.portraitKey, sizeof(out.leader.portraitKey), "%s", p.portraitKey);
            out.leader.portraitId = p.portraitId;
            out.leader.pts = pts; out.leader.reb = reb; out.leader.ast = ast;
            out.leader.stl = stl; out.leader.blk = blk; out.leader.tov = tov;
            out.leader.fgm = fgm; out.leader.tpm = tpm; out.leader.ftm = ftm;
            out.leader.plusMinus = pm;
            out.leader.valid = true;
        }
    };

    if (g_getTeamPlayer) {
        for (int i = 0; i < 15; ++i) {
            const void* pd = g_getTeamPlayer(team, i);
            if (!pd) break;
            visitPlayer(pd);
        }
    }
    if (seenN == 0 && g_getStarter) {
        for (int i = 0; i < 5; ++i) visitPlayer(g_getStarter(team, i));
    }
    return out.teamName[0] != '\0' || out.leader.valid;
}

static void ReadTeamShootingAttempts(const void* team, int& outFga, int& outTpa) {
    outFga = 0; outTpa = 0;
    if (!g_statGetPlayerStat || !IsPlausiblePtr(team) || !IsMapped(team, 0xe2)) return;
    const void* seen[16] = {};
    int seenN = 0;
    auto addPd = [&](const void* pd) {
        if (!IsPlausiblePtr(pd) || !IsMapped(pd, 0x194)) return;
        for (int s = 0; s < seenN; ++s) if (seen[s] == pd) return;
        if (seenN < 16) seen[seenN++] = pd;
        const float fgaRaw = g_statGetPlayerStat(pd, 0x4, 0, 0);
        const float tpaRaw = g_statGetPlayerStat(pd, 0x8, 0, 0);
        if (fgaRaw > 0.0f && fgaRaw < 200.0f) outFga += static_cast<int>(fgaRaw + 0.5f);
        if (tpaRaw > 0.0f && tpaRaw < 200.0f) outTpa += static_cast<int>(tpaRaw + 0.5f);
    };
    if (g_getTeamPlayer) {
        for (int i = 0; i < 15; ++i) {
            const void* pd = g_getTeamPlayer(team, i);
            if (!pd) break;
            addPd(pd);
        }
    }
    if (seenN == 0 && g_getStarter) {
        for (int i = 0; i < 5; ++i) addPd(g_getStarter(team, i));
    }
}

static bool CaptureReportSnapshot(int quarter, QuarterReportData& out) {
    out = {};
    out.quarter = quarter;
    if (!g_getHomeTeam || !g_getAwayTeam || !g_getHomeScore || !g_getAwayScore) return false;
    const int awayScore = g_getAwayScore();
    const int homeScore = g_getHomeScore();
    const void* awayTeam = g_getAwayTeam();
    const void* homeTeam = g_getHomeTeam();
    if (!IsPlausiblePtr(awayTeam) || !IsPlausiblePtr(homeTeam)) return false;
    const bool okA = ReadTeamBoxScore(awayTeam, awayScore, out.away);
    const bool okH = ReadTeamBoxScore(homeTeam, homeScore, out.home);
    for (int i = 0; i < 4; ++i) {
        out.qAway[i]   = g_qAway[i];
        out.qHome[i]   = g_qHome[i];
        out.qFilled[i] = g_qFilled[i];
    }
    return okA && okH;
}

static void HtTrace(const char* fmt, ...) {
    static pthread_mutex_t s_mtx = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&s_mtx);
    FILE* f = std::fopen("/sdcard/Download/ht_trace.txt", "a");
    if (f) {
        std::fprintf(f, "[%.2f] ", MonotonicNowSec());
        va_list ap;
        va_start(ap, fmt);
        std::vfprintf(f, fmt, ap);
        va_end(ap);
        std::fputc('\n', f);
        std::fclose(f);
    }
    pthread_mutex_unlock(&s_mtx);
}

static bool TriggerHalftimeReport(const char* src) {
    const bool fromMenuDraw = (std::strcmp(src, "HalftimeShowState_Menu_Draw") == 0);
    if (!fromMenuDraw && (!g_sb.inGame || (g_sb.quarter != 2 && std::strcmp(src, "EVT_QuarterEnded_Q2") != 0))) { HtTrace("TriggerHT gate fail src=%s inGame=%d q=%d", src, (int)g_sb.inGame, g_sb.quarter); return false; }
    const double t = MonotonicNowSec();
    pthread_mutex_lock(&g_wipeMutex);
    const bool recent = (t - g_lastHtAt) < 15.0;
    pthread_mutex_unlock(&g_wipeMutex);
    if (recent) { HtTrace("TriggerHT recent skip src=%s", src); return true; }

    if (g_getAwayScore && g_getHomeScore) {
        const int aNow = g_getAwayScore();
        const int hNow = g_getHomeScore();
        pthread_mutex_lock(&g_wipeMutex);
        if (!g_qFilled[1]) {
            g_qAway[1]      = std::max(0, aNow - g_prevAwayScore);
            g_qHome[1]      = std::max(0, hNow - g_prevHomeScore);
            g_qFilled[1]    = true;
            g_prevAwayScore = aNow;
            g_prevHomeScore = hNow;
        }
        pthread_mutex_unlock(&g_wipeMutex);
    }
    QuarterReportData data{};
    if (!CaptureReportSnapshot(2, data)) {
        pthread_mutex_lock(&g_wipeMutex);
        const bool haveCache = g_htCachedValid;
        if (haveCache) data = g_htCachedData;
        pthread_mutex_unlock(&g_wipeMutex);
        if (!haveCache) {
            HtTrace("TriggerHT FAIL no snapshot/cache src=%s", src);
            LOGI("halftime trigger skipped (%s): no snapshot/cache", src);
            return false;
        }
    }
    LOGI("halftime trigger: %s (%d-%d) A[reb=%d ast=%d stl=%d blk=%d to=%d fgm=%d 3pm=%d ftm=%d] H[reb=%d ast=%d stl=%d blk=%d to=%d fgm=%d 3pm=%d ftm=%d]",
         src, data.away.score, data.home.score,
         data.away.reb, data.away.ast, data.away.stl, data.away.blk, data.away.tov, data.away.fgm, data.away.tpm, data.away.ftm,
         data.home.reb, data.home.ast, data.home.stl, data.home.blk, data.home.tov, data.home.fgm, data.home.tpm, data.home.ftm);
    pthread_mutex_lock(&g_wipeMutex);
    g_htPendingData = data;
    g_htPending     = true;
    g_htDoneForGame = true;
    g_htDismiss     = false;
    g_eqPending     = false;
    g_eqDismiss     = true;
    g_lastHtAt      = t;
    pthread_mutex_unlock(&g_wipeMutex);
    HtTrace("TriggerHT OK src=%s %d-%d", src, data.away.score, data.home.score);
    return true;
}

static void TriggerFinalBanner(const char* src) {
    const double t = MonotonicNowSec();
    pthread_mutex_lock(&g_wipeMutex);
    const bool recent = (t - g_lastEqAt) < 10.0;
    pthread_mutex_unlock(&g_wipeMutex);
    if (recent) return;

    // Ensure Q4 delta is filled if QuarterEnded(4) didn't run
    if (g_getAwayScore && g_getHomeScore) {
        const int aNow = g_getAwayScore();
        const int hNow = g_getHomeScore();
        pthread_mutex_lock(&g_wipeMutex);
        if (!g_qFilled[3]) {
            g_qAway[3]      = std::max(0, aNow - g_prevAwayScore);
            g_qHome[3]      = std::max(0, hNow - g_prevHomeScore);
            g_qFilled[3]    = true;
            g_prevAwayScore = aNow;
            g_prevHomeScore = hNow;
        }
        pthread_mutex_unlock(&g_wipeMutex);
    }

    QuarterReportData data{};
    if (CaptureReportSnapshot(4, data)) {
        data.isStart = false;
        LOGI("FINAL trigger (%s): %d-%d", src, data.away.score, data.home.score);
        pthread_mutex_lock(&g_wipeMutex);
        g_htPending     = false;
        g_htDismiss     = true;
        g_eqPendingData = data;
        g_eqPending      = true;
        g_eqDismiss      = false;
        g_sbToastPending = false;
        g_sbToastDismiss = true;
        g_lastEqAt       = t;
        g_sbInGameSet     = true;
        g_sbPendingInGame = false;
        g_sbPausedSet     = true;
        g_sbPendingPaused = false;
        pthread_mutex_unlock(&g_wipeMutex);
    }
}


// ==================== PHASE 4 SCOREBUG HELPERS & HOOKS ====================
static void FillSbPlayerSlot(const void* pd, SbPlayerSlot& out) {
    out = {};
    LiveScorerData snap{};
    if (!ReadPlayerDataSnapshot(pd, snap)) return;
    std::snprintf(out.firstName, sizeof(out.firstName), "%s", snap.firstName);
    std::snprintf(out.lastName,  sizeof(out.lastName),  "%s", snap.lastName);
    std::snprintf(out.portraitKey, sizeof(out.portraitKey), "%s", snap.portraitKey);
    out.portraitId = snap.portraitId;
    // Extract position token before " |"
    const char* bar = std::strstr(snap.posNum, " |");
    if (bar && bar > snap.posNum) {
        size_t len = std::min(static_cast<size_t>(bar - snap.posNum), sizeof(out.pos) - 1);
        std::memcpy(out.pos, snap.posNum, len);
        out.pos[len] = '\0';
    }
    out.jersey = g_getJersey ? std::clamp(g_getJersey(pd), 0, 99) : 0;
    out.pts = g_getPts ? std::max(0, g_getPts(pd)) : snap.pts;
    out.reb = g_getReb ? std::max(0, g_getReb(pd)) : snap.reb;
    out.ast = g_getAst ? std::max(0, g_getAst(pd)) : snap.ast;
    out.fgm = g_getFgm ? std::max(0, g_getFgm(pd)) : 0;
    out.tpm = g_get3pm ? std::max(0, g_get3pm(pd)) : 0;
    out.ftm = g_getFtm ? std::max(0, g_getFtm(pd)) : 0;
    if (g_statGetPlayerStat) {
        const float fgaRaw = g_statGetPlayerStat(pd, 0x4, 0, 0);
        const float tpaRaw = g_statGetPlayerStat(pd, 0x8, 0, 0);
        if (fgaRaw >= 0.0f && fgaRaw < 200.0f) out.fga = std::max(out.fgm, static_cast<int>(fgaRaw + 0.5f));
        if (tpaRaw >= 0.0f && tpaRaw < 200.0f) out.tpa = std::max(out.tpm, static_cast<int>(tpaRaw + 0.5f));
    }
    { const int pmRaw = g_getPm ? g_getPm(pd) : 0; const int maxPm = (g_sb.away.score + g_sb.home.score > 0) ? (g_sb.away.score + g_sb.home.score) : 80; out.plusMinus = (pmRaw >= -maxPm && pmRaw <= maxPm) ? pmRaw : 0; }
    out.valid = true;
}

static void RefreshSbTeamInfo(const void* team, SbTeamInfo& out, bool isHome) {
    if (!IsPlausiblePtr(team) || !IsMapped(team, 0xe2)) return;
    const uint8_t* tb = reinterpret_cast<const uint8_t*>(team);
    char shortName[48] = "", fullName[48] = "";
    const bool hasShort = ReadTeamName(tb, 0xc4, 0xa8, shortName, sizeof(shortName));
    const bool hasFull  = ReadTeamName(tb, 0xc0, 0xa0, fullName, sizeof(fullName));
    const NbaNick* nick = hasShort ? MatchNick(shortName) : nullptr;
    if (!nick && hasFull) nick = MatchNick(fullName);
    if (nick) {
        size_t i = 0;
        for (; nick->key[i] && i + 1 < sizeof(out.teamName); ++i)
            out.teamName[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(nick->key[i])));
        out.teamName[i] = '\0';
        std::snprintf(out.logoKey, sizeof(out.logoKey), "%s", nick->key);
        out.primary   = IM_COL32(29, 66, 138, 255);
        out.secondary = IM_COL32(255, 255, 255, 255);
        for (const auto& entry : kNbaColors) {
            if (std::strcmp(out.logoKey, entry.key) == 0) {
                out.primary   = entry.primary;
                out.secondary = entry.secondary;
                break;
            }
        }
    } else if (hasShort || hasFull) {
        const char* name = hasShort ? shortName : fullName;
        std::snprintf(out.teamName, sizeof(out.teamName), "%s", name);
        MakeCleanKey(name, nullptr, out.logoKey, sizeof(out.logoKey));
    }
    report_detail::MakeAbbrev(out.teamName, out.logoKey, out.abbrev, sizeof(out.abbrev));

    if (g_getTeamFouls) {
        const int f = g_getTeamFouls(isHome ? 0 : 1, std::clamp(g_sb.quarter, 1, 4));
        if (f >= 0 && f <= 99) out.fouls = f;
    }
    if (g_getTeamTO) {
        const int tLeft = g_getTeamTO(isHome ? 1 : 0, std::clamp(g_sb.quarter, 1, 4));
        if (tLeft >= 0 && tLeft <= 10) out.timeoutsLeft = std::clamp(tLeft, 0, 7);
    }
    if (g_inBonus) {
        out.prevBonus = out.inBonus;
        out.inBonus   = g_inBonus(team);
        if (out.inBonus && !out.prevBonus && out.abbrev[0]) {
            char btxt[64];
            std::snprintf(btxt, sizeof(btxt), "%s IN THE BONUS", out.abbrev);
            Scorebug_TriggerPill(SB_PILL_BONUS, btxt, 4.0);
        }
    }
}

static void QueueSbPill(SbPillMode mode, const char* text, double dur) {
    static double s_lastPillAt = -100.0;
    static char   s_lastPillTxt[64] = "";
    const double now = MonotonicNowSec();
    pthread_mutex_lock(&g_wipeMutex);
    if (now - s_lastPillAt < 1.5 && std::strcmp(s_lastPillTxt, text) == 0) {
        pthread_mutex_unlock(&g_wipeMutex);
        return;
    }
    s_lastPillAt = now;
    std::snprintf(s_lastPillTxt, sizeof(s_lastPillTxt), "%s", text);
    g_sbPillPending     = true;
    g_sbPendingPillMode = mode;
    std::snprintf(g_sbPendingPillTxt, sizeof(g_sbPendingPillTxt), "%s", text);
    g_sbPendingPillDur  = dur;
    pthread_mutex_unlock(&g_wipeMutex);
}

// Suppression hooks
static void hooked_SbAutoShow(void* self) {
    if (kHideDefaultScorebug) return;
    if (g_origSbAutoShow) g_origSbAutoShow(self);
}
static void hooked_SbShowInternal(void* self) {
    if (kHideDefaultScorebug) return;
    if (g_origSbShowInternal) g_origSbShowInternal(self);
}
static void hooked_SbFlyoutRequest(void* self, int panel, int text, float a, float b) {
    if (kHideDefaultScorebug) return;
    if (g_origSbFlyoutReq) g_origSbFlyoutReq(self, panel, text, a, b);
}
static void hooked_SbViolationRequest(void* self, float a, float b, uint32_t c1, uint32_t c2, uint32_t c3) {
    if (kHideDefaultScorebug) return;
    if (g_origSbViolReq) g_origSbViolReq(self, a, b, c1, c2, c3);
}
static void hooked_SbSetupFlyout(void* self, int panel, int text) {
    if (kHideDefaultScorebug) return;
    if (g_origSbSetupFlyout) g_origSbSetupFlyout(self, panel, text);
}
static void hooked_SubOverlayShow() {
    if (kHideDefaultScorebug) return;
    if (g_origSubOverlayShow) g_origSubOverlayShow();
}

// Live event hooks
static void hooked_GameClockTick(int a, int b) {
    if (g_origGameClockTick) g_origGameClockTick(a, b);
    // GameClockTick args vary slightly across builds; accept plausible remaining seconds
    const int cand = (a >= 0 && a <= 900) ? a : ((b >= 0 && b <= 900) ? b : -1);
    const double tickNow = MonotonicNowSec();
    pthread_mutex_lock(&g_wipeMutex);
    g_pauseSubScreenActive = false; // clock running = back in live play
    g_sbLastClockTickAt = tickNow;
    g_sbInGameSet       = true;
    g_sbPendingInGame   = true;
    if (cand >= 0) g_sbPendingClock = cand;
    if (g_eq.active && g_eq.data.isStart && (tickNow - g_lastEqAt) >= 1.25) g_eqDismiss = true;
    if (g_tipoff.active) g_tipOffDismiss = true;
    pthread_mutex_unlock(&g_wipeMutex);
}
static void hooked_ShotClockTick(int sec) {
    if (g_origShotClockTick) g_origShotClockTick(sec);
    if (sec >= 0 && sec <= 35) {
        const double now = MonotonicNowSec();
        pthread_mutex_lock(&g_wipeMutex);
        g_sbPendingShot   = sec;
        g_sbLastShotEvtAt = now;
        pthread_mutex_unlock(&g_wipeMutex);
    }
}
static void hooked_ShotClockReset(float sec) {
    if (g_origShotClockReset) g_origShotClockReset(sec);
    const int sVal = static_cast<int>(std::ceil(std::max(0.0f, sec)));
    if (sVal >= 0 && sVal <= 35) {
        const double now = MonotonicNowSec();
        pthread_mutex_lock(&g_wipeMutex);
        g_sbPendingShot   = sVal;
        g_sbLastShotEvtAt = now;
        pthread_mutex_unlock(&g_wipeMutex);
    }
}
static inline void PushPendingSbSub(bool isAway, const SbPlayerSlot& sOut, const SbPlayerSlot& sIn) {
    pthread_mutex_lock(&g_wipeMutex);
    if (g_sbSubQueueCnt < 4) {
        g_sbSubQueue[g_sbSubQueueCnt++] = { isAway, sIn, sOut };
    }
    pthread_mutex_unlock(&g_wipeMutex);
}
static inline bool ResolveIsAwayTeam(const void* aiTeam, const void* pIn, const void* pOut) {
    const void* homeT = g_getHomeTeam ? g_getHomeTeam() : nullptr;
    const void* awayT = g_getAwayTeam ? g_getAwayTeam() : nullptr;
    if (aiTeam) {
        if (homeT && aiTeam == homeT) return false;
        if (awayT && aiTeam == awayT) return true;
    }
    const void* pTeam = FindTeamForPlayer(pIn ? pIn : pOut);
    if (pTeam) {
        if (homeT && pTeam == homeT) return false;
        if (awayT && pTeam == awayT) return true;
    }
    if (pOut) {
        const void* pTeam2 = FindTeamForPlayer(pOut);
        if (homeT && pTeam2 == homeT) return false;
        if (awayT && pTeam2 == awayT) return true;
    }
    return true;
}
static void hooked_PerformSubstitution(void* aiTeam, const void* p1, const void* p2) {
    if (g_origPerformSub) g_origPerformSub(aiTeam, p1, p2);
    if (!IsPlausiblePtr(p1) && !IsPlausiblePtr(p2)) return;
    SbPlayerSlot sOut{}, sIn{};
    FillSbPlayerSlot(p1, sOut);
    FillSbPlayerSlot(p2, sIn);
    if (!sIn.valid && !sOut.valid) return;
    const bool isAway = ResolveIsAwayTeam(aiTeam, sIn.valid ? p2 : nullptr, sOut.valid ? p1 : nullptr);
    PushPendingSbSub(isAway, sOut, sIn);
}
static void hooked_TimeoutCalled(void* aiTeam, int a, int b, int c, int d) {
    g_deadBallFlag.store(true);
    if (g_origTimeoutCalled) g_origTimeoutCalled(aiTeam, a, b, c, d);
    QueueSbPill(SB_PILL_TIMEOUT, "TIMEOUT - FULL", 8.0);
}
static void hooked_TimeoutEnd() {
    if (g_origTimeoutEnd) g_origTimeoutEnd();
    pthread_mutex_lock(&g_wipeMutex);
    g_sbTimeoutDismiss = true;
    pthread_mutex_unlock(&g_wipeMutex);
}
static void QueueSbViolToast(const char* callName, double dur);
static void QueueSbFoulToast(const char* callName, const char* badge, void* foulerAiOrPd, double dur, void* altPtr = nullptr);

static void hooked_ViolShotClock() {
    g_deadBallFlag.store(true);
    if (g_origViolShotClock) g_origViolShotClock();
    QueueSbViolToast("SHOT CLOCK", 2.0);
}
static void hooked_ViolBackcourt() {
    g_deadBallFlag.store(true);
    if (g_origViolBackcourt) g_origViolBackcourt();
    QueueSbViolToast("BACKCOURT", 2.0);
}
static void hooked_ViolThreeSec(void* p) {
    g_deadBallFlag.store(true);
    if (g_origViolThreeSec) g_origViolThreeSec(p);
    QueueSbViolToast("3-SECOND", 2.0);
}
static void hooked_ViolFiveSec(void* p) {
    g_deadBallFlag.store(true);
    if (g_origViolFiveSec) g_origViolFiveSec(p);
    QueueSbViolToast("5-SECOND", 2.0);
}
static void hooked_ViolEightSec() {
    g_deadBallFlag.store(true);
    if (g_origViolEightSec) g_origViolEightSec();
    QueueSbViolToast("8-SECOND", 2.0);
}
static void hooked_ViolDefInKey(void* p) {
    g_deadBallFlag.store(true);
    if (g_origViolDefInKey) g_origViolDefInKey(p);
    QueueSbViolToast("DEF 3 SECONDS", 2.0);
}
static void hooked_ViolCloselyGuarded(void* p) {
    g_deadBallFlag.store(true);
    if (g_origViolCloselyG) g_origViolCloselyG(p);
    QueueSbViolToast("5-SECOND", 2.0);
}
static void hooked_Viol5sBackToBasket(void* p) {
    g_deadBallFlag.store(true);
    if (g_origViol5sBack) g_origViol5sBack(p);
    QueueSbViolToast("5-SEC BACK", 2.0);
}
static void hooked_HistSingleSub(const void* pOut, const void* pIn) {
    if (g_origHistSingleSub) g_origHistSingleSub(pOut, pIn);
    if (!IsPlausiblePtr(pOut) && !IsPlausiblePtr(pIn)) return;
    SbPlayerSlot sOut{}, sIn{};
    FillSbPlayerSlot(pOut, sOut);
    FillSbPlayerSlot(pIn, sIn);
    if (!sIn.valid && !sOut.valid) return;
    const bool isAway = ResolveIsAwayTeam(nullptr, sIn.valid ? pIn : nullptr, sOut.valid ? pOut : nullptr);
    PushPendingSbSub(isAway, sOut, sIn);
}
static void hooked_EvtGShotClock(void* t) {
    g_deadBallFlag.store(true);
    if (g_origEvtGShotClock) g_origEvtGShotClock(t);
    QueueSbViolToast("SHOT CLOCK", 2.0);
}
static void hooked_EvtGBackcourt() {
    g_deadBallFlag.store(true);
    if (g_origEvtGBackcourt) g_origEvtGBackcourt();
    QueueSbViolToast("BACKCOURT", 2.0);
}
static void hooked_EvtGThreeSec(void* p) {
    g_deadBallFlag.store(true);
    if (g_origEvtGThreeSec) g_origEvtGThreeSec(p);
    QueueSbViolToast("3-SECOND", 2.0);
}
static void hooked_EvtGFiveSec(void* p) {
    g_deadBallFlag.store(true);
    if (g_origEvtGFiveSec) g_origEvtGFiveSec(p);
    QueueSbViolToast("5-SECOND", 2.0);
}
static void hooked_EvtGEightSec() {
    g_deadBallFlag.store(true);
    if (g_origEvtGEightSec) g_origEvtGEightSec();
    QueueSbViolToast("8-SECOND", 2.0);
}
static void hooked_EvtGDefInKey(void* p) {
    g_deadBallFlag.store(true);
    if (g_origEvtGDefInKey) g_origEvtGDefInKey(p);
    QueueSbViolToast("DEF 3 SECONDS", 2.0);
}
static void hooked_EvtGTimeout(void* t) {
    g_deadBallFlag.store(true);
    if (g_origEvtGTimeout) g_origEvtGTimeout(t);
    QueueSbPill(SB_PILL_TIMEOUT, "TIMEOUT - FULL", 8.0);
}
static void hooked_EvtGTimeoutEnd() {
    if (g_origEvtGTimeoutEnd) g_origEvtGTimeoutEnd();
    pthread_mutex_lock(&g_wipeMutex);
    g_sbTimeoutDismiss = true;
    pthread_mutex_unlock(&g_wipeMutex);
}
static void hooked_RefTimeout(void* t, int type, int reason, bool b) {
    g_deadBallFlag.store(true);
    if (g_origRefTimeout) g_origRefTimeout(t, type, reason, b);
    QueueSbPill(SB_PILL_TIMEOUT, type == 0 ? "TIMEOUT - 20 SEC" : "TIMEOUT - FULL", 8.0);
}

static void SetSbQuarterBreak(bool active) {
    pthread_mutex_lock(&g_wipeMutex);
    g_sbQtrBreakSet   = true;
    g_sbPendingQtrBrk = active;
    pthread_mutex_unlock(&g_wipeMutex);
}
static void vtable_QtrStartEnter(void* self) {
    SetSbQuarterBreak(true);
    if (g_origQtrStartEnter) g_origQtrStartEnter(self);
}
static void vtable_QtrStartExit(void* self, int ev) {
    SetSbQuarterBreak(false);
    if (g_origQtrStartExit) g_origQtrStartExit(self, ev);
}
static void vtable_QtrSubEnter(void* self) {
    SetSbQuarterBreak(true);
    if (g_origQtrSubEnter) g_origQtrSubEnter(self);
}
static void vtable_QtrSubExit(void* self, int ev) {
    SetSbQuarterBreak(false);
    if (g_origQtrSubExit) g_origQtrSubExit(self, ev);
}

// Phase 3: Top-right Foul / Violation toast queues
static void QueueSbViolToast(const char* callName, double dur) {
    if (!callName || !callName[0]) return;
    // Skip dead-ball violations (e.g. OUT OF BOUNDS bounce at 0:00) during quarter breaks/end/pause
    if (g_sb.inQuarterBreak || g_eq.active || g_ht.active || g_sb.isPaused ||
        (g_sb.hasClock && g_sb.clockSec == 0)) {
        return;
    }
    static double s_lastViolAt = -100.0;
    static char   s_lastViolTxt[48] = "";
    const double now = MonotonicNowSec();
    pthread_mutex_lock(&g_wipeMutex);
    const bool isOob = (std::strcmp(callName, "OUT OF BOUNDS") == 0);
    const double cd = isOob ? 6.0 : 3.5;
    if ((now - s_lastViolAt < cd && std::strcmp(s_lastViolTxt, callName) == 0) ||
        (g_sb.toastActive && !g_sb.toastIsFoul && std::strcmp(g_sb.toastLabel, callName) == 0)) {
        pthread_mutex_unlock(&g_wipeMutex);
        return;
    }
    s_lastViolAt = now;
    std::snprintf(s_lastViolTxt, sizeof(s_lastViolTxt), "%s", callName);
    g_sbToastPending = true;
    g_sbToastIsFoul  = false;
    g_sbToastInBonus = false;
    std::snprintf(g_sbToastLabel, sizeof(g_sbToastLabel), "%s", callName);
    g_sbToastBadge[0] = '\0';
    g_sbToastDur      = dur;
    g_sbToastPF       = -1;
    g_sbToastTF       = -1;
    g_sbToastSide     = 0;
    g_sbToastPlayer   = {};
    pthread_mutex_unlock(&g_wipeMutex);
}

static void QueueSbFoulToast(const char* callName, const char* badge, void* foulerAiOrPd, double dur, void* altPtr) {
    if (!callName || !callName[0]) return;
    static double s_lastFoulAt = -100.0;
    static char   s_lastFoulTxt[48] = "";
    const double now = MonotonicNowSec();

    SbPlayerSlot slot{};
    int pf = -1;
    int tf = -1;
    bool inBonus = false;
    ImU32 teamCol = IM_COL32(0, 119, 192, 255);

    auto tryResolve = [&](void* cand, SbPlayerSlot& outSlot) -> const void* {
        if (!IsPlausiblePtr(cand)) return nullptr;
        if (g_defGetPlayerData) {
            const void* resolved = g_defGetPlayerData(cand);
            if (IsPlausiblePtr(resolved) && IsMapped(resolved, 0x194)) {
                SbPlayerSlot test{};
                FillSbPlayerSlot(resolved, test);
                if (test.valid) { outSlot = test; return resolved; }
            }
            return nullptr; // Do NOT cast raw AIPLAYER* to PLAYERDATA*
        }
        // Only treat cand directly as PLAYERDATA* if it is provably in a live team roster
        if (IsMapped(cand, 0x194) && FindTeamForPlayer(cand) != nullptr) {
            SbPlayerSlot direct{};
            FillSbPlayerSlot(cand, direct);
            if (direct.valid) { outSlot = direct; return cand; }
        }
        return nullptr;
    };

    const int q = std::clamp(g_sb.quarter, 1, 4);
    g_sbLastFoulEvtAt = now;
    const int aBefore = g_sbAwayFoulsAtom.load(std::memory_order_relaxed);
    const int hBefore = g_sbHomeFoulsAtom.load(std::memory_order_relaxed);
    int aNow = aBefore, hNow = hBefore;
    bool awayInc = false, homeInc = false;
    if (g_getTeamFouls) {
        aNow = std::max(0, g_getTeamFouls(1, q));
        hNow = std::max(0, g_getTeamFouls(0, q));
        awayInc = (aNow > aBefore);
        homeInc = (hNow > hBefore);
    }

    // Resolve BOTH candidates so we can reliably pick the fouling player/team
    // (some EvtGame_*Foul hooks pass (fouled, fouler) rather than (fouler, fouled))
    SbPlayerSlot slotA{}, slotB{};
    const void* pdA = tryResolve(foulerAiOrPd, slotA);
    const void* pdB = altPtr ? tryResolve(altPtr, slotB) : nullptr;
    const void* homeT = (g_getHomeTeam && g_getTeamByIndex) ? g_getHomeTeam() : nullptr;
    auto isAwayPd = [&](const void* cand, bool& known) -> bool {
        known = false;
        if (!cand || !homeT) return true;
        const void* pTeam = FindTeamForPlayer(cand);
        if (!pTeam) return true;
        known = true;
        return (pTeam != homeT);
    };
    bool knownA = false, knownB = false;
    const bool awayA = isAwayPd(pdA, knownA);
    const bool awayB = isAwayPd(pdB, knownB);

    const void* pd = nullptr;
    if (awayInc != homeInc) {
        // Ground-truth match against whichever team's foul counter just incremented
        const bool foulIsAway = awayInc;
        if (pdB && knownB && awayB == foulIsAway) { pd = pdB; slot = slotB; }
        else if (pdA && knownA && awayA == foulIsAway) { pd = pdA; slot = slotA; }
    }
    if (!pd) {
        // Prefer primary violator/fouler arg (pdA) when team foul delta hasn't ticked yet
        if (pdA) { pd = pdA; slot = slotA; }
        else if (pdB) { pd = pdB; slot = slotB; }
    }

    if (pd && slot.valid && g_getPlayerFouls) {
        const int pfRaw = g_getPlayerFouls(pd);
        if (pfRaw >= 0 && pfRaw <= 99) pf = pfRaw;
    }

    bool isAway = true;
    bool knownTeam = false;
    if (pd && homeT) {
        isAway = isAwayPd(pd, knownTeam);
    }

    if (g_getTeamFouls) {
        if (knownTeam) {
            tf = isAway ? aNow : hNow;
            inBonus = isAway ? g_sb.away.inBonus : g_sb.home.inBonus;
            teamCol = isAway ? g_sb.away.primary : g_sb.home.primary;
        } else if (awayInc) {
            tf = aNow; isAway = true; inBonus = g_sb.away.inBonus; teamCol = g_sb.away.primary;
        } else if (homeInc) {
            tf = hNow; isAway = false; inBonus = g_sb.home.inBonus; teamCol = g_sb.home.primary;
        }
    } else if (knownTeam) {
        inBonus = isAway ? g_sb.away.inBonus : g_sb.home.inBonus;
        teamCol = isAway ? g_sb.away.primary : g_sb.home.primary;
    }

    if (tf >= 5) inBonus = true;

    pthread_mutex_lock(&g_wipeMutex);
    if (now - s_lastFoulAt < 1.5 && std::strcmp(s_lastFoulTxt, callName) == 0) {
        pthread_mutex_unlock(&g_wipeMutex);
        return;
    }
    s_lastFoulAt = now;
    std::snprintf(s_lastFoulTxt, sizeof(s_lastFoulTxt), "%s", callName);
    g_sbToastPending = true;
    g_sbToastIsFoul  = true;
    g_sbToastInBonus = inBonus;
    std::snprintf(g_sbToastLabel, sizeof(g_sbToastLabel), "%s", callName);
    std::snprintf(g_sbToastBadge, sizeof(g_sbToastBadge), "%s", (badge && badge[0]) ? badge : "PF");
    g_sbToastDur     = dur;
    g_sbToastPF      = pf;
    g_sbToastTF      = tf;
    g_sbToastSide    = (knownTeam || awayInc || homeInc) ? (isAway ? 1 : 2) : 0;
    g_sbToastTeamCol = teamCol;
    g_sbToastPlayer  = slot;
    pthread_mutex_unlock(&g_wipeMutex);
}

// Verified R_AARCH64_JUMP_SLOT foul & violation pill hooks (foul_viol_relocs.txt)
static void QueueSbFoulPill(SbPillMode mode, const char* shortLabel, double dur) {
    const int q = std::clamp(g_sb.quarter, 1, 4);
    const int aBefore = g_sb.away.fouls;
    const int hBefore = g_sb.home.fouls;
    int tf = -1;
    if (g_getTeamFouls) {
        const int aNow = std::max(0, g_getTeamFouls(1, q));
        const int hNow = std::max(0, g_getTeamFouls(0, q));
        if (aNow > aBefore) tf = aNow;
        else if (hNow > hBefore) tf = hNow;
    }
    char buf[64];
    if (tf > 0) std::snprintf(buf, sizeof(buf), "%s  T%d", shortLabel, tf);
    else        std::snprintf(buf, sizeof(buf), "%s", shortLabel);
    QueueSbPill(mode, buf, dur);
}
static void hooked_EvtGShootFoul(void* a, void* b, int c) {
    g_deadBallFlag.store(true);
    if (g_origEvtGShootFoul) g_origEvtGShootFoul(a, b, c);
    QueueSbFoulToast("SHOOTING FOUL", "PF", a, 2.4, b);
}
static void hooked_EvtGBlockFoul(void* a, void* b, int c) {
    g_deadBallFlag.store(true);
    if (g_origEvtGBlockFoul) g_origEvtGBlockFoul(a, b, c);
    QueueSbFoulToast("BLOCKING FOUL", "PF", b, 2.4, a);
}
static void hooked_EvtGChargeFoul(void* a, void* b) {
    g_deadBallFlag.store(true);
    if (g_origEvtGChargeFoul) g_origEvtGChargeFoul(a, b);
    QueueSbFoulToast("CHARGING FOUL", "OFF", b, 2.4, a);
}
static void hooked_EvtGCharge(void* a, void* b) {
    g_deadBallFlag.store(true);
    if (g_origEvtGCharge) g_origEvtGCharge(a, b);
    QueueSbFoulToast("CHARGING FOUL", "OFF", b, 2.4, a);
}
static void hooked_EvtGReachFoul(void* a, void* b) {
    g_deadBallFlag.store(true);
    if (g_origEvtGReachFoul) g_origEvtGReachFoul(a, b);
    QueueSbFoulToast("REACHING FOUL", "PF", b, 2.4, a);
}
static void hooked_EvtGLooseFoul(void* a, void* b) {
    g_deadBallFlag.store(true);
    if (g_origEvtGLooseFoul) g_origEvtGLooseFoul(a, b);
    QueueSbFoulToast("LOOSE BALL FOUL", "PF", b, 2.4, a);
}
static void hooked_EvtGOverBack(void* a, void* b) {
    g_deadBallFlag.store(true);
    if (g_origEvtGOverBack) g_origEvtGOverBack(a, b);
    QueueSbFoulToast("OVER THE BACK", "PF", b, 2.4, a);
}
static void hooked_EvtGIntentFoul(void* a, void* b, int c) {
    g_deadBallFlag.store(true);
    if (g_origEvtGIntentFoul) g_origEvtGIntentFoul(a, b, c);
    QueueSbFoulToast("INTENTIONAL FOUL", "TECH", b, 2.6, a);
}
static void hooked_EvtGTechFoul(void* a) {
    g_deadBallFlag.store(true);
    if (g_origEvtGTechFoul) g_origEvtGTechFoul(a);
    QueueSbFoulToast("TECHNICAL FOUL", "TECH", a, 2.6);
}
static void hooked_EvtDefOffball(void* a, void* b) {
    g_deadBallFlag.store(true);
    if (g_origEvtDefOffball) g_origEvtDefOffball(a, b);
    QueueSbFoulToast("OFF-BALL FOUL", "PF", b, 2.4, a);
}
static void hooked_EvtGTravel(void* p) {
    g_deadBallFlag.store(true);
    QueueSbViolToast("TRAVELING", 2.0);
    if (g_origEvtGTravel) g_origEvtGTravel(p);
}
static void hooked_EvtDblDribble(void* p) {
    g_deadBallFlag.store(true);
    QueueSbViolToast("DOUBLE DRIBBLE", 2.0);
    if (g_origEvtDblDribble) g_origEvtDblDribble(p);
}
static void hooked_EvtGGoaltend(void* p) {
    g_deadBallFlag.store(true);
    QueueSbViolToast("GOALTENDING", 2.0);
    if (g_origEvtGGoaltend) g_origEvtGGoaltend(p);
}
static void hooked_EvtGKickBall(void* p) {
    g_deadBallFlag.store(true);
    QueueSbViolToast("KICKED BALL", 2.5);
    if (g_origEvtGKickBall) g_origEvtGKickBall(p);
}
static void hooked_EvtGBallOob(bool a, int b) {
    g_deadBallFlag.store(true);
    QueueSbViolToast("OUT OF BOUNDS", 2.0);
    if (g_origEvtGBallOob) g_origEvtGBallOob(a, b);
}
static void hooked_EvtBallOob(void* ball, bool a, int b) {
    g_deadBallFlag.store(true);
    QueueSbViolToast("OUT OF BOUNDS", 2.0);
    if (g_origEvtBallOob) g_origEvtBallOob(ball, a, b);
}
static void hooked_EvtHandlerOob(void* player, uint32_t flags) {
    g_deadBallFlag.store(true);
    QueueSbViolToast("OUT OF BOUNDS", 2.0);
    if (g_origEvtHandlerOob) g_origEvtHandlerOob(player, flags);
}
static const char* hooked_QtrReturnOverlayName(void* self) {
    if (g_cfg.qtrBanners) return "";
    return g_origQtrReturnOvl ? g_origQtrReturnOvl(self) : "";
}

// =========================================================================
// Mod Settings (mod_menu.h) + Quick-Sub (sub_menu.h) + Android Touch Hook
// =========================================================================
using GetPlayerEnergy_t    = float (*)(const void* pd);
using GetNumByLineup_t     = int (*)(int lineup);
using GetPlayerByLineup_t  = const void* (*)(int lineup, int index);
using AreSubsAllowed_t     = bool (*)(void);
using SetPendingPlayers_t  = void (*)(int team, const void** players5);
using SubPendingPlayers_t  = void (*)(int team);
using GetAutoSubs_t        = bool (*)(int team);
using SetAutoSubs_t        = void (*)(bool on, int team);

using AInputQueue_getEvent_t    = int32_t (*)(AInputQueue* queue, AInputEvent** outEvent);
using AInputQueue_finishEvent_t = void (*)(AInputQueue* queue, AInputEvent* event, int handled);
using AMotionEvent_getY_t       = float (*)(const AInputEvent* event, size_t pointer_index);

static GetPlayerEnergy_t   g_subGetEnergy     = nullptr;
static GetNumByLineup_t    g_subGetCount      = nullptr;
static GetPlayerByLineup_t g_subGetByIdx      = nullptr;
static AreSubsAllowed_t    g_subAreAllowed    = nullptr;
static SetPendingPlayers_t g_subSetPending    = nullptr;
static SubPendingPlayers_t g_subApplyPending  = nullptr;
static GetAutoSubs_t       g_subGetAuto       = nullptr;
static SetAutoSubs_t       g_subSetAuto       = nullptr;

static AInputQueue_getEvent_t    g_origAInputGetEvent = nullptr;
using AInputEvent_getType_t     = int32_t (*)(const AInputEvent* event);
using AMotionEvent_getAction_t  = int32_t (*)(const AInputEvent* motion_event);
using AMotionEvent_getCoord_t   = float   (*)(const AInputEvent* motion_event, size_t pointer_index);
static AInputQueue_finishEvent_t g_fnAInputFinish     = nullptr;
static AInputEvent_getType_t     g_fnInputGetType     = nullptr;
static AMotionEvent_getAction_t  g_fnMotionGetAction  = nullptr;
static AMotionEvent_getCoord_t   g_fnMotionGetX       = nullptr;
static AMotionEvent_getY_t       g_fnMotionGetY       = nullptr;
static AMotionEvent_getCoord_t   g_fnMotionGetRawY    = nullptr;
static std::atomic<bool>         g_cfgLoaded{false};

static void SubFillRow(SubPlayerRow& row, const void* pd) {
    row = {};
    if (!IsPlausiblePtr(pd) || !IsMapped(pd, 0x194)) return;
    SbPlayerSlot slot{};
    FillSbPlayerSlot(pd, slot);
    if (!slot.valid) return;
    row.pd    = pd;
    row.valid = true;
    std::snprintf(row.lastName, sizeof(row.lastName), "%s", slot.lastName[0] ? slot.lastName : "PLAYER");
    std::snprintf(row.portraitKey, sizeof(row.portraitKey), "%s", slot.portraitKey);
    row.portraitId = slot.portraitId;
    std::snprintf(row.pos, sizeof(row.pos), "%s", slot.pos[0] ? slot.pos : "F");
    row.jersey = slot.jersey;
    if (g_getPlayerFouls) {
        const int f = g_getPlayerFouls(pd);
        row.fouls = (f >= 0 && f <= 10) ? f : 0;
    }
    row.energy = 1.0f;
    const uint8_t* raw = static_cast<const uint8_t*>(pd);
    if (g_subGetEnergy && IsMapped(raw + 0x50, sizeof(void*))) {
        const void* inner = *reinterpret_cast<const void* const*>(raw + 0x50);
        if (IsPlausiblePtr(inner) && IsMapped(inner, 0x1734)) {
            float e = g_subGetEnergy(pd);
            if (e > 1.5f) e *= 0.01f;
            if (e >= 0.0f && e <= 1.2f) row.energy = std::clamp(e, 0.0f, 1.0f);
        }
    }
}

static void DetectUserTeamIdx(int& teamIdx) {
    // Auto-lock Subs / Timeout to the user-controlled team (home=0, away=1 in UI)
    const void* homeTm = g_getHomeTeam ? g_getHomeTeam() : nullptr;
    const void* awayTm = g_getAwayTeam ? g_getAwayTeam() : nullptr;
    if (homeTm && awayTm) {
        if (g_getUserTeamFlag) {
            const bool uHome = (g_getUserTeamFlag(homeTm) != 0);
            const bool uAway = (g_getUserTeamFlag(awayTm) != 0);
            if (uAway && !uHome) teamIdx = 1;
            else if (uHome && !uAway) teamIdx = 0;
        } else if (g_getUserTeam) {
            const void* ut = g_getUserTeam();
            if (ut == awayTm) teamIdx = 1;
            else if (ut == homeTm) teamIdx = 0;
        }
    }
}

static void SubMenu_RefreshCb(SubMenuState& st) {
    DetectUserTeamIdx(st.teamIdx);
    st.canSubNow = g_subAreAllowed ? g_subAreAllowed() : false;
    if (g_subGetAuto) st.autoSubs = g_subGetAuto(st.teamIdx == 0 ? 1 : 0);
    // Selections are row indexes: remember the players so a reorder cannot swap the wrong one
    const void* outSel = (st.selOut >= 0 && st.selOut < kSubMaxCourt) ? st.court[st.selOut].pd : nullptr;
    const void* inSel  = (st.selIn >= 0 && st.selIn < static_cast<int>(st.bench.size())) ? st.bench[st.selIn].pd : nullptr;
    for (int i = 0; i < kSubMaxCourt; ++i) st.court[i] = {};
    st.bench.clear();
    st.benchCount = 0;

    // Primary: use verified team roster pointer (tb[0xe1] count, roster[0..count-1]) split by live on-court group
    const void* team = (st.teamIdx == 0) ? (g_getHomeTeam ? g_getHomeTeam() : nullptr)
                                         : (g_getAwayTeam ? g_getAwayTeam() : nullptr);
    if (IsPlausiblePtr(team) && IsMapped(team, 0xe2)) {
        const uint8_t* tb = reinterpret_cast<const uint8_t*>(team);
        const int total = std::clamp(static_cast<int>(tb[0xe1]), 0, 20);
        const void* const* roster = reinterpret_cast<const void* const*>(tb);
        int cIdx = 0;
        if (g_isPlayerOnCourt) {
            for (int i = 0; i < total && cIdx < kSubMaxCourt; ++i) {
                const void* rp = roster[i];
                if (!IsPlausiblePtr(rp) || !IsMapped(rp, 0x194)) continue;
                if (g_isPlayerOnCourt(rp)) SubFillRow(st.court[cIdx++], rp);
            }
        }
        // Fallback only if live on-court query returned 0 players
        if (cIdx == 0 && g_getStarter) {
            for (int i = 0; i < kSubMaxCourt; ++i) {
                const void* pd = g_getStarter(team, i);
                if (IsPlausiblePtr(pd) && IsMapped(pd, 0x194)) SubFillRow(st.court[cIdx++], pd);
            }
        }
        for (int i = 0; i < total; ++i) {
            const void* rp = roster[i];
            if (!IsPlausiblePtr(rp) || !IsMapped(rp, 0x194)) continue;
            bool onCourt = false;
            for (int c = 0; c < kSubMaxCourt; ++c) {
                if (st.court[c].valid && st.court[c].pd == rp) { onCourt = true; break; }
            }
            if (onCourt) continue;
            if (cIdx < kSubMaxCourt) SubFillRow(st.court[cIdx++], rp);
            else {
                SubPlayerRow br{};
                SubFillRow(br, rp);
                if (br.valid) st.bench.push_back(br);
            }
        }
        st.benchCount = static_cast<int>(st.bench.size());
    }
    // Fallback: SubstituteMenu lineup getters if team pointer had no players
    if (!st.court[0].valid && g_subGetCount && g_subGetByIdx) {
        const int n0 = std::max(0, g_subGetCount(st.teamIdx));
        int cIdx = 0;
        for (int i = 0; i < n0; ++i) {
            const void* pd = g_subGetByIdx(st.teamIdx, i);
            if (!IsPlausiblePtr(pd) || !IsMapped(pd, 0x194)) continue;
            if (cIdx < kSubMaxCourt) SubFillRow(st.court[cIdx++], pd);
            else {
                SubPlayerRow br{};
                SubFillRow(br, pd);
                if (br.valid) st.bench.push_back(br);
            }
        }
        st.benchCount = static_cast<int>(st.bench.size());
    }
    st.selOut = -1;
    st.selIn  = -1;
    for (int i = 0; outSel && i < kSubMaxCourt; ++i)
        if (st.court[i].pd == outSel) st.selOut = i;
    for (int i = 0; inSel && i < static_cast<int>(st.bench.size()); ++i)
        if (st.bench[i].pd == inSel) st.selIn = i;
}

struct PendingSubEntry {
    int         teamIdx   = 0;
    int         apiTeam   = 1;
    const void* outPd     = nullptr;
    const void* inPd      = nullptr;
    char        inName[32]{};
    double      queuedAt  = 0.0;
    double      lastTryAt = 0.0;
};
static pthread_mutex_t              g_pendingSubsMutex = PTHREAD_MUTEX_INITIALIZER;
static std::vector<PendingSubEntry> g_pendingSubs;

static void SubMenu_FlushPendingWhistleSub() {
    if (!g_subSetPending) return;
    pthread_mutex_lock(&g_pendingSubsMutex);
    const bool hasPending = !g_pendingSubs.empty();
    pthread_mutex_unlock(&g_pendingSubsMutex);
    if (!hasPending) return;

    const double now      = ImGui::GetTime();
    const bool   deadBall = g_deadBallFlag.exchange(false);
    const bool   allowed  = g_subAreAllowed ? g_subAreAllowed() : false;

    const void* line5Team[2][5]{};
    bool okTeam[2] = {false, false};
    for (int apiTeam = 0; apiTeam <= 1; ++apiTeam) {
        const void* team = (apiTeam == 1) ? (g_getHomeTeam ? g_getHomeTeam() : nullptr)
                                          : (g_getAwayTeam ? g_getAwayTeam() : nullptr);
        if (!IsPlausiblePtr(team)) continue;
        int liveCnt = 0;
        if (g_isPlayerOnCourt && IsMapped(team, 0xe2)) {
            const uint8_t* tb = reinterpret_cast<const uint8_t*>(team);
            const int total = std::clamp(static_cast<int>(tb[0xe1]), 0, 20);
            const void* const* roster = reinterpret_cast<const void* const*>(tb);
            for (int i = 0; i < total && liveCnt < 5; ++i) {
                const void* rp = roster[i];
                if (IsPlausiblePtr(rp) && IsMapped(rp, 0x194) && g_isPlayerOnCourt(rp)) {
                    line5Team[apiTeam][liveCnt++] = rp;
                }
            }
        }
        if (liveCnt == 5) {
            okTeam[apiTeam] = true;
        } else if (g_getStarter) {
            bool ok5 = true;
            for (int i = 0; i < 5; ++i) {
                line5Team[apiTeam][i] = g_getStarter(team, i);
                if (!IsPlausiblePtr(line5Team[apiTeam][i])) { ok5 = false; break; }
            }
            okTeam[apiTeam] = ok5;
        }
    }

    const void* desired[2][5]{};
    bool anyChange[2] = {false, false};

    pthread_mutex_lock(&g_pendingSubsMutex);
    size_t writeIdx = 0;
    for (size_t k = 0; k < g_pendingSubs.size(); ++k) {
        PendingSubEntry& q = g_pendingSubs[k];
        if (q.queuedAt <= 0.0) q.queuedAt = now;
        bool confirmedIn = false;
        if (q.apiTeam >= 0 && q.apiTeam <= 1 && okTeam[q.apiTeam] && q.inPd) {
            for (int i = 0; i < 5; ++i) {
                if (line5Team[q.apiTeam][i] == q.inPd) { confirmedIn = true; break; }
            }
        }
        const bool expired = (now - q.queuedAt) > 35.0;
        if (confirmedIn) {
            g_subMenu.highlightInPd = q.inPd;
            std::snprintf(g_subMenu.highlightName, sizeof(g_subMenu.highlightName), "%s", q.inName);
            g_subMenu.highlightUntil = now + 6.0;
            g_subMenu.lastRefreshAt = 0.0;
            LOGI("dead-ball sub CONFIRMED: %s IN (apiTeam=%d)", q.inName, q.apiTeam);
            continue;
        }
        if (expired) {
            LOGI("dead-ball sub expired: %s (apiTeam=%d)", q.inName, q.apiTeam);
            continue;
        }
        if (writeIdx != k) g_pendingSubs[writeIdx] = q;
        ++writeIdx;
    }
    g_pendingSubs.resize(writeIdx);

    bool anyRetryDue = false;
    for (const auto& q : g_pendingSubs) {
        if (now - q.lastTryAt >= 0.25) { anyRetryDue = true; break; }
    }
    const size_t pendCount = g_pendingSubs.size();
    if (pendCount > 0 && (deadBall || allowed || anyRetryDue)) {
        for (int apiTeam = 0; apiTeam <= 1; ++apiTeam) {
            if (!okTeam[apiTeam]) continue;
            for (int i = 0; i < 5; ++i) desired[apiTeam][i] = line5Team[apiTeam][i];
            for (auto& q : g_pendingSubs) {
                if (q.apiTeam != apiTeam) continue;
                for (int i = 0; i < 5; ++i) {
                    if (desired[apiTeam][i] == q.outPd && q.inPd) {
                        desired[apiTeam][i] = q.inPd;
                        anyChange[apiTeam]  = true;
                        q.lastTryAt = now;
                        break;
                    }
                }
            }
        }
    }
    pthread_mutex_unlock(&g_pendingSubsMutex);

    for (int apiTeam = 0; apiTeam <= 1; ++apiTeam) {
        if (!anyChange[apiTeam]) continue;
        if (g_subSetAuto) g_subSetAuto(false, apiTeam);
        g_subSetPending(apiTeam, desired[apiTeam]);
        if (g_subApplyPending && (deadBall || allowed)) {
            g_subApplyPending(apiTeam);
        }
        LOGI("dead-ball sub submitted/retried (apiTeam=%d, deadBall=%d, allowed=%d, pending=%zu)",
             apiTeam, deadBall ? 1 : 0, allowed ? 1 : 0, pendCount);
    }
}

static void SubMenu_ApplySwapCb(int teamIdx, const SubPlayerRow& outP, const SubPlayerRow& inP, SubMenuState& st) {
    if (!outP.valid || !inP.valid || !g_subSetPending) return;
    const int apiTeam = (teamIdx == 0) ? 1 : 0;
    if (g_subSetAuto) g_subSetAuto(false, apiTeam);

    PendingSubEntry entry{};
    entry.teamIdx   = teamIdx;
    entry.apiTeam   = apiTeam;
    entry.outPd     = outP.pd;
    entry.inPd      = inP.pd;
    entry.queuedAt  = ImGui::GetTime();
    entry.lastTryAt = 0.0;
    std::snprintf(entry.inName, sizeof(entry.inName), "%s", inP.lastName);

    const void* line5[5]{};
    bool ok5 = true;
    for (int i = 0; i < 5; ++i) {
        if (!st.court[i].valid || !st.court[i].pd) { ok5 = false; break; }
        line5[i] = st.court[i].pd;
    }

    pthread_mutex_lock(&g_pendingSubsMutex);
    g_pendingSubs.push_back(entry);
    const size_t pendCount = g_pendingSubs.size();
    if (ok5) {
        for (const auto& q : g_pendingSubs) {
            if (q.apiTeam != apiTeam) continue;
            for (int i = 0; i < 5; ++i) {
                if (line5[i] == q.outPd && q.inPd) { line5[i] = q.inPd; break; }
            }
        }
    }
    pthread_mutex_unlock(&g_pendingSubsMutex);

    if (ok5) g_subSetPending(apiTeam, line5);

    st.canSubNow = g_subAreAllowed ? g_subAreAllowed() : false;
    if (st.canSubNow) {
        SubMenu_FlushPendingWhistleSub();
    } else {
        LOGI("dead-ball sub queued (%zu pending): %s -> %s (apiTeam=%d)",
             pendCount, outP.lastName, inP.lastName, apiTeam);
    }
}

static void SubMenu_SetAutoSubsCb(int teamIdx, bool on) {
    if (g_subSetAuto) g_subSetAuto(on, teamIdx == 0 ? 1 : 0);
}

static const SubMenuCallbacks kSubCallbacks = {
    &SubMenu_RefreshCb,
    &SubMenu_ApplySwapCb,
    &SubMenu_SetAutoSubsCb
};

static void PauseMenu_ResumeCb() {
    // EVT_PauseMenuEnd only notifies; ResumeGame is what closes the stock menu
    void* proc = g_pauseProc ? g_pauseProc : g_lastPauseProc;
    if (g_pauseResume && proc) {
        g_pauseResume(proc);
    } else if (g_evtPauseEnd) {
        g_evtPauseEnd();
    } else if (g_pauseEndFn) {
        g_pauseEndFn(0);
    }
}
static void SetSbPaused(bool paused);
// Taps arrive in the input hook; game menu calls run later from the swap hook (game thread).
static int   g_pauseAct = 0; // 1 = resume, 2 = timeout, 3 = quit
static pid_t g_pauseTapTid = 0;
static bool  g_quitQueued = false;
// Stock Quit Yes/No popup: while up, our pause menu steps aside
static std::atomic<bool> g_quitDialogPending{false}; // covers query -> Initialize()
static std::atomic<int>  g_dialogDepth{0};
static bool QuitDialogUp() { return g_quitDialogPending.load() || g_dialogDepth.load() > 0; }
static void ResetQuitDialog() { g_quitDialogPending.store(false); g_dialogDepth.store(0); }
using DialogFn_t = uintptr_t (*)(void* self);
static DialogFn_t g_origDialogInit   = nullptr;
static DialogFn_t g_origDialogDeinit = nullptr;
static uintptr_t obs_DialogInitialize(void* self) {
    g_dialogDepth.fetch_add(1);
    return g_origDialogInit ? g_origDialogInit(self) : 0;
}
static uintptr_t obs_DialogDeinitialize(void* self) {
    int d = g_dialogDepth.load();
    while (d > 0 && !g_dialogDepth.compare_exchange_weak(d, d - 1)) {}
    g_quitDialogPending.store(false);
    return g_origDialogDeinit ? g_origDialogDeinit(self) : 0;
}
static void PauseMenu_Queue(int act) {
    if (act == 3) {
        __atomic_store_n(&g_quitQueued, true, __ATOMIC_RELEASE);
        return;
    }
    g_pauseTapTid = gettid();
    __atomic_store_n(&g_pauseAct, act, __ATOMIC_RELEASE);
}
static VoidNoArg_t g_origBeginFrame = nullptr;
// Stock offline quit routine (unnamed, 0x19a2c08): shows any game prompts itself, then exits the match.
static void RunStockQuit(void* proc) {
    if (!g_gameBase) return;
    auto* code = reinterpret_cast<const uint32_t*>(g_gameBase + 0x19a2c08u);
    const uint32_t* exitCall = code + (0x19a2cb8u - 0x19a2c08u) / 4;  // bl Game_Exit
    if (!IsMapped(code, 0xb4) || code[0] != 0xa9be4ff4u || *exitCall != 0x97c7aeceu) return;
    g_quitDialogPending.store(true);
    reinterpret_cast<void (*)(void*)>(const_cast<uint32_t*>(code))(proc);
    ResetQuitDialog(); // the prompts block, so they are closed by now
}
static void hooked_VCScreenBeginFrame() {
    if (__atomic_exchange_n(&g_quitQueued, false, __ATOMIC_ACQ_REL)) {
        void* proc = g_pauseProc ? g_pauseProc : g_lastPauseProc;
        if (proc) RunStockQuit(proc);
    }
    if (g_origBeginFrame) g_origBeginFrame();
}
static void PauseMenu_RunQueued() {
    const int act = __atomic_exchange_n(&g_pauseAct, 0, __ATOMIC_ACQ_REL);
    if (!act) return;
    void* proc = g_pauseProc ? g_pauseProc : g_lastPauseProc;
    // same order as the stock timeout: needs the pause proc, so call before closing it
    if (act == 2 && g_pauseCallTimeout && proc) g_pauseCallTimeout(proc);
    PauseMenu_ResumeCb();
    g_pauseMenu.dismissed = true;
    SetSbPaused(false);
}
static void PauseMenu_TimeoutCb() {
    const bool allowed = g_pauseTimeoutOk ? g_pauseTimeoutOk() : true;
    if (allowed) PauseMenu_Queue(2);
}
static void PauseMenu_OpenSubsCb() {
    g_subMenu.open = true;
    SubMenu_RefreshCb(g_subMenu);
}
static bool LaunchStockPauseMenu(const void* menu) {
    void* proc = g_pauseProc ? g_pauseProc : g_lastPauseProc;
    if (!menu || !proc) return false;
    PausePopupFn_t fn = g_procPopSwitchTo;
    if (!fn) return false;
    g_pauseSubScreenActive = true;
    g_pauseMenu.inOptions  = false;
    g_pauseMenu.showStats  = false;
    fn(proc, menu);
    return true;
}
static void PauseMenu_OpenCameraCb() {
    LaunchStockPauseMenu(g_menuCamera);
}
static void PauseMenu_OpenTeamStatsCb() {
    // PauseTeamStatsMenu crashes via direct PopSwitchTo because GameStatsMenu_GetDisplayTeam() (0x3bb2680)
    // is only populated by the stock parent menu. Keep the live custom Team Stats card open instead.
    g_pauseMenu.showStats = true;
    g_pauseMenu.statsTab  = 0;
}
static void PauseMenu_OptionItemCb(int optIdx) {
    switch (optIdx) {
        case 0: // GAME SETTINGS (Difficulty, Quarter Length, Sliders)
            if (LaunchStockPauseMenu(g_menuOptionsGamePlay)) return;
            g_modMenu.open = true;
            return;
        case 1: // GAME RULES (Shot Clock, OOB, Backcourt, Fouls)
            if (g_switchGameRules && (g_pauseProc || g_lastPauseProc)) {
                g_pauseSubScreenActive = true;
                g_pauseMenu.inOptions  = false;
                g_pauseMenu.showStats  = false;
                g_switchGameRules(g_pauseProc ? g_pauseProc : g_lastPauseProc, s_dummySubItem);
                return;
            }
            if (LaunchStockPauseMenu(g_menuOptionsGameRules)) return;
            break;
        case 2: // CONTROLLER
            if (LaunchStockPauseMenu(g_menuControllerCfg)) return;
            break;
        case 3: // CONTROLLER SETUP (custom 2K27 panel)
            g_pauseMenu.inController = true;
            return;
        case 4: // CHOOSE SIDE
            if (LaunchStockPauseMenu(g_menuChooseSide)) return;
            break;
        case 5: // CAMERA
            PauseMenu_OpenCameraCb();
            return;
        case 6: // VIDEO SETTINGS
            if (LaunchStockPauseMenu(g_menuOptionsVideo)) return;
            break;
        case 7: // PRESENTATION (in-house 8-ch live audio mixer)
            g_pauseMenu.inAudio = true;
            return;
        case 8: // INSTANT REPLAY (direct InstantReplayMenu; do NOT call InstantReplay_Game_InitMenu directly!)
            if (LaunchStockPauseMenu(g_menuInstantReplay)) return;
            break;
        default:
            break;
    }
}
static float PauseMenu_GetAudioVolCb(int ch) {
    if (ch < 0 || ch >= 8 || !g_audioCh[ch].get) return -1.0f;
    return g_audioCh[ch].get();
}
static void PauseMenu_StepAudioVolCb(int ch, int delta) {
    if (ch < 0 || ch >= 8) return;
    if (delta > 0 && g_audioCh[ch].inc) g_audioCh[ch].inc();
    else if (delta < 0 && g_audioCh[ch].dec) g_audioCh[ch].dec();
    if (g_globalUpdateAudio) g_globalUpdateAudio();
    if (g_gameUpdateAudio)   g_gameUpdateAudio();
}
static int GetActiveCtrlId() {
    if (g_mainGetInst && g_menuGetCtrlId) {
        const void* proc = g_mainGetInst();
        if (IsPlausiblePtr(proc)) return g_menuGetCtrlId(proc);
    }
    return 0;
}
static int PauseMenu_GetCtrlValCb(int row) {
    const int id = GetActiveCtrlId();
    switch (row) {
        case 0: return g_gdGetCtrlCfg  ? g_gdGetCtrlCfg(id)  : -1;
        case 1: return g_gdGetCtrlSize ? g_gdGetCtrlSize(id) : -1;
        case 2: return g_gdGetCtrlLS   ? g_gdGetCtrlLS(id)   : -1;
        case 3: return g_gdGetCtrlRSS  ? g_gdGetCtrlRSS(id)  : -1;
        default: return -1;
    }
}
static void PauseMenu_StepCtrlValCb(int row, int delta) {
    const int id = GetActiveCtrlId();
    switch (row) {
        case 0:
            if (delta > 0 && g_gdIncCtrlCfg) g_gdIncCtrlCfg(id);
            else if (delta < 0 && g_gdDecCtrlCfg) g_gdDecCtrlCfg(id);
            break;
        case 1:
            if (g_gdGetCtrlSize && g_gdSetCtrlSize) {
                const int cfg   = g_gdGetCtrlCfg ? g_gdGetCtrlCfg(id) : 0;
                const int maxSz = (cfg == 1) ? 3 : 2;
                const int cur   = g_gdGetCtrlSize(id);
                int next = cur + (delta >= 0 ? 1 : -1);
                if (next < 1) next = maxSz;
                else if (next > maxSz) next = 1;
                g_gdSetCtrlSize(id, next);
            }
            break;
        case 2:
            if (delta > 0 && g_gdIncCtrlLS) g_gdIncCtrlLS(id);
            else if (delta < 0 && g_gdDecCtrlLS) g_gdDecCtrlLS(id);
            break;
        case 3:
            if (g_gdGetCtrlRSS && g_gdSetCtrlRSS) {
                const int cur = g_gdGetCtrlRSS(id);
                g_gdSetCtrlRSS(id, (cur <= 0) ? 1 : 0);
            }
            break;
        default:
            break;
    }
}
static void PauseMenu_OpenPauseCb() {
    if (g_pauseGameFn && IsPlausiblePtr(g_lastPauseProc)) {
        g_pauseSubScreenActive = false;
        g_pauseGameFn(g_lastPauseProc);
        return;
    }
    if (g_evtPauseStart) g_evtPauseStart();
}
static void PauseMenu_OpenBoxScoreCb() {
    LaunchStockPauseMenu(g_menuBoxScoreInGame);
}
static const PauseMenuCallbacks kPauseCallbacks = {
    +[](){ PauseMenu_Queue(1); },
    &PauseMenu_TimeoutCb,
    &PauseMenu_OpenSubsCb,
    &PauseMenu_OptionItemCb,
    &PauseMenu_OpenCameraCb,
    +[](){ PauseMenu_Queue(3); }, // Direct 1-tap Quit consent dialog
    &PauseMenu_GetAudioVolCb,
    &PauseMenu_StepAudioVolCb,
    &PauseMenu_OpenPauseCb,
    &PauseMenu_OpenBoxScoreCb,
    &PauseMenu_OpenTeamStatsCb,
    &PauseMenu_GetCtrlValCb,
    &PauseMenu_StepCtrlValCb
};

static int32_t hooked_AInputQueue_getEvent(AInputQueue* queue, AInputEvent** outEvent) {
    if (!g_origAInputGetEvent) return -1;
    // Loop instead of returning -1 when we eat a button tap (returning -1 breaks the game's input drain loop!)
    for (int tries = 0; tries < 8; ++tries) {
        const int32_t rc = g_origAInputGetEvent(queue, outEvent);
        if (rc < 0 || !outEvent || !*outEvent) return rc;
        const bool pauseActive = g_sb.isPaused && g_cfg.pauseMenu && !g_pauseMenu.dismissed && !QuitDialogUp();
        const bool anyOverlay = g_ht.active || g_eq.active || pauseActive;
        if (!anyOverlay && !g_modMenu.gearShown && !g_modMenu.open && !g_modHub.open && !g_subMenu.pillShown && !g_subMenu.open && !g_pauseMenu.nbaBtnShown) return rc;
        if (!g_fnInputGetType || !g_fnMotionGetAction || !g_fnMotionGetX) return rc;
        AInputEvent* ev = *outEvent;
        if (g_fnInputGetType(ev) != AINPUT_EVENT_TYPE_MOTION) return rc;

        const int32_t rawAction    = g_fnMotionGetAction(ev);
        const int32_t actionMasked = rawAction & AMOTION_EVENT_ACTION_MASK;
        const size_t  pIdx         = static_cast<size_t>((rawAction & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
        int a = -1;
        if (actionMasked == AMOTION_EVENT_ACTION_DOWN || actionMasked == AMOTION_EVENT_ACTION_POINTER_DOWN) a = 0;
        else if (actionMasked == AMOTION_EVENT_ACTION_UP || actionMasked == AMOTION_EVENT_ACTION_POINTER_UP) a = 1;
        else if (actionMasked == AMOTION_EVENT_ACTION_MOVE) a = 2;
        else if (actionMasked == AMOTION_EVENT_ACTION_CANCEL) a = 3;
        if (a < 0) return rc;

        const size_t useIdx = (a == 2) ? 0 : pIdx;
        float x = g_fnMotionGetX(ev, useIdx);
        float y = g_fnMotionGetY ? g_fnMotionGetY(ev, useIdx) : (g_fnMotionGetRawY ? g_fnMotionGetRawY(ev, useIdx) : 0.0f);

        static bool  s_physChecked = false;
        static float s_physW = 0.0f, s_physH = 0.0f;
        if (!s_physChecked) {
            s_physChecked = true;
            FILE* fp = std::fopen("/sys/class/graphics/fb0/virtual_size", "r");
            if (fp) {
                int fw = 0, fh = 0;
                if (std::fscanf(fp, "%d,%d", &fw, &fh) == 2 && fw > 0 && fh > 0) {
                    s_physW = static_cast<float>(fw > fh ? fw : fh);
                    s_physH = static_cast<float>(fw > fh ? fh : fw);
                }
                std::fclose(fp);
            }
        }
        const ImVec2 dsz = ImGui::GetIO().DisplaySize;
        if (s_physW > 1.0f && s_physH > 1.0f && dsz.x > 1.0f && dsz.y > 1.0f && s_physW > dsz.x * 1.05f) {
            x *= (dsz.x / s_physW);
            y *= (dsz.y / s_physH);
        }

        bool eat = false;
        if (ModHub_HandleTouch(x, y, a, g_cfg)) { if (g_modHub.closeRequested) ForceCreditsDoneState(); eat = true; }
        else if (ModMenu_HandleTouch(x, y, a)) eat = true;
        else if (SubMenu_HandleTouch(x, y, a, kSubCallbacks)) eat = true;
        else if (!QuitDialogUp() && !(g_pauseSubScreenActive && g_pauseIsMain && !g_pauseIsMain()) &&
                 PauseMenu_HandleTouch(x, y, a, kPauseCallbacks)) eat = true;
        else if (a == 0 && (g_ht.active || g_eq.active)) {
            if (g_ht.active) Halftime_Dismiss();
            if (g_eq.active) EndQuarter_Dismiss();
            eat = true;
        }

        if (!eat) return rc;
        if (g_fnAInputFinish) g_fnAInputFinish(queue, ev, 1);
        *outEvent = nullptr;
    }
    return -1;
}

static void vtable_QtrRetEnter(void* self) {
    if (g_ht.active) Halftime_Dismiss();
    if (g_eq.active) EndQuarter_Dismiss();
    // Start-of-Quarter banner is driven solely by HandleQuarterStartCommon(quarter)
    // so stale g_sb.quarter right after Q3 0:00 cannot emit START OF 3RD.
    if (g_origQtrRetEnter) g_origQtrRetEnter(self);
}
static void vtable_QtrRetExit(void* self, int ev) {
    pthread_mutex_lock(&g_wipeMutex);
    g_sbQtrBreakSet   = true;
    g_sbPendingQtrBrk = false;
    pthread_mutex_unlock(&g_wipeMutex);
    if (g_origQtrRetExit) g_origQtrRetExit(self, ev);
}

// Vtable replacements for _ZTV18SCOREBUG_MAIN_GAME (stops native top-right scorebug)
static bool vtable_SbIsValidFalse(void* /*self*/) {
    return false;
}
static void vtable_SbNoOp(void* /*self*/) {
}
static void vtable_SbHandleRequestNoOp(void* /*self*/, void* /*req*/) {
}
static void vtable_SbUpdateInternal(void* self, float /*dt*/) {
    if (g_origSbHideInternal) g_origSbHideInternal(self);
}

// Pause menu hooks (hides custom scorebug inside Pause Menu)
static void SetSbPaused(bool paused) {
    pthread_mutex_lock(&g_wipeMutex);
    g_sbPausedSet     = true;
    g_sbPendingPaused = paused;
    pthread_mutex_unlock(&g_wipeMutex);
}
static bool WriteTextWordSafe(uint32_t* site, uint32_t word) {
    if (!site) return false;
    const long page = sysconf(_SC_PAGESIZE);
    const uintptr_t pStart = reinterpret_cast<uintptr_t>(site) & ~static_cast<uintptr_t>(page - 1);
    if (mprotect(reinterpret_cast<void*>(pStart), static_cast<size_t>(page),
                 PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        return false;
    }
    __atomic_store_n(site, word, __ATOMIC_RELEASE);
    __builtin___clear_cache(reinterpret_cast<char*>(site),
                            reinterpret_cast<char*>(site + 1));
    mprotect(reinterpret_cast<void*>(pStart), static_cast<size_t>(page),
             PROT_READ | PROT_EXEC);
    return true;
}

static void UpdateStockPauseVisibility(bool wantHide) {
    if (!g_gameBase) return;
    if (!g_commonDrawCallSite && wantHide) {
        auto* site = reinterpret_cast<uint32_t*>(g_gameBase + 0xf346a8u);
        if (IsMapped(site, 4) && *site == kCommonDrawOrigWord) {
            g_commonDrawCallSite = site;
        } else {
            static bool s_warnedPause = false;
            if (!s_warnedPause) {
                s_warnedPause = true;
                LOGW("UpdateStockPauseVisibility: unexpected word at 0xf346a8 (got 0x%08x, expected 0x%08x)",
                     IsMapped(site, 4) ? *site : 0u, kCommonDrawOrigWord);
            }
            return;
        }
    }
    if (!g_commonDrawCallSite || wantHide == g_commonDrawPatched) return;
    const uint32_t word = wantHide ? kArm64NopWord : kCommonDrawOrigWord;
    if (WriteTextWordSafe(g_commonDrawCallSite, word)) {
        g_commonDrawPatched = wantHide;
    }
}

// ---- Step 2: VCUI::DrawElement GOT logger (temporary, read-only pass-through) ----
// Verified from pwipe_vcui_syms.txt + pwipe_vcui_off.txt:
//   GOT slot _ZN4VCUI11DrawElementEP11VCUIELEMENTP6matrix = 0x25fdda8
//   VCUIELEMENT +0x00 = crc0, +0x04 = crc1, +0x48 = parent*
using VcuiDrawElementFn_t = void (*)(void* vcui, void* el, void* mtx);
static constexpr uintptr_t kVcuiDrawElementGotOff = 0x25fdda8u;
static VcuiDrawElementFn_t g_origVcuiDrawElement = nullptr;
static bool                g_vcuiLogHooked       = false;
static std::atomic<bool>   g_vcuiHideFlag{false};
static std::atomic<int>    g_vcuiQuarter{0};
static constexpr int       kVcuiLogMax = 256;
// Selective VCUI blocklist (fast path: zero IsMapped / zero file I/O per frame)
// Keeps all VirtualController2K16 buttons (0x968719d9) & sticks (0x40f2e51f/0xef25b826) visible.
static inline bool IsVcuiBlockedCrc(uint32_t crc) {
    return crc == 0x03b15637u || crc == 0x2cdc2538u || crc == 0x22607172u || crc == 0xda306d72u;
}

static void hooked_VcuiDrawElement(void* vcui, void* el, void* mtx) {
    if (el && g_vcuiHideFlag.load(std::memory_order_relaxed) && IsPlausiblePtr(el)) {
        const auto* base = static_cast<const uint8_t*>(el);
        uint32_t crc0 = 0;
        std::memcpy(&crc0, base + 0x00, 4);
        if (IsVcuiBlockedCrc(crc0)) return;
        const void* parent = nullptr;
        std::memcpy(&parent, base + 0x48, sizeof(parent));
        if (parent && IsPlausiblePtr(parent)) {
            uint32_t parentCrc0 = 0;
            std::memcpy(&parentCrc0, static_cast<const uint8_t*>(parent) + 0x00, 4);
            if (IsVcuiBlockedCrc(parentCrc0)) return;
        }
    }
    if (g_origVcuiDrawElement) g_origVcuiDrawElement(vcui, el, mtx);
}

static void InstallVcuiLogHook(uintptr_t gameBase) {
    if (!gameBase || g_vcuiLogHooked) return;
    auto** slot = reinterpret_cast<void**>(gameBase + kVcuiDrawElementGotOff);
    if (!IsMapped(slot, sizeof(void*))) return;
    void* cur = *slot;
    if (!cur || cur == reinterpret_cast<void*>(&hooked_VcuiDrawElement)) return;
    const long page = sysconf(_SC_PAGESIZE);
    if (page <= 0) return;
    void* start = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(slot) & ~(static_cast<uintptr_t>(page) - 1));
    if (mprotect(start, static_cast<size_t>(page), PROT_READ | PROT_WRITE) != 0) return;
    g_origVcuiDrawElement = reinterpret_cast<VcuiDrawElementFn_t>(cur);
    *slot = reinterpret_cast<void*>(&hooked_VcuiDrawElement);
    g_vcuiLogHooked = true;
}

// ---- VCLOCALIZE::GetString GOT hook: rename "CREDITS" -> "PATATAS MODS" ----
// Verified matching on both /sdcard/Download and /sdcard/Download/libusing (GOT slot 0x262d978).
using VcLocalizeGetStringFn_t = const char16_t* (*)(void* self, uint32_t crc);
static constexpr uintptr_t kVcLocalizeGetStrGotOff = 0x262d978u;
static VcLocalizeGetStringFn_t g_origVcLocalizeGetString = nullptr;
static bool                    g_vcLocalizeHooked        = false;

static bool IsCreditsWideStr(const char16_t* s) {
    if (!s) return false;
    static const char* kTarget = "CREDITS";
    for (int i = 0; i < 7; ++i) {
        const char16_t ch = s[i];
        if (ch == 0) return false;
        const char16_t up = (ch >= u'a' && ch <= u'z') ? (ch - (u'a' - u'A')) : ch;
        if (up != static_cast<char16_t>(kTarget[i])) return false;
    }
    return s[7] == 0;
}

// Temporary: records why the CREDITS rename does or does not fire.
static void RenameDiag(const char* msg, const char16_t* s) {
    static int left = 40;
    if (left <= 0) return;
    FILE* fp = std::fopen("/sdcard/Download/pwipe_rename.txt", "a");
    if (!fp) return;
    --left;
    std::fprintf(fp, "%s [", msg);
    for (int i = 0; s && i < 48 && s[i]; ++i) std::fprintf(fp, "%04x ", static_cast<unsigned>(s[i]));
    std::fprintf(fp, "]\n");
    std::fclose(fp);
}

static const char16_t* hooked_VcLocalizeGetString(void* self, uint32_t crc) {
    const char16_t* res = g_origVcLocalizeGetString ? g_origVcLocalizeGetString(self, crc) : nullptr;
    for (int i = 0; res && i < 48 && res[i]; ++i) {
        if ((res[i] | 0x20) == u'c' && (res[i + 1] | 0x20) == u'r' && (res[i + 2] | 0x20) == u'e' && (res[i + 3] | 0x20) == u'd') {
            RenameDiag("seen", res);
            break;
        }
    }
    if (res && IsCreditsWideStr(res)) {
        return u"PATATAS MODS";
    }
    return res;
}

static void InstallCreditsRenameHook(uintptr_t gameBase) {
    if (!gameBase || g_vcLocalizeHooked) return;
    auto** slot = reinterpret_cast<void**>(gameBase + kVcLocalizeGetStrGotOff);
    if (!IsMapped(slot, sizeof(void*))) return;
    void* cur = *slot;
    if (!cur || cur == reinterpret_cast<void*>(&hooked_VcLocalizeGetString)) return;
    const long page = sysconf(_SC_PAGESIZE);
    if (page <= 0) return;
    void* start = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(slot) & ~(static_cast<uintptr_t>(page) - 1));
    if (mprotect(start, static_cast<size_t>(page), PROT_READ | PROT_WRITE) != 0) return;
    g_origVcLocalizeGetString = reinterpret_cast<VcLocalizeGetStringFn_t>(cur);
    *slot = reinterpret_cast<void*>(&hooked_VcLocalizeGetString);
    g_vcLocalizeHooked = true;
    RenameDiag("hook installed", nullptr);
}

// ---- Native CREDITS host for PLAYER-WIPE 2K27 Hub (verified from pwipe_menu_slots.txt) ----
// Zero collision with SEB MODS (2K Beats) & keeps in-game gear toggleable via g_modHub.showGear.
using CreditsDrawFn_t   = void (*)();
using CreditsUpdateFn_t = void (*)(float);
using CreditsIsDoneFn_t = int (*)();
using CreditsDeinitFn_t = void (*)();
static constexpr uintptr_t kCreditsDrawAbsOff   = 0x24fcfb0u; // R_AARCH64_ABS64 -> 0x00d7a9e8
static constexpr uintptr_t kCreditsUpdateGotOff = 0x2614748u; // R_AARCH64_JUMP_SLOT -> 0x00d7a7bc
static constexpr uintptr_t kCreditsIsDoneGotOff = 0x25ff590u; // R_AARCH64_JUMP_SLOT -> 0x00d7b144
static constexpr uintptr_t kCreditsDeinitGotOff = 0x25feff0u; // R_AARCH64_JUMP_SLOT -> 0x00d7a7a8
static CreditsDrawFn_t   g_origCreditsDraw   = nullptr;
static CreditsUpdateFn_t g_origCreditsUpdate = nullptr;
static CreditsIsDoneFn_t g_origCreditsIsDone = nullptr;
static CreditsDeinitFn_t g_origCreditsDeinit = nullptr;
static bool              g_creditsHubHooked  = false;

// Verified from pwipe_credits_dis.txt & pwipe_cred_exit.txt:
// Credits_IsDone checks *(uint32_t*)(g_gameBase + 0x26848a0) == 6; timer is at +0x24 (0x26848c4).
static constexpr uintptr_t kCreditsStateOff = 0x26848a0u;
static constexpr uintptr_t kCreditsTimerOff = 0x26848c4u;
static void ForceCreditsDoneState() {
    if (!g_gameBase) return;
    auto* st = reinterpret_cast<uint32_t*>(g_gameBase + kCreditsStateOff);
    if (IsMapped(st, sizeof(uint32_t))) {
        *st = 6u; // 6 = DONE in Credits_IsDone()
    }
    auto* tm = reinterpret_cast<uint32_t*>(g_gameBase + kCreditsTimerOff);
    if (IsMapped(tm, sizeof(uint32_t))) {
        *tm = 0u; // match d7a99c: zero fade/scroll timer
    }
}

static void hooked_CreditsDrawModule() {
    if (g_modHub.closeRequested) {
        ForceCreditsDoneState();
        return;
    }
    const double now = ModHub_MonoSec();
    if (!g_modHub.open && now >= g_modHub.closeUntilSec) {
        ModHub_LoadCfg();
        g_modHub.open = true;
    }
}
static void hooked_CreditsUpdateModule(float /*dt*/) {
    if (g_modHub.closeRequested) {
        ForceCreditsDoneState();
        return;
    }
    if (g_modHub.open) return;
    // Skip stock 1s/4s scroll/fade timers while hub hosts CREDITS.
    return;
}
static int hooked_CreditsIsDone() {
    if (g_modHub.closeRequested) {
        ForceCreditsDoneState();
        return 1;
    }
    return 0;
}
static void hooked_CreditsDeinitModule() {
    ModHub_Reset();
    if (g_origCreditsDeinit) g_origCreditsDeinit();
}

static bool PatchPtrSlotSafe(uintptr_t gameBase, uintptr_t relOff, void* repl, void** origOut) {
    auto** slot = reinterpret_cast<void**>(gameBase + relOff);
    if (!IsMapped(slot, sizeof(void*))) return false;
    void* cur = *slot;
    if (!cur || cur == repl) return false;
    const long page = sysconf(_SC_PAGESIZE);
    if (page <= 0) return false;
    void* start = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(slot) & ~(static_cast<uintptr_t>(page) - 1));
    if (mprotect(start, static_cast<size_t>(page), PROT_READ | PROT_WRITE) != 0) return false;
    if (origOut) *origOut = cur;
    *slot = repl;
    return true;
}

static void InstallCreditsModHubHook(uintptr_t gameBase) {
    if (!gameBase || g_creditsHubHooked) return;
    ModHub_LoadCfg();
    const bool okDraw = PatchPtrSlotSafe(gameBase, kCreditsDrawAbsOff,
        reinterpret_cast<void*>(&hooked_CreditsDrawModule), reinterpret_cast<void**>(&g_origCreditsDraw));
    const bool okUpdate = PatchPtrSlotSafe(gameBase, kCreditsUpdateGotOff,
        reinterpret_cast<void*>(&hooked_CreditsUpdateModule), reinterpret_cast<void**>(&g_origCreditsUpdate));
    const bool okDone = PatchPtrSlotSafe(gameBase, kCreditsIsDoneGotOff,
        reinterpret_cast<void*>(&hooked_CreditsIsDone), reinterpret_cast<void**>(&g_origCreditsIsDone));
    const bool okDeinit = PatchPtrSlotSafe(gameBase, kCreditsDeinitGotOff,
        reinterpret_cast<void*>(&hooked_CreditsDeinitModule), reinterpret_cast<void**>(&g_origCreditsDeinit));
    g_creditsHubHooked = okDraw || okUpdate || okDone || okDeinit;
}

static void UpdateStockOverlay2DVisibility(bool wantHide) {
    g_vcuiHideFlag.store(wantHide, std::memory_order_relaxed);
    if (!g_gameBase || wantHide == g_draw2DPatched) return;
    if (!g_draw2DOrigSaved) {
        if (!wantHide) return;
        for (int i = 0; i < 3; ++i) {
            auto* site = reinterpret_cast<uint32_t*>(g_gameBase + kDraw2DOffsets[i]);
            if (!IsMapped(site, 4) || *site != kDraw2DExpected[i]) {
                static bool s_warned2D = false;
                if (!s_warned2D) {
                    s_warned2D = true;
                    LOGW("UpdateStockOverlay2DVisibility: unexpected word at 0x%lx (got 0x%08x, expected 0x%08x)",
                         static_cast<unsigned long>(kDraw2DOffsets[i]),
                         IsMapped(site, 4) ? *site : 0u, kDraw2DExpected[i]);
                }
                return;
            }
            g_draw2DOrigWords[i] = *site;
        }
        g_draw2DOrigSaved = true;
    }
    // Step 3 selective filter: leave kDraw2DOffsets[2] (0x157daac, VCUI::Draw) active so touch buttons stay live.
    for (int i = 0; i < 2; ++i) {
        auto* site = reinterpret_cast<uint32_t*>(g_gameBase + kDraw2DOffsets[i]);
        const uint32_t word = wantHide ? kArm64NopWord : g_draw2DOrigWords[i];
        WriteTextWordSafe(site, word);
    }
    g_draw2DPatched = wantHide;
}
static void hooked_PauseMainInit(void* proc) {
    g_pauseProc = proc;
    g_lastPauseProc = proc;
    g_pauseSubScreenActive = false;
    PauseMenu_ResetDismiss();
    SetSbPaused(true);
    if (g_origPauseMainInit) g_origPauseMainInit(proc);
}
static void hooked_PauseMainDeinit(void* proc) {
    ResetQuitDialog();
    if (g_pauseProc == proc) g_pauseProc = nullptr;
    SetSbPaused(false);
    if (g_origPauseMainDeinit) g_origPauseMainDeinit(proc);
}
static void hooked_PauseSlideInit(void* proc) {
    g_pauseProc = proc;
    g_lastPauseProc = proc;
    g_pauseSubScreenActive = false;
    PauseMenu_ResetDismiss();
    SetSbPaused(true);
    if (g_origPauseSlideInit) g_origPauseSlideInit(proc);
}
static void hooked_PauseSlideExit(void* proc, const void* item) {
    ResetQuitDialog();
    if (g_pauseProc == proc) g_pauseProc = nullptr;
    SetSbPaused(false);
    if (g_origPauseSlideExit) g_origPauseSlideExit(proc, item);
}
// =========================================================================


// Fix VCGlobalAsyncTh SIGSEGV at 0x10 during pause/resume context teardown:
// VCTexture_GetNewestFrameNumber (0x1e654d8) crashes at +0x94 (ldr x10, [x8, #0x10])
// when tex->0x68 or node->0x8 is NULL (never null-checks x8 against sentinel tex+0x60).
using VCTexNewestFrame_t = int (*)(const void* tex);
static VCTexNewestFrame_t g_origVCTexNewestFrame = nullptr;

static int hooked_VCTexture_GetNewestFrameNumber(const void* tex) {
    if (!IsPlausiblePtr(tex) || !IsMapped(tex, 0xc4)) return 0;
    const auto* t = reinterpret_cast<const uint8_t*>(tex);
    uint32_t newest = *reinterpret_cast<const uint32_t*>(t + 0xc0);
    const uint8_t* sentinel = t + 0x60;
    const uint8_t* node = *reinterpret_cast<const uint8_t* const*>(t + 0x68);
    if (!IsPlausiblePtr(node)) return static_cast<int>(newest);

    // Compute newest directly instead of calling g_origVCTexNewestFrame so a
    // concurrent teardown cannot race between our check and the game's +0x94 walk.
    int steps = 0;
    while (node != sentinel) {
        if (!IsPlausiblePtr(node) || !IsMapped(node, 0x18) || ++steps > 256) break;
        const uint8_t* obj = *reinterpret_cast<const uint8_t* const*>(node + 0x10);
        if (IsPlausiblePtr(obj) && IsMapped(obj, 0x38)) {
            const uint8_t* s30 = *reinterpret_cast<const uint8_t* const*>(obj + 0x30);
            if (IsPlausiblePtr(s30) && IsMapped(s30, 0x60)) {
                const uint8_t* s58 = *reinterpret_cast<const uint8_t* const*>(s30 + 0x58);
                if (IsPlausiblePtr(s58) && IsMapped(s58, 0x28)) {
                    const uint8_t* s20 = *reinterpret_cast<const uint8_t* const*>(s58 + 0x20);
                    if (IsPlausiblePtr(s20) && IsMapped(s20, 0x20)) {
                        const uint32_t f = *reinterpret_cast<const uint32_t*>(s20 + 0x1c);
                        if (newest == 0) {
                            newest = f;
                        } else if (f != 0 && static_cast<int32_t>(newest - f) < 0) {
                            newest = f;
                        }
                    }
                }
            }
        }
        node = *reinterpret_cast<const uint8_t* const*>(node + 0x8);
    }
    return static_cast<int>(newest);
}

// Fix VCGlobalAsyncTh SIGSEGV at 0x20 during resume/context teardown:
// VCEFFECT_SAMPLER_REFERENCE::SetTextureNonThreadSafe(VCTEXTURE*, _bool) at +0x2c
// executes ldr x8, [x19, #0x20] with x0/this == NULL (called by VCTexture_UnlinkSamplers).
using SetTexNonThreadSafe_t = void (*)(void* self, void* tex, int flag);
static SetTexNonThreadSafe_t g_origSetTexNTS = nullptr;

static void hooked_SetTextureNonThreadSafe(void* self, void* tex, int flag) {
    if (!IsPlausiblePtr(self) || !IsMapped(self, 0x28)) return;
    if (g_origSetTexNTS) g_origSetTexNTS(self, tex, flag);
}

// Fix SIGSEGV in VCString_GetLength(wchar_t const*)+4 when LocalizeToString
// passes a NULL UTF-16 string pointer (e.g. missing team city name in Game_DrawCommon2D).
using VCStringGetLength_t = size_t (*)(const void* s);
static VCStringGetLength_t g_origVCStringGetLength = nullptr;

static size_t hooked_VCString_GetLength(const void* s) {
    if (!IsPlausiblePtr(s) || !IsMapped(s, 2)) return 0;
    return g_origVCStringGetLength ? g_origVCStringGetLength(s) : 0;
}

static uintptr_t hooked_GameEndedInt(int reason) {
    const uintptr_t r = g_origGameEndedInt ? g_origGameEndedInt(reason) : 0;
    pthread_mutex_lock(&g_wipeMutex);
    g_sbInGameSet     = true;
    g_sbPendingInGame = false;
    g_tipOffDismiss   = true;
    g_tipOffShownForGame = false;
    pthread_mutex_unlock(&g_wipeMutex);
    TriggerFinalBanner("EVT_GameEnded");
    return r;
}

static uintptr_t hooked_GameEndedVoid() {
    const uintptr_t r = g_origGameEndedVoid ? g_origGameEndedVoid() : 0;
    pthread_mutex_lock(&g_wipeMutex);
    g_sbInGameSet     = true;
    g_sbPendingInGame = false;
    g_tipOffDismiss   = true;
    g_tipOffShownForGame = false;
    pthread_mutex_unlock(&g_wipeMutex);
    TriggerFinalBanner("EvtGame_GameEnded");
    return r;
}

static uintptr_t hooked_HalfTimeStart() {
    QuarterReportData snap{};
    const double t = MonotonicNowSec();
    if (CaptureReportSnapshot(2, snap)) {
        snap.quarter = 2;
        snap.isStart = false;
        pthread_mutex_lock(&g_wipeMutex);
        g_htCachedData  = snap;
        g_htCachedValid = true;
        // Show compact HALFTIME corner card immediately during walk-off
        g_eqPendingData = snap;
        g_eqPending     = true;
        g_eqDismiss     = false;
        g_lastEqAt      = t;
        // Arm 2K27 Intro + Dual-Team Report right as the walk-off ends (+5.5s)
        g_htDelayArmed  = true;
        g_htDelayUntil  = t + 5.5;
        g_htDoneForGame = true;
        g_sbToastPending = false;
        g_sbToastDismiss = true;
        pthread_mutex_unlock(&g_wipeMutex);
        HtTrace("EVT_HalfTimeStart %d-%d (card now, HT +5.5s)", snap.away.score, snap.home.score);
        LOGI("EVT_HalfTimeStart (%d-%d): corner card now, HT intro at +5.5s", snap.away.score, snap.home.score);
    } else {
        HtTrace("EVT_HalfTimeStart snapshot FAILED");
    }
    const uintptr_t r = g_origHalfTimeStart ? g_origHalfTimeStart() : 0;
    return r;
}

static void hooked_HalftimeMenuDraw(void* proc) {
    static int s_htDrawCnt = 0;
    if (s_htDrawCnt < 3) { HtTrace("MenuDraw#%d cfg.ht=%d started=%d", s_htDrawCnt, (int)g_cfg.halftime, (int)g_htMenuStarted); ++s_htDrawCnt; }
    if (kHideDefaultHalftime && g_cfg.halftime) {
        if (!g_htMenuStarted) {
            if (TriggerHalftimeReport("HalftimeShowState_Menu_Draw")) {
                g_htMenuStarted = true;
            }
        }
        Halftime_PingMenuDraw();
        return;
    }
    if (g_origHalftimeDraw) g_origHalftimeDraw(proc);
}

static bool g_htMenuStructHooked = false;
static void InstallHalftimeMenuHook(uintptr_t gameBase) {
    if (!gameBase || g_htMenuStructHooked) return;
    static constexpr uintptr_t kHtMenuStructOff = 0x02b450b0; // HalftimeShowStateMenu (224 bytes, .data)
    static constexpr uintptr_t kHtMenuDrawOff   = 0x01b30130; // _Z27HalftimeShowState_Menu_DrawP16PROCESS_INSTANCE
    static constexpr size_t    kHtMenuSlots     = 224 / sizeof(void*);
    void** slots = reinterpret_cast<void**>(gameBase + kHtMenuStructOff);
    void* target = reinterpret_cast<void*>(gameBase + kHtMenuDrawOff);
    const long page = sysconf(_SC_PAGESIZE);
    if (page <= 0) return;
    for (size_t i = 0; i < kHtMenuSlots; ++i) {
        if (slots[i] == target) {
            const uintptr_t pStart = reinterpret_cast<uintptr_t>(&slots[i]) & ~static_cast<uintptr_t>(page - 1);
            if (mprotect(reinterpret_cast<void*>(pStart), static_cast<size_t>(page), PROT_READ | PROT_WRITE) != 0) {
                LOGI("HalftimeShowStateMenu mprotect failed");
                return;
            }
            if (!g_origHalftimeDraw) {
                g_origHalftimeDraw = reinterpret_cast<HalftimeDraw_t>(slots[i]);
            }
            slots[i] = reinterpret_cast<void*>(&hooked_HalftimeMenuDraw);
            g_htMenuStructHooked = true;
            HtTrace("InstallHtHook OK slot=%zu", i);
            LOGI("hooked HalftimeShowStateMenu slot[%zu] -> hooked_HalftimeMenuDraw", i);
            return;
        }
    }
    HtTrace("InstallHtHook NOT_FOUND target=%p", target);
    LOGI("HalftimeShowStateMenu draw slot not found (target=%p)", target);
}


static uintptr_t hooked_QuarterEnded(int quarter) {
    const int q = (quarter == 0) ? 1 : quarter; // guard if 0-based
    // Snapshot live scores & box score BEFORE g_origQuarterEnded() tears down quarter/team pointers
    if (g_getAwayScore && g_getHomeScore && q >= 1 && q <= 4) {
        const int aNow = g_getAwayScore();
        const int hNow = g_getHomeScore();
        const int idx  = q - 1;
        pthread_mutex_lock(&g_wipeMutex);
        if (!g_qFilled[idx]) {
            g_qAway[idx]    = std::max(0, aNow - g_prevAwayScore);
            g_qHome[idx]    = std::max(0, hNow - g_prevHomeScore);
            g_qFilled[idx]  = true;
            g_prevAwayScore = aNow;
            g_prevHomeScore = hNow;
        }
        pthread_mutex_unlock(&g_wipeMutex);
    }

    QuarterReportData eqData{};
    bool doEq = false;
    bool doHt = (q == 2);
    const double t = MonotonicNowSec();
    if (q >= 1 && q <= 4) {
        pthread_mutex_lock(&g_wipeMutex);
        const bool recent = (t - g_lastEqAt) < 10.0;
        pthread_mutex_unlock(&g_wipeMutex);
        if (!recent && CaptureReportSnapshot(q, eqData)) {
            eqData.isStart = false;
            doEq = true;
        }
    }

    const uintptr_t r = g_origQuarterEnded ? g_origQuarterEnded(quarter) : 0;

    if (doHt) {
        pthread_mutex_lock(&g_wipeMutex);
        g_sbToastPending = false;
        g_sbToastDismiss = true;
        g_htDoneForGame  = false;
        g_htMenuStarted  = false;
        if (doEq) {
            g_htCachedData  = eqData;
            g_htCachedValid = true;
        }
        pthread_mutex_unlock(&g_wipeMutex);
    }
    HtTrace("QuarterEnded q=%d doHt=%d doEq=%d", q, (int)doHt, (int)doEq);
    if (doEq) {
        LOGI("end_quarter trigger: Q%d (%d-%d)", q, eqData.away.score, eqData.home.score);
        pthread_mutex_lock(&g_wipeMutex);
        g_eqPendingData = eqData;
        g_eqPending     = true;
        g_eqDismiss     = false;
        g_lastEqAt      = t;
        pthread_mutex_unlock(&g_wipeMutex);
    }
    return r;
}

static void HandleQuarterStartCommon(int quarter) {
    const double now = MonotonicNowSec();
    pthread_mutex_lock(&g_wipeMutex);
    if (quarter == g_lastQtrStartFired && (now - g_lastQtrStartAt) < 2.0) {
        pthread_mutex_unlock(&g_wipeMutex);
        return;
    }
    g_lastQtrStartFired = quarter;
    g_lastQtrStartAt    = now;
    if (quarter >= 2) {
        g_titlePending  = false;
        g_titleDismiss  = true;
        g_lineupPending = false;
        g_lineupDismiss = true;
        g_lineupEarly   = false;
    }
    g_eqPending     = false;
    g_eqDismiss     = true;
    g_htPending      = false;
    g_htDismiss      = true;
    if (quarter == 3 && (g_htDoneForGame || g_ht.active || g_htDelayArmed)) { g_htOutroPending = true; }
    if (quarter == 1 || quarter >= 3) { g_htDoneForGame = false; g_htMenuStarted = false; g_htCachedValid = false; g_htDelayArmed = false; }
    g_sbToastPending = false;
    g_sbToastDismiss = true;
    g_tipOffDismiss = (quarter >= 2);
    g_pauseSubScreenActive = false;
    g_sbInGameSet     = true;
    g_sbPendingInGame = true;
    g_sbPausedSet     = true;
    g_sbPendingPaused = false;
    g_sbQtrBreakSet   = true;
    g_sbPendingQtrBrk = false;
    g_sbPendingQtr    = quarter;
    if (quarter == 1) {
        g_tipOffShownForGame = false;
        g_sbResetScores   = true;
        g_sbPrevAwayScore = 0;
        g_sbPrevHomeScore = 0;
        g_sbPendAwayScore = -1;
        g_sbPendHomeScore = -1;
        g_sbPendAwayAt    = 0.0;
        g_sbPendHomeAt    = 0.0;
        g_insRunSide      = 0;
        g_insRunPts       = 0;
        g_insLastRunFire  = 0;
        g_insAwayLastClk  = -1;
        g_insHomeLastClk  = -1;
        g_insAwayLastQtr  = 0;
        g_insHomeLastQtr  = 0;
        g_insLeadSide     = 0;
        g_insLeadChanges  = 0;
        g_insMaxAwayLead  = 0;
        g_insMaxHomeLead  = 0;
        g_insLastKind     = -1;
        g_insLastAt       = -100.0;
        g_insLastAwayDrt  = -100.0;
        g_insLastHomeDrt  = -100.0;
        g_insBasketsSince = 0;
        g_insNextAutoAt   = 0.0;
        for (int i = 0; i < 4; ++i) { g_qAway[i] = 0; g_qHome[i] = 0; g_qFilled[i] = false; }
        g_prevAwayScore = 0;
        g_prevHomeScore = 0;
    }
    pthread_mutex_unlock(&g_wipeMutex);
    // Show Start-of-Quarter compact banner for Q2, Q3, Q4, OT (skip Q1 — handled by Titlecard + Starting Five + Tip-Off bar)
    if (quarter >= 2) {
        QuarterReportData data{};
        if (CaptureReportSnapshot(quarter, data)) {
            data.isStart = true;
            pthread_mutex_lock(&g_wipeMutex);
            g_eqPendingData = data;
            g_eqPending     = true;
            g_eqDismiss     = false;
            g_lastEqAt      = now;
            pthread_mutex_unlock(&g_wipeMutex);
        }
    }
}

static uintptr_t hooked_QuarterStart(int quarter) {
    LOGI("lineup event: QuarterStart %d", quarter);
    HandleQuarterStartCommon(quarter);
    return g_origQuarterStart ? g_origQuarterStart(quarter) : 0;
}

static uintptr_t hooked_EvtGQuarterStarted(int quarter) {
    LOGI("lineup event: EvtGame_QuarterStarted %d", quarter);
    HandleQuarterStartCommon(quarter);
    return g_origEvtGQuarterStart ? g_origEvtGQuarterStart(quarter) : 0;
}

static EGLBoolean hooked_eglSwapBuffers(EGLDisplay dpy, EGLSurface surface);

static EGLBoolean CallNextSwap(EGLDisplay dpy, EGLSurface surface) {
    EglSwap_t orig = g_orig_swap.load(std::memory_order_acquire);
    if (orig && orig != reinterpret_cast<EglSwap_t>(&hooked_eglSwapBuffers)) {
        return orig(dpy, surface);
    }
    static EglSwap_t s_realSwap = nullptr;
    if (!s_realSwap) {
        void* egl = dlopen("libEGL.so", RTLD_LAZY);
        if (egl) s_realSwap = reinterpret_cast<EglSwap_t>(dlsym(egl, "eglSwapBuffers"));
    }
    return s_realSwap ? s_realSwap(dpy, surface) : EGL_FALSE;
}

static void InitImGui(int width, int height) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));

    ImFontConfig fontCfg;
    fontCfg.FontDataOwnedByAtlas = false;
    fontCfg.OversampleH = 2;
    fontCfg.OversampleV = 2;
    fontCfg.PixelSnapH  = true;

    ImFontConfig displayCfg = fontCfg;
    displayCfg.OversampleH = 2;
    displayCfg.OversampleV = 1;

    ImFont* hudFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_hudFontData),
        static_cast<int>(g_hudFontDataSize),
        64.0f,
        &fontCfg
    );
    if (hudFont) io.FontDefault = hudFont;
    else io.Fonts->AddFontDefault();

    ImFont* narrowFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_narrowFontData),
        static_cast<int>(g_narrowFontDataSize),
        64.0f,
        &fontCfg
    );
    g_wipeNarrowFont = narrowFont ? narrowFont : hudFont;

    g_wipeNameFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_nameFontData), static_cast<int>(g_nameFontDataSize), 128.0f, &displayCfg);

    static const ImWchar kDigitRanges[] = { '0', '9', 0 }; // must outlive the atlas build
    g_wipeDigitFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_digitFontData), static_cast<int>(g_digitFontDataSize), 192.0f, &displayCfg, kDigitRanges);

    g_sbWideFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_eurostileFontData), static_cast<int>(g_eurostileFontDataSize), 96.0f, &displayCfg);
    g_sbCondFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_barlowCondFontData), static_cast<int>(g_barlowCondFontDataSize), 64.0f, &fontCfg);
    g_sbMontFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_montserratBoldFontData), static_cast<int>(g_montserratBoldFontDataSize), 72.0f, &displayCfg);
    g_sbMontItalicFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_montserratItalicFontData), static_cast<int>(g_montserratItalicFontDataSize), 56.0f, &fontCfg);

    // Dedicated 26px crisp UI font tiers (OversampleH=2, OversampleV=2, PixelSnapH=true)
    // Prevents 4x-8.7x bilinear minification blur on small menus, pause_menu, and scorebug footer text.
    g_hudSmallFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_hudFontData), static_cast<int>(g_hudFontDataSize), 26.0f, &fontCfg);
    g_sbWideSmallFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_eurostileFontData), static_cast<int>(g_eurostileFontDataSize), 26.0f, &fontCfg);
    g_sbCondSmallFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_barlowCondFontData), static_cast<int>(g_barlowCondFontDataSize), 26.0f, &fontCfg);
    g_sbMontSmallFont = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(g_montserratBoldFontData), static_cast<int>(g_montserratBoldFontDataSize), 26.0f, &fontCfg);

    ImGui::StyleColorsDark();
    ImGui_ImplOpenGL3_Init("#version 300 es");

    g_imguiInitialized = true;
    LOGI("lightweight libpwipe initialized (%dx%d)", width, height);
}

static void hooked_WipeDraw(void* wipe) {
    if (g_ht.active || g_title.active || g_lineup.active) return;
    g_wipeCalls = g_wipeCalls + 1;
    const double t = MonotonicNowSec();

    pthread_mutex_lock(&g_wipeMutex);
    const double gap = t - g_lastWipeCallSec;
    g_lastWipeCallSec = t;

    if (gap > 0.55) {
        const double sinceIntro = t - g_lastIntroStartSec;
        const LiveScorerData now = CaptureLastScorer();
        const bool sameShot = std::strcmp(now.portraitKey, g_pendingData.portraitKey) == 0 &&
                              now.pts == g_pendingData.pts && now.reb == g_pendingData.reb && now.ast == g_pendingData.ast;
        if (sinceIntro > 1.2 && sinceIntro < 12.0 && sameShot) {
            g_pendingMode = WIPE_MODE_OUTRO_CREST;
            g_lastIntroStartSec = -100.0;
        } else {
            g_pendingMode = WIPE_MODE_INTRO_AND_CARD;
            g_lastIntroStartSec = t;
            g_pendingData = now;
        }
        g_pendingTrigger = true;
    }
    pthread_mutex_unlock(&g_wipeMutex);

    if (!kHideDefaultWipe && g_origWipeDraw) {
        g_origWipeDraw(wipe);
    }
}

static void DrawDebugBar() {
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImFont* font   = ImGui::GetFont();
    const float sh = ImGui::GetIO().DisplaySize.y;
    const float scale = std::clamp(sh / 720.0f, 0.70f, 2.0f);

    char buf[288];
    char tm[48] = "MISS";
    if (g_teamIdx >= 0) std::snprintf(tm, sizeof(tm), "OK idx=%d", g_teamIdx);
    std::snprintf(buf, sizeof(buf),
        "PWipe | Sc:%s Tm:%s | %s | %s | L:%s",
        g_foundScorer ? "OK" : "NO",
        g_foundTeam ? tm : "NO",
        g_lastImgStatus,
        g_dbgScorer,
        g_lineupSource
    );

    const float fs = 14.0f * scale;
    ImVec2 sz = font->CalcTextSizeA(fs, FLT_MAX, 0.0f, buf);
    const float x = 14.0f * scale;
    const float y = sh - sz.y - 14.0f * scale;
    dl->AddRectFilled(
        ImVec2(x - 6.0f * scale, y - 4.0f * scale),
        ImVec2(x + sz.x + 8.0f * scale, y + sz.y + 4.0f * scale),
        IM_COL32(0, 0, 0, 190),
        4.0f * scale
    );
    dl->AddText(font, fs, ImVec2(x, y), IM_COL32(0, 230, 118, 255), buf);
}

static EGLBoolean hooked_eglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
    static thread_local bool t_inSwap = false;
    if (t_inSwap) {
        return CallNextSwap(dpy, surface);
    }
    t_inSwap = true;
    g_eglFrames = g_eglFrames + 1;
    PauseMenu_RunQueued(); // before any g_wipeMutex use: game hooks it triggers lock it

    pthread_mutex_lock(&g_wipeMutex);
    const double   monoNow        = MonotonicNowSec();
    const bool     gameWipeActive = (monoNow - g_lastWipeCallSec) < 0.22;
    const bool     inWipeReplay   = (g_lastIntroStartSec > 0.0 && (monoNow - g_lastIntroStartSec) < 12.0);
    const bool     sbWipeHold     = inWipeReplay || (monoNow - g_lastWipeCallSec) < 0.90;
    bool           doTrigger      = g_pendingTrigger;
    int            mode           = g_pendingMode;
    LiveScorerData snap           = g_pendingData;
    g_pendingTrigger = false;
    const bool sceneReady = !g_crowdReady || g_crowdReady() || (monoNow >= g_titleBarDelayUntil);
    if (g_titleDismiss) { TipOff_Dismiss(); g_titlePending = false; g_titleBarDelayUntil = 0.0; }
    if (g_titlePending && g_imguiInitialized && sceneReady) {
        if (g_cfg.tipOffBar && !g_tipOffShownForGame) {
            TipOff_Trigger(g_lineupData); // Unified 1:1 Broadcast Rig (replaces old Title Card + Player Matchup)
        } else if (!g_tipOffShownForGame) {
            g_tipOffShownForGame = true;
        }
        g_titlePending = false;
        g_titleBarDelayUntil = 0.0;
    }
    g_titleDismiss = false;
    if (g_tipOffPending && !g_titlePending && !g_tipoff.active) {
        g_tipOffPending = false;
    }
    g_tipOffDismiss = false;
    if (g_lineupDismiss) Lineup_Dismiss();
    const bool pregameBusy = g_titlePending || g_tipoff.active || g_tipOffPending || g_title.active;
    if (g_lineupPending && g_imguiInitialized && !pregameBusy && g_tipOffShownForGame && !g_lineupShownForGame) {
        g_lineupShownForGame = true;
        g_lineupPending = false;
        if (g_cfg.lineup) Lineup_Trigger(g_lineupData, g_lineupEarly);
    }
    g_lineupDismiss = false;
    if (g_eqDismiss) EndQuarter_Dismiss();
    if (g_eqPending && g_imguiInitialized) {
        if (!g_eqPendingData.isStart && g_wipe.active) {
            g_eqWaitForWipe = true; // hold EOQ until Player Wipe finishes so it fills the bench huddle gap
        } else {
            HtTrace("EndQuarter_Trigger q=%d isStart=%d %d-%d", g_eqPendingData.quarter, (int)g_eqPendingData.isStart, g_eqPendingData.away.score, g_eqPendingData.home.score);
            EndQuarter_Trigger(g_eqPendingData);
            g_eqPending = false;
            g_eqWaitForWipe = false;
        }
    }
    g_eqDismiss = false;
    if (g_htDismiss) {
        Halftime_Dismiss();
        g_htDelayArmed = false;
    }
    if (g_htDelayArmed && g_imguiInitialized && monoNow >= g_htDelayUntil) {
        g_htDelayArmed = false;
        if (g_htCachedValid) {
            g_htPendingData = g_htCachedData;
            g_htPending     = true;
        }
    }
    if (g_htPending && g_imguiInitialized) {
        if (g_eq.active) EndQuarter_Dismiss();
        int aFga = 0, aTpa = 0, hFga = 0, hTpa = 0;
        if (g_getAwayTeam) ReadTeamShootingAttempts(g_getAwayTeam(), aFga, aTpa);
        if (g_getHomeTeam) ReadTeamShootingAttempts(g_getHomeTeam(), hFga, hTpa);
        g_htAwayFga = aFga; g_htHomeFga = hFga;
        HtTrace("Halftime_Trigger active=1 %d-%d fga=%d/%d", g_htPendingData.away.score, g_htPendingData.home.score, g_htAwayFga, g_htHomeFga);
        Halftime_Trigger(g_htPendingData, g_htAwayFga, g_htHomeFga);
    }
    if (g_imguiInitialized) g_htPending = false;
    g_htDismiss = false;
    const bool titleWaiting  = g_titlePending;
    const bool lineupWaiting = g_lineupPending;
    const bool eqWaiting     = g_eqPending;
    const bool htWaiting     = g_htPending;
    if (g_sbInGameSet) { g_sb.inGame = g_sbPendingInGame; g_sbInGameSet = false; }
    if (g_sbPausedSet)   { g_sb.isPaused = g_sbPendingPaused; g_sbPausedSet = false; }
    if (g_sbQtrBreakSet) { g_sb.inQuarterBreak = g_sbPendingQtrBrk; g_sbQtrBreakSet = false; }
    if (g_sbPendingQtr > 0) { g_sb.quarter = g_sbPendingQtr; g_sbPendingQtr = 0; }
    if (g_sbPendingClock >= 0) { g_sb.clockSec = g_sbPendingClock; g_sb.hasClock = true; g_sbPendingClock = -1; }
    if (g_sbPendingShot >= 0)  { g_sb.shotClock = g_sbPendingShot; g_sb.hasShotClock = true; g_sbPendingShot = -1; }
    PendingSbSubEvt localSubs[4];
    int localSubCnt = 0;
    for (int qi = 0; qi < g_sbSubQueueCnt && qi < 4; ++qi) localSubs[localSubCnt++] = g_sbSubQueue[qi];
    g_sbSubQueueCnt = 0;
    const bool doSbPill      = g_sbPillPending;
    const SbPillMode sbPMode = g_sbPendingPillMode;
    char sbPTxt[64];
    std::snprintf(sbPTxt, sizeof(sbPTxt), "%s", g_sbPendingPillTxt);
    const double sbPDur      = g_sbPendingPillDur;
    g_sbPillPending = false;
    const bool doSbToast         = g_sbToastPending;
    const bool sbTIsFoul         = g_sbToastIsFoul;
    const bool sbTInBonus        = g_sbToastInBonus;
    char sbTLabel[48]; std::snprintf(sbTLabel, sizeof(sbTLabel), "%s", g_sbToastLabel);
    char sbTBadge[12]; std::snprintf(sbTBadge, sizeof(sbTBadge), "%s", g_sbToastBadge);
    const double sbTDur          = g_sbToastDur;
    const int sbTPF              = g_sbToastPF;
    const int sbTTF              = g_sbToastTF;
    const int sbTSide            = g_sbToastSide;
    const ImU32 sbTCol           = g_sbToastTeamCol;
    const SbPlayerSlot sbTPlayer = g_sbToastPlayer;
    g_sbToastPending = false;
    const bool doSbToDismiss = g_sbTimeoutDismiss;
    g_sbTimeoutDismiss = false;
    const bool doSbToastDismiss = g_sbToastDismiss;
    g_sbToastDismiss = false;
    pthread_mutex_unlock(&g_wipeMutex);

    if (!g_cfgLoaded.exchange(true, std::memory_order_acq_rel)) {
        ModCfg_Load();
    }

    // Only Draw() retires an overlay, so a switched-off one must be dismissed here
    if (!g_cfg.tipOffBar)  TipOff_Dismiss();
    if (!g_cfg.lineup)     Lineup_Dismiss();
    if (!g_cfg.halftime)   Halftime_Dismiss();
    if (!g_cfg.qtrBanners) EndQuarter_Dismiss();
    if (!g_cfg.playerWipe) Wipe_Dismiss();

    // Safety reset: never leave g_pauseSubScreenActive stuck once live gameplay resumes
    if (g_pauseSubScreenActive && g_sb.inGame && !g_sb.isPaused && g_pauseIsMain && g_pauseIsMain()) {
        g_pauseSubScreenActive = false;
    }
    // Auto-dismiss any lingering pregame overlay once Q1 live clock is actively ticking (any quarter length)
    const bool q1LiveTicking = g_sb.inGame && !g_sb.isPaused && g_sb.quarter == 1 &&
                               g_sb.hasClock && g_sbLastClockTickAt > 0.0 && g_sb.clockSec > 0;
    if (q1LiveTicking) {
        if (g_tipoff.active) TipOff_Dismiss();
        if (g_lineup.active) Lineup_Dismiss();
        if (g_title.active)  TitleCard_Dismiss();
    }
    // Unified pregame chain: 1:1 Broadcast Rig (TipOff) -> STARTING 5 (Lineup)
    const bool inPregameNow = g_tipoff.finished &&
                              (g_refInPregame ? g_refInPregame() : !q1LiveTicking);
    if (g_tipoff.finished && !q1LiveTicking && inPregameNow && !g_ht.active && !g_eq.active) {
        g_tipOffShownForGame = true;
        if (!g_lineupShownForGame) {
            g_lineupShownForGame = true;
            g_lineupPending      = false;
            if (g_cfg.lineup) Lineup_Trigger(g_lineupData, false);
        }
    }
    g_tipoff.finished = false;
    g_title.finished  = false;
    g_lineup.finished = false;

    ModHub_LoadCfg();
    const bool allowGear = g_modHub.showGear && !g_modHub.open && !QuitDialogUp() && (g_sb.isPaused || !g_sb.inGame) && !g_title.active && !g_lineup.active && !g_tipoff.active && !g_ht.active && !g_eq.active;
    const bool replay = IsAnyReplayActive();
    const bool allowPill = !replay && g_cfg.subMenu && g_sb.inGame && !g_sb.isPaused && !g_pauseSubScreenActive && !g_sb.inQuarterBreak && !g_title.active && !g_lineup.active && !g_tipoff.active && !g_ht.active && !g_eq.active;
    const bool sbWantDraw = !replay && g_cfg.scorebug && g_sb.inGame && !g_sb.isPaused && !g_pauseSubScreenActive && !g_sb.inQuarterBreak && !g_title.active && !g_lineup.active && !g_tipoff.active && !g_ht.active && !g_eq.active && !g_wipe.active && !sbWipeHold;
    if (!g_commonDrawPatched && !g_draw2DPatched && !kDebugMode && !doTrigger && !g_wipe.active && !g_title.active && !titleWaiting && !g_lineup.active && !lineupWaiting &&
        !g_tipoff.active && !g_eq.active && !eqWaiting && !g_ht.active && !htWaiting && !sbWantDraw &&
        !allowGear && !allowPill && !g_modMenu.open && !g_modHub.open && !g_subMenu.open) {
        EGLBoolean ok = CallNextSwap(dpy, surface);
        t_inSwap = false;
        return ok;
    }

    EGLint w = 0, h = 0;
    eglQuerySurface(dpy, surface, EGL_WIDTH, &w);
    eglQuerySurface(dpy, surface, EGL_HEIGHT, &h);

    if (w > 0 && h > 0) {
        if (!g_imguiInitialized) InitImGui(w, h);

        ImGui::GetIO().DisplaySize = ImVec2(static_cast<float>(w), static_cast<float>(h));
        ImGui_ImplOpenGL3_NewFrame();
        // No platform backend sets DeltaTime, so timers would count frames (1/60 each).
        static double s_lastFrameAt = 0.0;
        ImGui::GetIO().DeltaTime = std::clamp(static_cast<float>(monoNow - s_lastFrameAt), 0.0001f, 0.1f);
        s_lastFrameAt = monoNow;
        ImGui::NewFrame();

        if (doTrigger && g_cfg.playerWipe) {
            g_lastWipeAt = ImGui::GetTime();
            const double dur = (mode == WIPE_MODE_OUTRO_CREST) ? 0.90 : 1.45;
            Wipe_Trigger(
                static_cast<WipeMode>(mode),
                snap.firstName,
                snap.lastName,
                snap.teamName,
                snap.posNum,
                snap.pts,
                snap.reb,
                snap.ast,
                snap.portraitKey,
                snap.logoKey,
                snap.primaryColor,
                snap.secondaryColor,
                dur
            );
        }

        // Update & draw Prime-style Scorebug underneath fullscreen wipes/reports
        g_sb.suppressHud = replay || g_pauseSubScreenActive || g_sb.isPaused || g_sb.inQuarterBreak || g_title.active || g_lineup.active || g_tipoff.active || g_ht.active || g_eq.active || g_wipe.active || sbWipeHold;
        if (g_sb.inGame) {
            for (int qi = 0; qi < localSubCnt; ++qi) Scorebug_TriggerSub(localSubs[qi].isAway, localSubs[qi].inP, localSubs[qi].outP);
            if (doSbToDismiss) Scorebug_DismissTimeoutPill();
    if (doSbToastDismiss) Scorebug_DismissToast();
    if (g_sbResetScores) {
        g_sbResetScores   = false;
        g_sb.away.score   = 0;
        g_sb.home.score   = 0;
        g_sbPrevAwayScore = 0;
        g_sbPrevHomeScore = 0;
        g_sbPendAwayScore = -1;
        g_sbPendHomeScore = -1;
    }
            if (doSbPill) Scorebug_TriggerPill(sbPMode, sbPTxt, sbPDur);
            if (doSbToast) {
                if (sbTIsFoul) Scorebug_TriggerFoulToast(sbTLabel, sbTBadge, sbTPlayer, sbTPF, sbTTF, sbTInBonus, sbTCol, sbTDur, sbTSide);
                else           Scorebug_TriggerViolToast(sbTLabel, sbTDur, sbTSide);
            }
            // Tighten polling in the final 5 seconds so shot clock stays responsive with zero lag
            const bool scUrgent = g_sb.hasShotClock && g_sb.shotClock <= 5;
            const double scPollGap = scUrgent ? 0.05 : 0.12;
            const double scEvtHold = scUrgent ? 0.25 : 0.60;
            if (g_getShotClock && (monoNow - g_sbLastShotClkAt) >= scPollGap &&
                (monoNow - g_sbLastShotEvtAt) >= scEvtHold) {
                g_sbLastShotClkAt = monoNow;
                const float scf = g_getShotClock();
                if (scf >= 0.0f && scf <= 35.0f) {
                    const int scCeil = static_cast<int>(std::ceil(scf));
                    if (!(scCeil == 0 && g_sb.shotClock > 2)) {
                        g_sb.shotClock = scCeil;
                        g_sb.shotClockF = scf;
                        g_sb.hasShotClock = true;
                    }
                }
            }
            if (g_getAwayScore && g_getHomeScore && monoNow - g_sbLastScoreAt >= 0.08) {
                g_sbLastScoreAt = monoNow;
                const int aNow = g_getAwayScore();
                const int hNow = g_getHomeScore();
                auto formatClk = [](int sec, char* out, size_t cap) {
                    if (sec < 0) { std::snprintf(out, cap, "--:--"); return; }
                    std::snprintf(out, cap, "%d:%02d", sec / 60, sec % 60);
                };
                auto maybeShowScorerBio = [&](bool isAway, int ptsAdded) {
                    // Update pure-math run & last-score clock trackers
                    const int side = isAway ? 1 : 2;
                    if (g_insRunSide == side) g_insRunPts += ptsAdded;
                    else { g_insRunSide = side; g_insRunPts = ptsAdded; g_insLastRunFire = 0; }
                    if (g_sb.hasClock) {
                        if (isAway) { g_insAwayLastClk = g_sb.clockSec; g_insAwayLastQtr = g_sb.quarter; }
                        else        { g_insHomeLastClk = g_sb.clockSec; g_insHomeLastQtr = g_sb.quarter; }
                    }
                    const int diff = g_sb.away.score - g_sb.home.score;
                    if (diff > 0) {
                        if (g_insLeadSide == 2) g_insLeadChanges++;
                        g_insLeadSide = 1;
                        if (diff > g_insMaxAwayLead) g_insMaxAwayLead = diff;
                    } else if (diff < 0) {
                        if (g_insLeadSide == 1) g_insLeadChanges++;
                        g_insLeadSide = 2;
                        if (-diff > g_insMaxHomeLead) g_insMaxHomeLead = -diff;
                    }

                    const SbTeamInfo& tm = isAway ? g_sb.away : g_sb.home;
                    const ImU32 gold = IM_COL32(245, 197, 24, 255);

                    // Priority trigger 1: Scoring Run (8-0+, 10-0+, 12-0+, ...)
                    if (g_insRunPts >= 6 && g_insRunPts >= g_insLastRunFire + 2) {
                        g_insLastRunFire = g_insRunPts;
                        g_insLastAt      = monoNow;
                        g_insBasketsSince = 0;
                        char l1[64], l2[64];
                        char rHdr[48];
                        std::snprintf(rHdr, sizeof(rHdr), "%s ON A RUN", tm.abbrev[0] ? tm.abbrev : "TEAM");
                        std::snprintf(l1, sizeof(l1), "%d-0", g_insRunPts);
                        std::snprintf(l2, sizeof(l2), "UNANSWERED");
                        Scorebug_TriggerInsight(isAway, rHdr, tm.abbrev, l1, l2, gold, nullptr, 4.2);
                        return;
                    }

                    // Cooldown gate: rotate cleanly every ~20s or 2+ baskets (no repetitive spam)
                    g_insBasketsSince++;
                    if (g_sb.drawerMode != SB_DRAWER_NONE) return;
                    if ((monoNow - g_insLastAt) < 7.0 && g_insBasketsSince < 1) return;

                    // Rotate through insight deck without repeating the exact same card back-to-back
                    const int pick = (g_insLastKind + 1 + (static_cast<int>(monoNow * 10.0) % 5)) % 6;
                    g_insLastKind = pick;
                    g_insLastAt = monoNow;
                    g_insBasketsSince = 0;

                    if (pick == 0 || pick == 1) {
                        // Classic scorer stats card (portrait + PTS/REB/AST/+/-)
                        if (g_getLastScorer) {
                            void* sc = g_getLastScorer();
                            if (IsPlausiblePtr(sc)) {
                                SbPlayerSlot bio{};
                                FillSbPlayerSlot(sc, bio);
                                if (bio.valid) { Scorebug_TriggerBio(isAway, bio); return; }
                            }
                        }
                    }
                    if (pick == 2) {
                        // Scoring drought check on opponent
                        const bool oppAway = !isAway;
                        const int oppLastClk = oppAway ? g_insAwayLastClk : g_insHomeLastClk;
                        const int oppLastQtr = oppAway ? g_insAwayLastQtr : g_insHomeLastQtr;
                        const SbTeamInfo& opp = oppAway ? g_sb.away : g_sb.home;
                        if (g_sb.hasClock && oppLastClk >= 0 && oppLastQtr == g_sb.quarter && oppLastClk - g_sb.clockSec >= 90) {
                            const int dry = oppLastClk - g_sb.clockSec;
                            char l1[64], l2[64], cNow[16], cLast[16];
                            formatClk(dry, cNow, sizeof(cNow));
                            formatClk(oppLastClk, cLast, sizeof(cLast));
                            std::snprintf(l1, sizeof(l1), "NO PTS: %s", cNow);
                            std::snprintf(l2, sizeof(l2), "%s LAST PTS AT %s", opp.abbrev, cLast);
                            Scorebug_TriggerInsight(oppAway, "SCORING DROUGHT", opp.abbrev, l1, l2, IM_COL32(251, 146, 60, 255), nullptr, 4.0);
                            return;
                        }
                    }
                    if (pick == 3) {
                        // Lead tracker / largest lead
                        char l1[64], l2[64];
                        if (g_insLeadSide == 0) std::snprintf(l1, sizeof(l1), "TIE GAME");
                        else if (g_insLeadChanges > 0) std::snprintf(l1, sizeof(l1), "LEAD CHANGES: %d", g_insLeadChanges);
                        else std::snprintf(l1, sizeof(l1), "CURRENT LEAD: %s +%d", (g_sb.away.score >= g_sb.home.score) ? g_sb.away.abbrev : g_sb.home.abbrev, std::abs(g_sb.away.score - g_sb.home.score));
                        const int bigLead = std::max(g_insMaxAwayLead, g_insMaxHomeLead);
                        const char* bigTm = (g_insMaxAwayLead >= g_insMaxHomeLead) ? g_sb.away.abbrev : g_sb.home.abbrev;
                        std::snprintf(l2, sizeof(l2), "LARGEST LEAD: %s +%d", bigTm, bigLead);
                        Scorebug_TriggerInsight(isAway, "GAME FLOW", tm.abbrev, l1, l2, gold, nullptr, 4.0);
                        return;
                    }
                    if (pick == 4) {
                        // Quarter scoreline
                        const int qIdx = std::clamp(g_sb.quarter - 1, 0, 3);
                        int prevA = 0, prevH = 0;
                        bool prevOk = true;
                        for (int qi = 0; qi < qIdx; ++qi) {
                            if (g_qFilled[qi]) { prevA += g_qAway[qi]; prevH += g_qHome[qi]; }
                            else prevOk = false;
                        }
                        const int qA = g_qFilled[qIdx] ? g_qAway[qIdx] : (prevOk ? std::max(0, g_sb.away.score - prevA) : g_sb.away.score);
                        const int qH = g_qFilled[qIdx] ? g_qHome[qIdx] : (prevOk ? std::max(0, g_sb.home.score - prevH) : g_sb.home.score);
                        char hdr[48], l1[64], l2[64];
                        if (prevOk || qIdx == 0) std::snprintf(hdr, sizeof(hdr), "Q%d SCORE", g_sb.quarter);
                        else                     std::snprintf(hdr, sizeof(hdr), "GAME SCORE");
                        std::snprintf(l1, sizeof(l1), "%s %d - %d %s", g_sb.away.abbrev, qA, qH, g_sb.home.abbrev);
                        std::snprintf(l2, sizeof(l2), "TEAM FOULS: %s %d  |  %s %d",
                                      g_sb.away.abbrev, g_sb.away.fouls, g_sb.home.abbrev, g_sb.home.fouls);
                        Scorebug_TriggerInsight(isAway, hdr, tm.abbrev, l1, l2, IM_COL32(125, 211, 252, 255), nullptr, 4.0);
                        return;
                    }
                    // Fallback / pick == 5: Live team shooting & box stats via Halftime box getters
                    const void* tmPtr = isAway ? (g_getAwayTeam ? g_getAwayTeam() : nullptr)
                                               : (g_getHomeTeam ? g_getHomeTeam() : nullptr);
                    ReportTeamStats ts{};
                    if (tmPtr && ReadTeamBoxScore(tmPtr, tm.score, ts)) {
                        int tmFga = 0, tmTpa = 0;
                        ReadTeamShootingAttempts(tmPtr, tmFga, tmTpa);
                        Scorebug_TriggerTeamTotals(isAway, tm.abbrev, tm.score, ts.fgm, tmFga, ts.tpm, tmTpa, 4.2);
                        return;
                    }
                    if (g_getLastScorer) {
                        void* sc = g_getLastScorer();
                        if (IsPlausiblePtr(sc)) {
                            SbPlayerSlot bio{};
                            FillSbPlayerSlot(sc, bio);
                            if (bio.valid) Scorebug_TriggerBio(isAway, bio);
                        }
                    }
                };
                auto applyScoreDebounced = [&](int rawVal, int& prevVal, int& dstScore,
                                               int& pendVal, double& pendAt, int side, bool isAway) {
                    if (rawVal < 0 || rawVal >= 300) return;
                    if (prevVal < 0) {
                        dstScore = rawVal;
                        prevVal  = rawVal;
                        pendVal  = -1;
                        return;
                    }
                    if (rawVal == prevVal) {
                        pendVal = -1;
                        return;
                    }
                    if (rawVal != pendVal) {
                        pendVal = rawVal;
                        pendAt  = monoNow;
                        return;
                    }
                    // Reject transient spikes to 0 when game is already scored, and confirm changes
                    const bool isFreshGame = (g_sb.quarter == 1 && (g_title.active || g_lineup.active || g_tipoff.active || !g_sb.hasClock || g_sb.clockSec >= 55));
                    const double holdNeed = (rawVal == 0 && prevVal > 0 && !isFreshGame) ? 0.65 : (isFreshGame ? 0.0 : 0.24);
                    if ((monoNow - pendAt) < holdNeed) return;
                    if (rawVal > prevVal && rawVal - prevVal <= 4) {
                        const int delta = rawVal - prevVal;
                        Scorebug_TriggerBurst(side, delta, prevVal);
                        maybeShowScorerBio(isAway, delta);
                    }
                    dstScore = rawVal;
                    prevVal  = rawVal;
                    pendVal  = -1;
                };
                applyScoreDebounced(aNow, g_sbPrevAwayScore, g_sb.away.score,
                                    g_sbPendAwayScore, g_sbPendAwayAt, 1, true);
                applyScoreDebounced(hNow, g_sbPrevHomeScore, g_sb.home.score,
                                    g_sbPendHomeScore, g_sbPendHomeAt, 2, false);
            }
            if (monoNow - g_sbLastRefreshAt >= 0.50) {
                g_sbLastRefreshAt = monoNow;
                if (g_getPeriodAndTime) {
                    int liveQ = 0;
                    float liveT = -1.0f;
                    g_getPeriodAndTime(&liveQ, &liveT);
                    if (liveQ >= 1 && liveQ <= 12) g_sb.quarter = liveQ;
                    if (!g_sb.hasClock && liveT >= 0.0f && liveT <= 900.0f) {
                        g_sb.clockSec = static_cast<int>(liveT + 0.5f);
                        g_sb.hasClock = true;
                    }
                }
                const void* curAway = g_getAwayTeam ? g_getAwayTeam() : nullptr;
                const void* curHome = g_getHomeTeam ? g_getHomeTeam() : nullptr;
                if (!IsPlausiblePtr(curAway) || !IsMapped(curAway, 0xe2) ||
                    !IsPlausiblePtr(curHome) || !IsMapped(curHome, 0xe2)) {
                    g_sb.inGame = false;
                } else {
                    RefreshSbTeamInfo(curAway, g_sb.away, false);
                    RefreshSbTeamInfo(curHome, g_sb.home, true);
                    g_sbAwayFoulsAtom.store(g_sb.away.fouls, std::memory_order_relaxed);
                    g_sbHomeFoulsAtom.store(g_sb.home.fouls, std::memory_order_relaxed);
                    // Hide promptly in menus/loading screens (~12s idle), while extending to ~24s
                    // ONLY during an active foul / free-throw sequence so FT setups never flicker off
                    const bool inFtGrace = (g_sb.hasClock && g_sb.clockSec > 0 && (monoNow - g_sbLastFoulEvtAt) < 24.0);
                    const double idleLimit = inFtGrace ? 24.0 : 12.0;
                    if (!g_sb.isPaused && !g_sb.inQuarterBreak && g_sbLastClockTickAt > 0.0 &&
                        (monoNow - g_sbLastClockTickAt) > idleLimit) {
                        g_sb.inGame = false;
                        g_insNextAutoAt = 0.0;
                    }
                }
            }
            // Random-time Broadcast Insight flyouts during live play even without a made basket
            if (g_cfg.insights && !g_sb.suppressHud && !g_sb.isPaused && !g_sb.inQuarterBreak &&
                g_sb.hasClock && g_sb.clockSec > 0 && g_sb.drawerMode == SB_DRAWER_NONE) {
                if (g_insNextAutoAt <= 0.0) {
                    const uint32_t seed = static_cast<uint32_t>(monoNow * 1000.0) ^
                                          static_cast<uint32_t>(g_sb.clockSec * 131 + g_sb.away.score * 17 + g_sb.home.score * 31);
                    g_insNextAutoAt = monoNow + 9.0 + static_cast<double>(seed % 6);
                } else if (monoNow >= g_insNextAutoAt && (monoNow - g_insLastAt) >= 7.0) {
                    const uint32_t seed = static_cast<uint32_t>(monoNow * 997.0) ^
                                          static_cast<uint32_t>(g_sb.clockSec * 53 + g_sb.away.score * 13 + g_sb.home.score * 29);
                    g_insNextAutoAt = monoNow + 10.0 + static_cast<double>(seed % 7);
                    const bool pickAway = ((seed >> 4) & 1u) != 0;
                    const SbTeamInfo& tm = pickAway ? g_sb.away : g_sb.home;
                    const ImU32 gold = IM_COL32(245, 197, 24, 255);
                    int kind = static_cast<int>(seed % 4);
                    if (kind == g_insLastKind) kind = (kind + 1) % 4;
                    g_insLastKind = kind;
                    g_insLastAt = monoNow;
                    g_insBasketsSince = 0;

                    auto fmtClk = [](int sec, char* out, size_t cap) {
                        if (sec < 0) { std::snprintf(out, cap, "--:--"); return; }
                        std::snprintf(out, cap, "%d:%02d", sec / 60, sec % 60);
                    };

                    bool fired = false;
                    // 0: Scoring Drought (if either team has gone 60s+ scoreless in this quarter)
                    if (!fired && kind == 0) {
                        const bool checkAwayFirst = pickAway;
                        for (int t = 0; t < 2 && !fired; ++t) {
                            const bool sideA = (t == 0) ? checkAwayFirst : !checkAwayFirst;
                            const int lastClk = sideA ? g_insAwayLastClk : g_insHomeLastClk;
                            const int lastQtr = sideA ? g_insAwayLastQtr : g_insHomeLastQtr;
                            const SbTeamInfo& opp = sideA ? g_sb.away : g_sb.home;
                            if (lastClk >= 0 && lastQtr == g_sb.quarter && lastClk - g_sb.clockSec >= 60) {
                                char l1[64], l2[64], cDry[16], cLast[16];
                                fmtClk(lastClk - g_sb.clockSec, cDry, sizeof(cDry));
                                fmtClk(lastClk, cLast, sizeof(cLast));
                                std::snprintf(l1, sizeof(l1), "NO PTS: %s", cDry);
                                std::snprintf(l2, sizeof(l2), "%s LAST PTS AT %s", opp.abbrev, cLast);
                                Scorebug_TriggerInsight(sideA, "SCORING DROUGHT", opp.abbrev, l1, l2, IM_COL32(251, 146, 60, 255), nullptr, 4.0);
                                fired = true;
                            }
                        }
                    }
                    // 1: Team Stats (FGM / 3PM / FTM / AST / REB / STL / TO)
                    if (!fired && (kind == 1 || kind == 0)) {
                        const void* tmPtr = pickAway ? (g_getAwayTeam ? g_getAwayTeam() : nullptr)
                                                     : (g_getHomeTeam ? g_getHomeTeam() : nullptr);
                        ReportTeamStats ts{};
                        if (tmPtr && ReadTeamBoxScore(tmPtr, tm.score, ts)) {
                            int tmFga = 0, tmTpa = 0;
                            ReadTeamShootingAttempts(tmPtr, tmFga, tmTpa);
                            Scorebug_TriggerTeamTotals(pickAway, tm.abbrev, tm.score, ts.fgm, tmFga, ts.tpm, tmTpa, 4.2);
                            fired = true;
                        }
                    }
                    // 2: Game Flow / Lead Tracker
                    if (!fired && kind == 2) {
                        char l1[64], l2[64];
                        const int sDiff = g_sb.away.score - g_sb.home.score;
                        if (std::abs(sDiff) >= 8) {
                            const bool trailAway = (sDiff < 0);
                            const SbTeamInfo& tr = trailAway ? g_sb.away : g_sb.home;
                            char trHdr[48];
                            std::snprintf(trHdr, sizeof(trHdr), "%s TRAILING", tr.abbrev[0] ? tr.abbrev : "TEAM");
                            std::snprintf(l1, sizeof(l1), "BY %d", std::abs(sDiff));
                            std::snprintf(l2, sizeof(l2), "DEFICIT");
                            Scorebug_TriggerInsight(trailAway, trHdr, tr.abbrev, l1, l2, gold, nullptr, 4.2);
                        } else {
                            if (g_insLeadSide == 0) std::snprintf(l1, sizeof(l1), "TIE GAME");
                            else if (g_insLeadChanges > 0) std::snprintf(l1, sizeof(l1), "LEAD CHANGES: %d", g_insLeadChanges);
                            else std::snprintf(l1, sizeof(l1), "CURRENT LEAD: %s +%d", (sDiff >= 0) ? g_sb.away.abbrev : g_sb.home.abbrev, std::abs(sDiff));
                            const int bigLead = std::max(g_insMaxAwayLead, g_insMaxHomeLead);
                            const char* bigTm = (g_insMaxAwayLead >= g_insMaxHomeLead) ? g_sb.away.abbrev : g_sb.home.abbrev;
                            std::snprintf(l2, sizeof(l2), "LARGEST LEAD: %s +%d", bigTm, bigLead);
                            Scorebug_TriggerInsight(pickAway, "GAME FLOW", tm.abbrev, l1, l2, gold, nullptr, 4.0);
                        }
                        fired = true;
                    }
                    // 2.5: Association / Playoff Team Info & Last Game Result
                    static int s_assocInsFlip = 0;
                    if (!fired && g_assoc.valid && ((++s_assocInsFlip & 1) == 0)) {
                        const SbAssocTeam& at = pickAway ? g_assoc.away : g_assoc.home;
                        if (at.summaryLine[0] || at.lastGame[0]) {
                            char l1[64], l2[64];
                            if (at.lastGame[0] && at.l5Ppg > 0.0f) {
                                std::snprintf(l1, sizeof(l1), "LAST GAME: %s", at.lastGame);
                                std::snprintf(l2, sizeof(l2), "L5 AVG: %.1f PPG  |  %.1f OPP  (%d-%d)",
                                              at.l5Ppg, at.l5OppPpg, at.l5W, at.l5L);
                                Scorebug_TriggerInsight(pickAway, g_assoc.isPlayoff ? "PLAYOFF FORM" : "TEAM FORM",
                                                        tm.abbrev, l1, l2, gold, nullptr, 4.6);
                                fired = true;
                            } else if (at.summaryLine[0]) {
                                std::snprintf(l1, sizeof(l1), "%s", at.summaryLine);
                                std::snprintf(l2, sizeof(l2), "%s", g_assoc.footerBanner[0] ? g_assoc.footerBanner : "ASSOCIATION");
                                Scorebug_TriggerInsight(pickAway, g_assoc.isPlayoff ? "PLAYOFFS" : "STANDINGS",
                                                        tm.abbrev, l1, l2, gold, nullptr, 4.6);
                                fired = true;
                            }
                        }
                    }
                    // 3 / fallback: Quarter Pace & Team Fouls
                    if (!fired) {
                        const int qIdx = std::clamp(g_sb.quarter - 1, 0, 3);
                        int prevA = 0, prevH = 0;
                        bool prevOk = true;
                        for (int qi = 0; qi < qIdx; ++qi) {
                            if (g_qFilled[qi]) { prevA += g_qAway[qi]; prevH += g_qHome[qi]; }
                            else prevOk = false;
                        }
                        const int qA = g_qFilled[qIdx] ? g_qAway[qIdx] : (prevOk ? std::max(0, g_sb.away.score - prevA) : g_sb.away.score);
                        const int qH = g_qFilled[qIdx] ? g_qHome[qIdx] : (prevOk ? std::max(0, g_sb.home.score - prevH) : g_sb.home.score);
                        char hdr[48], l1[64], l2[64];
                        if (prevOk || qIdx == 0) std::snprintf(hdr, sizeof(hdr), "Q%d SCORE", g_sb.quarter);
                        else                     std::snprintf(hdr, sizeof(hdr), "GAME SCORE");
                        std::snprintf(l1, sizeof(l1), "%s %d - %d %s", g_sb.away.abbrev, qA, qH, g_sb.home.abbrev);
                        std::snprintf(l2, sizeof(l2), "TEAM FOULS: %s %d  |  %s %d",
                                      g_sb.away.abbrev, g_sb.away.fouls, g_sb.home.abbrev, g_sb.home.fouls);
                        Scorebug_TriggerInsight(pickAway, hdr, tm.abbrev, l1, l2, IM_COL32(125, 211, 252, 255), nullptr, 4.0);
                    }
                }
            }
            if (g_subMenu.open) Scorebug_DismissToast();
            if (!g_sb.suppressHud && g_cfg.scorebug) Scorebug_Draw();
        }
        if (g_cfg.lineup)     Lineup_Draw();
        if (g_sb.inGame || g_tipoff.active) UpdateAssocState(ImGui::GetTime());
        if (g_cfg.tipOffBar)  TipOff_Draw();
        SubMenu_FlushPendingWhistleSub();
        g_sb.style = static_cast<ScorebugStyle>(std::clamp(g_cfg.scorebugStyle, 0, 4));
        g_sb.pos   = std::clamp(g_modHub.scorebugPos, 0, 5);
        if (g_htOutroPending && g_imguiInitialized) {
            g_htOutroPending = false;
            Halftime_TriggerOutro();
        }
        if (g_cfg.halftime)   Halftime_Draw();
        if (g_cfg.halftime)   Halftime_DrawOutro();
        if (g_cfg.qtrBanners) EndQuarter_Draw();
        if (g_cfg.playerWipe) Wipe_Draw(gameWipeActive);
        {
            const SbTeamInfo& subTm = (g_subMenu.teamIdx == 1) ? g_sb.away : g_sb.home;
            const CachedTexture subLogo = (g_subMenu.open && subTm.logoKey[0])
                ? Wipe_GetTexture(kLogoDir, kLogoDirAlt, subTm.logoKey, "logo")
                : CachedTexture{};
            const bool onStockSubScreen = g_pauseSubScreenActive && g_pauseIsMain && !g_pauseIsMain();
            const bool hideStockPause = g_cfg.pauseMenu && g_sb.isPaused && !g_pauseMenu.dismissed && !onStockSubScreen && g_dialogDepth.load() <= 0;
            const bool inMatchState = g_sb.inGame || g_sb.inQuarterBreak || g_sb.quarter >= 2 ||
                                      g_ht.active || g_eq.active || g_title.active || g_lineup.active || g_tipoff.active;
            const bool hideStockOvl2D = inMatchState && !g_sb.isPaused && !g_pauseSubScreenActive;
            UpdateStockPauseVisibility(hideStockPause);
            g_vcuiQuarter.store(g_sb.quarter, std::memory_order_relaxed);
            UpdateStockOverlay2DVisibility(hideStockOvl2D);
            if (g_cfg.pauseMenu && g_sb.isPaused && g_pauseMenu.showStats && g_pauseMenu.statsTab == 0) {
                static double s_lastPauseBoxAt = -10.0;
                if (monoNow - s_lastPauseBoxAt >= 0.50) {
                    s_lastPauseBoxAt = monoNow;
                    auto fillBox = [](const void* tmPtr, int sc, PauseTeamBox& dst) {
                        ReportTeamStats ts{};
                        if (tmPtr && ReadTeamBoxScore(tmPtr, sc, ts)) {
                            dst.valid = true;
                            dst.fgm = ts.fgm; dst.tpm = ts.tpm; dst.ftm = ts.ftm;
                            dst.reb = ts.reb; dst.ast = ts.ast; dst.stl = ts.stl;
                            dst.blk = ts.blk; dst.tov = ts.tov;
                        }
                    };
                    fillBox(g_getAwayTeam ? g_getAwayTeam() : nullptr, g_sb.away.score, g_pauseMenu.awayBox);
                    fillBox(g_getHomeTeam ? g_getHomeTeam() : nullptr, g_sb.home.score, g_pauseMenu.homeBox);
                }
            }
            if (g_cfg.pauseMenu && !onStockSubScreen && !QuitDialogUp()) {
                const bool drawPauseLogos = g_sb.isPaused && !g_pauseMenu.dismissed;
                const CachedTexture pAway = (drawPauseLogos && g_sb.away.logoKey[0]) ? Wipe_GetTexture(kLogoDir, kLogoDirAlt, g_sb.away.logoKey, "logo") : CachedTexture{};
                const CachedTexture pHome = (drawPauseLogos && g_sb.home.logoKey[0]) ? Wipe_GetTexture(kLogoDir, kLogoDirAlt, g_sb.home.logoKey, "logo") : CachedTexture{};
                PauseMenu_Draw(pAway, pHome, &PauseMenu_GetAudioVolCb, &PauseMenu_GetCtrlValCb);
                g_pauseMenu.nbaBtnShown = false;
            }
            float subTop = 0.0f; // > 0: pause menu showing, drawer goes under its tiles
            if (hideStockPause) {
                const ImVec2 dsz = ImGui::GetIO().DisplaySize;
                const auto L = pause_detail::ComputeTopBar(dsz.x, dsz.y);
                subTop = L.stripY0 + L.tileH + 10.0f * L.s;
            }
            SubMenu_Draw(allowPill, kSubCallbacks, subLogo, subTm.primary, subTop);
        }
        ModMenu_Draw(allowGear);
        ModHub_Draw(g_cfg, g_wipeNameFont, g_sbCondFont, g_sbWideFont);
        if (kDebugMode) DrawDebugBar();

        ImGui::Render();
        ImDrawData* drawData = ImGui::GetDrawData();
        if (drawData && drawData->CmdListsCount > 0) {
            GLint prevFbo = 0;
            GLboolean prevColorMask[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
            glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
            glGetBooleanv(GL_COLOR_WRITEMASK, prevColorMask);
            if (prevFbo != 0) glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            ImGui_ImplOpenGL3_RenderDrawData(drawData);
            glColorMask(prevColorMask[0], prevColorMask[1], prevColorMask[2], prevColorMask[3]);
            if (prevFbo != 0) glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
        }
    }

    // Skip controller overlay during cards, tip-off bar, and quarter banners (auto-returns immediately on clock tick/inbound)
    const auto below = g_below_ctrl.load(std::memory_order_acquire);
    const bool overlayUp = g_title.active || g_lineup.active || g_tipoff.active || g_ht.active || g_eq.active;
    EGLBoolean ok = (overlayUp && below) ? below(dpy, surface) : CallNextSwap(dpy, surface);
    t_inSwap = false;
    return ok;
}

static bool is_court_orig_safe(uintptr_t courtBase, void* myFn) {
    if (!courtBase) return true;
    void** origSlot = reinterpret_cast<void**>(courtBase + 0x4ae48);
    if (!IsMapped(origSlot, sizeof(void*))) return false;
    void* cOrig = __atomic_load_n(origSlot, __ATOMIC_ACQUIRE);
    return cOrig && cOrig != myFn;
}

static bool install_swap_got_hook(void** got_slot, EglSwap_t replacement, uintptr_t page) {
    if (!got_slot || !replacement) return false;
    void* prev = __atomic_load_n(got_slot, __ATOMIC_ACQUIRE);
    if (!prev || prev == reinterpret_cast<void*>(replacement)) {
        g_swap_hooked.store(true, std::memory_order_release);
        return false;
    }

    Dl_info di{};
    const bool hasInfo = dladdr(prev, &di) && di.dli_fname;
    const bool prevIsCourt  = hasInfo && std::strstr(di.dli_fname, "libcourtstyle") != nullptr;
    const bool prevIsShot   = hasInfo && std::strstr(di.dli_fname, "libshot") != nullptr;
    const bool prevIsJersey = hasInfo && std::strstr(di.dli_fname, "libjersey") != nullptr;
    const bool prevIsCtrl   = hasInfo && std::strstr(di.dli_fname, "libRJD2Kcontroller") != nullptr;

    if (prevIsCourt) {
        g_court_swap.store(reinterpret_cast<EglSwap_t>(prev), std::memory_order_release);
        // Leave libcourtstyle intact if it is already chaining safely to us or libshot
        if (g_swap_hooked.load(std::memory_order_acquire)) return false;
    }

    // Re-evaluate chaining whenever libshot.so clobbered the GOT OR libcourtstyle.so appeared after our first hook
    EglSwap_t courtFn = g_court_swap.load(std::memory_order_acquire);
    const uintptr_t cBase = g_court_base.load(std::memory_order_acquire);
    bool courtReady = (courtFn != nullptr) && is_court_orig_safe(cBase, reinterpret_cast<void*>(replacement));
    // ONLY fix courtstyle+0x4ae48 if it specifically holds libpwipe (exact cycle) — NEVER overwrite nullptr or other hooks
    if (!courtReady && courtFn != nullptr && cBase != 0) {
        void** origSlot = reinterpret_cast<void**>(cBase + 0x4ae48);
        if (IsMapped(origSlot, sizeof(void*))) {
            void* cOrig = __atomic_load_n(origSlot, __ATOMIC_ACQUIRE);
            if (cOrig == reinterpret_cast<void*>(replacement)) {
                EglSwap_t curDown = g_orig_swap.load(std::memory_order_acquire);
                void* safeDown = reinterpret_cast<void*>(curDown);
                Dl_info sd{};
                const bool safeLib = safeDown && dladdr(safeDown, &sd) && sd.dli_fname &&
                    (std::strstr(sd.dli_fname, "libEGL") || std::strstr(sd.dli_fname, "libshot"));
                void* origPage = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(origSlot) & ~(page - 1));
                if (safeLib && mprotect(origPage, page, PROT_READ | PROT_WRITE) == 0) {
                    __atomic_store_n(origSlot, safeDown, __ATOMIC_RELEASE);
                    courtReady = true;
                    LOGI("re-chained courtstyle+0x4ae48 -> %s", sd.dli_fname);
                }
            }
        }
    }
    if (g_swap_hooked.load(std::memory_order_acquire) && !prevIsShot) {
        // Never overwrite an active libjersey / libRJD2Kcontroller hook with courtFn
        if (prevIsJersey || prevIsCtrl) {
            return false;
        }
        // Already hooked: still splice libcourtstyle into g_orig_swap if it just became safe
        if (courtReady && g_orig_swap.load(std::memory_order_acquire) != courtFn) {
            g_orig_swap.store(courtFn, std::memory_order_release);
        }
        return false;
    }

    void* start = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(got_slot) & ~(page - 1));
    if (mprotect(start, page, PROT_READ | PROT_WRITE) != 0) return false;

    // Chain cleanly without ever dropping libjersey.so or libRJD2Kcontroller.so if they sit on the GOT slot
    EglSwap_t next = reinterpret_cast<EglSwap_t>(prev);
    if (courtReady && !prevIsJersey && !prevIsCtrl) {
        next = courtFn;
    }

    g_orig_swap.store(next, std::memory_order_release);
    __atomic_store_n(got_slot, reinterpret_cast<void*>(replacement), __ATOMIC_RELEASE);
    g_swap_hooked.store(true, std::memory_order_release);
    return true;
}

// libRJD2Kcontroller's swap hook has no caller, so its buttons are never drawn. Link it as
// pwipe -> controller -> jersey -> ... Offsets are for the ctrlfix.py-patched build
// (sha1 867b8c79...); the two patched instruction words guard against any other build.
static constexpr uintptr_t kCtrlHook = 0x4220;
static constexpr uintptr_t kCtrlNext = 0x10598;

static void* CtrlNextFor(uintptr_t ctrlBase) {
    const void* a = reinterpret_cast<const void*>(ctrlBase + 0x181c);
    const void* b = reinterpret_cast<const void*>(ctrlBase + 0x3274);
    void** next = reinterpret_cast<void**>(ctrlBase + kCtrlNext);
    if (!ctrlBase || !IsMapped(a, 4) || !IsMapped(b, 4) || !IsMapped(next, sizeof(void*))) return nullptr;
    if (*static_cast<const uint32_t*>(a) != 0xd503201f ||   // nop
        *static_cast<const uint32_t*>(b) != 0x14000013) return nullptr; // b +0x4c
    return __atomic_load_n(next, __ATOMIC_ACQUIRE);
}

// libjersey writes its swap hook into the game slot once (hardcoded offset), so a later
// re-patch drops it and the JERSEY EDITOR button is never drawn. Link it back as
// pwipe -> jersey -> courtstyle -> (libshot / libEGL). Offsets are for libjersey
// sha1 47169b7e...; the two instruction words below guard against another build.
static constexpr uintptr_t kJerseyHook = 0xc09d78;
static constexpr uintptr_t kJerseyNext = 0xcdce48;
static constexpr uint32_t  kJerseyWords[2] = { 0xd10603ff, 0x6d0e3bef };

static void SpliceJersey(void** slot, uintptr_t page) {
    const uintptr_t jBase = g_jersey_base.load(std::memory_order_acquire);
    const uintptr_t cBase = g_court_base.load(std::memory_order_acquire);
    const EglSwap_t court = g_court_swap.load(std::memory_order_acquire);
    if (!jBase || !cBase || !court || !g_swap_hooked.load(std::memory_order_acquire)) return;

    const void* code = reinterpret_cast<const void*>(jBase + kJerseyHook);
    void** jNext = reinterpret_cast<void**>(jBase + kJerseyNext);
    void** cNext = reinterpret_cast<void**>(cBase + 0x4ae48);
    if (!IsMapped(code, sizeof(kJerseyWords)) || !IsMapped(jNext, sizeof(void*)) ||
        !IsMapped(cNext, sizeof(void*))) return;
    if (std::memcmp(code, kJerseyWords, sizeof(kJerseyWords)) != 0) return;
    if (!__atomic_load_n(jNext, __ATOMIC_ACQUIRE)) return; // jersey has not hooked yet

    // courtstyle must lead down to libshot/libEGL, otherwise the chain could loop
    void* down = __atomic_load_n(cNext, __ATOMIC_ACQUIRE);
    Dl_info di{};
    if (!down || !dladdr(down, &di) || !di.dli_fname ||
        !(std::strstr(di.dli_fname, "libshot") || std::strstr(di.dli_fname, "libEGL"))) return;

    void* mine   = reinterpret_cast<void*>(&hooked_eglSwapBuffers);
    void* jersey = reinterpret_cast<void*>(jBase + kJerseyHook);
    void* top    = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    if (top != mine && top != jersey) return;
    if (top == mine && g_orig_swap.load(std::memory_order_acquire) == reinterpret_cast<EglSwap_t>(jersey)) return;
    // already linked through the controller (SpliceController): do not cut it out again
    const uintptr_t kBase = g_ctrl_base.load(std::memory_order_acquire);
    if (top == mine && kBase && CtrlNextFor(kBase) == jersey &&
        g_orig_swap.load(std::memory_order_acquire) == reinterpret_cast<EglSwap_t>(kBase + kCtrlHook)) return;

    void* start = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(slot) & ~(page - 1));
    if (mprotect(start, page, PROT_READ | PROT_WRITE) != 0) return;
    __atomic_store_n(jNext, reinterpret_cast<void*>(court), __ATOMIC_RELEASE);
    g_orig_swap.store(reinterpret_cast<EglSwap_t>(jersey), std::memory_order_release);
    __atomic_store_n(slot, mine, __ATOMIC_RELEASE);
    LOGI("spliced libjersey into swap chain");
}

static void SpliceController(void** slot) {
    const uintptr_t kBase = g_ctrl_base.load(std::memory_order_acquire);
    const uintptr_t jBase = g_jersey_base.load(std::memory_order_acquire);
    if (!kBase || !jBase) return;

    void* mine   = reinterpret_cast<void*>(&hooked_eglSwapBuffers);
    void* jersey = reinterpret_cast<void*>(jBase + kJerseyHook);
    void* ctrl   = reinterpret_cast<void*>(kBase + kCtrlHook);
    // only insert between pwipe and an already spliced jersey chain
    if (__atomic_load_n(slot, __ATOMIC_ACQUIRE) != mine ||
        g_orig_swap.load(std::memory_order_acquire) != reinterpret_cast<EglSwap_t>(jersey)) return;

    // the controller must have installed itself: its saved next is displayfx/EGL (or already jersey)
    void* next = CtrlNextFor(kBase);
    Dl_info di{};
    if (!next || (next != jersey && (!dladdr(next, &di) || !di.dli_fname ||
        !(std::strstr(di.dli_fname, "libdisplayfx") || std::strstr(di.dli_fname, "libEGL"))))) return;

    __atomic_store_n(reinterpret_cast<void**>(kBase + kCtrlNext), jersey, __ATOMIC_RELEASE);
    g_orig_swap.store(reinterpret_cast<EglSwap_t>(ctrl), std::memory_order_release);
    g_below_ctrl.store(reinterpret_cast<EglSwap_t>(jersey), std::memory_order_release);
    LOGI("spliced libRJD2Kcontroller into swap chain");
}


// --- v27.15: Read-only pregame state vtable observers (always forward straight to orig) ---
using PregameStateFn_t = void (*)(void* self);
static PregameStateFn_t g_origPregameWelcomeEnter = nullptr;
static PregameStateFn_t g_origPregameLineup2DEnter = nullptr;
static PregameStateFn_t g_origPregameLineup2DExit  = nullptr;
static PregameStateFn_t g_origPregameLineup3DEnter = nullptr;
static PregameStateFn_t g_origPregameLineup3DExit  = nullptr;
static PregameStateFn_t g_origPregameBreakHuddleEnter = nullptr;
static PregameStateFn_t g_origPregameJumpBallEnter = nullptr;

static void obs_PregameWelcomeEnter(void* self) {
    TriggerLineup("PREGAME_WELCOME", true);
    if (g_origPregameWelcomeEnter) g_origPregameWelcomeEnter(self);
}
static void obs_PregameLineup2DEnter(void* self) {
    TriggerLineup("PREGAME_LINEUP_2D", false);
    if (g_origPregameLineup2DEnter) g_origPregameLineup2DEnter(self);
}
static void obs_PregameLineup2DExit(void* self) {
    // v27.22: do NOT cancel an active/queued TipOff -> Matchup -> Starting 5 sequence here
    if (g_origPregameLineup2DExit) g_origPregameLineup2DExit(self);
}
static void obs_PregameLineup3DEnter(void* self) {
    TriggerLineup("PREGAME_LINEUP_3D", false);
    if (g_origPregameLineup3DEnter) g_origPregameLineup3DEnter(self);
}
static void obs_PregameLineup3DExit(void* self) {
    // v27.22: do NOT cancel an active/queued TipOff -> Matchup -> Starting 5 sequence here
    if (g_origPregameLineup3DExit) g_origPregameLineup3DExit(self);
}
static void obs_PregameBreakHuddleEnter(void* self) {
    // v27.22: let the active VS Title Card -> Player Matchup -> Starting 5 chain finish cleanly;
    // obs_PregameJumpBallEnter + q1LiveTicking always dismiss before live play starts.
    if (g_origPregameBreakHuddleEnter) g_origPregameBreakHuddleEnter(self);
}
static void obs_PregameJumpBallEnter(void* self) {
    pthread_mutex_lock(&g_wipeMutex);
    g_titlePending  = false;
    g_titleDismiss  = true;
    g_lineupPending = false;
    g_lineupDismiss = true;
    g_tipOffPending = false;
    g_tipOffDismiss = true;
    pthread_mutex_unlock(&g_wipeMutex);
    if (g_origPregameJumpBallEnter) g_origPregameJumpBallEnter(self);
}

static bool PatchVtableSlotExact(uintptr_t base, uintptr_t vtableOff, uintptr_t expectedFnOff,
                                 void* newFn, void** origOut, const char* label) {
    if (!base || !vtableOff || !expectedFnOff || !newFn || !origOut || *origOut) return false;
    const uintptr_t expected = base + expectedFnOff;
    void** vt = reinterpret_cast<void**>(base + vtableOff);
    const long ps = sysconf(_SC_PAGESIZE);
    const uintptr_t page = (ps > 0) ? static_cast<uintptr_t>(ps) : 4096u;
    if (!IsMapped(vt, 16 * sizeof(void*))) return false;
    for (int slot = 2; slot < 16; ++slot) {
        if (reinterpret_cast<uintptr_t>(vt[slot]) == expected) {
            void** target = &vt[slot];
            const uintptr_t addr = reinterpret_cast<uintptr_t>(target) & ~(page - 1u);
            if (mprotect(reinterpret_cast<void*>(addr), page, PROT_READ | PROT_WRITE) != 0) return false;
            *origOut = *target;
            *target  = newFn;
            mprotect(reinterpret_cast<void*>(addr), page, PROT_READ);
            LOGI("v27.15 pregame observer installed: %s (slot %d)", label, slot);
            return true;
        }
    }
    return false;
}

static void InstallPregameStateObservers(uintptr_t base) {
    if (!base || g_pregameObserversInstalled) return;
    g_pregameObserversInstalled = true;
    int installed = 0;
    installed += PatchVtableSlotExact(base, 0x25bed38u, 0x1b329bcu,
        reinterpret_cast<void*>(&obs_PregameWelcomeEnter),
        reinterpret_cast<void**>(&g_origPregameWelcomeEnter), "WELCOME::Enter") ? 1 : 0;
    installed += PatchVtableSlotExact(base, 0x25bea08u, 0x1b31e78u,
        reinterpret_cast<void*>(&obs_PregameLineup2DEnter),
        reinterpret_cast<void**>(&g_origPregameLineup2DEnter), "LINEUP2D::Enter") ? 1 : 0;
    installed += PatchVtableSlotExact(base, 0x25bea08u, 0x1b31f28u,
        reinterpret_cast<void*>(&obs_PregameLineup2DExit),
        reinterpret_cast<void**>(&g_origPregameLineup2DExit), "LINEUP2D::Exit") ? 1 : 0;
    installed += PatchVtableSlotExact(base, 0x25bea78u, 0x1b31fccu,
        reinterpret_cast<void*>(&obs_PregameLineup3DEnter),
        reinterpret_cast<void**>(&g_origPregameLineup3DEnter), "LINEUP3D::Enter") ? 1 : 0;
    installed += PatchVtableSlotExact(base, 0x25bea78u, 0x1b32144u,
        reinterpret_cast<void*>(&obs_PregameLineup3DExit),
        reinterpret_cast<void**>(&g_origPregameLineup3DExit), "LINEUP3D::Exit") ? 1 : 0;
    installed += PatchVtableSlotExact(base, 0x25bee90u, 0x1b32e4cu,
        reinterpret_cast<void*>(&obs_PregameBreakHuddleEnter),
        reinterpret_cast<void**>(&g_origPregameBreakHuddleEnter), "BREAK_HUDDLE::Enter") ? 1 : 0;
    installed += PatchVtableSlotExact(base, 0x25bef78u, 0x1b32ff0u,
        reinterpret_cast<void*>(&obs_PregameJumpBallEnter),
        reinterpret_cast<void**>(&g_origPregameJumpBallEnter), "JUMP_BALL::Enter") ? 1 : 0;
    LOGI("v27.15 pregame observers installed: %d/7", installed);
    PatchVtableSlotExact(base, 0x24eb898u, 0x00e13328u,
        reinterpret_cast<void*>(&obs_DialogInitialize),
        reinterpret_cast<void**>(&g_origDialogInit), "STANDARDDIALOG::Initialize");
    PatchVtableSlotExact(base, 0x24eb898u, 0x00e13a84u,
        reinterpret_cast<void*>(&obs_DialogDeinitialize),
        reinterpret_cast<void**>(&g_origDialogDeinit), "STANDARDDIALOG::Deinitialize");
}

static bool PatchGotSlot(void** slot, void* newFn, void** origOut, uintptr_t page) {
    if (*slot == newFn) return false;
    void* start = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(slot) & ~(page - 1));
    if (mprotect(start, page, PROT_READ | PROT_WRITE) != 0) return false;
    if (origOut && *origOut == nullptr && *slot != newFn) *origOut = *slot;
    __atomic_store_n(slot, newFn, __ATOMIC_SEQ_CST);
    // Do NOT strip PROT_WRITE — .got.plt slots can share a 4KB page with writable .data globals
    return true;
}


static int PatchLibrary(dl_phdr_info* info, size_t, void* self) {
    const ElfW(Addr) base = info->dlpi_addr;
    if (reinterpret_cast<void*>(base) == self || !info->dlpi_name ||
        std::strncmp(info->dlpi_name, "/data/", 6) != 0) return 0;

    if (std::strstr(info->dlpi_name, "libjersey")) {
        g_jersey_base.store(static_cast<uintptr_t>(base), std::memory_order_release);
    }

    if (std::strstr(info->dlpi_name, "libRJD2Kcontroller.so")) {
        g_ctrl_base.store(static_cast<uintptr_t>(base), std::memory_order_release);
    }

    if (std::strstr(info->dlpi_name, "libcourtstyle")) {
        g_court_base.store(static_cast<uintptr_t>(base), std::memory_order_release);
        if (!g_court_swap.load(std::memory_order_acquire)) {
            for (int i = 0; i < info->dlpi_phnum; ++i) {
                if (info->dlpi_phdr[i].p_type == PT_LOAD && (info->dlpi_phdr[i].p_flags & PF_X)) {
                    // use the page-aligned segment start; p_vaddr itself is 0x5b4 past it
                    const uintptr_t rx = static_cast<uintptr_t>(base) + (info->dlpi_phdr[i].p_vaddr & ~static_cast<uintptr_t>(0xfff));
                    g_court_rx.store(rx, std::memory_order_release);
                    // Verified live in Pwipe Courtstyle Patch.md: court_rx + 0x170c
                    g_court_swap.store(reinterpret_cast<EglSwap_t>(rx + 0x170c), std::memory_order_release);
                    break;
                }
            }
        }
        return 0;
    }

    if (!g_foundScorer && std::strstr(info->dlpi_name, "libnba2k20")) {
        void* h = dlopen(info->dlpi_name, RTLD_NOLOAD);
        if (h) {
            g_getLastScorer  = reinterpret_cast<GetLastScorer_t>(dlsym(h, "_Z17EVT_GetLastScorerv"));
            g_getPts         = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z40BoxScoreMenu_InGame_GetPlayerTotalPointsPK10PLAYERDATA"));
            g_getPlayerOvr   = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z37PlayerData_GetOverallRatingForDisplayPK10PLAYERDATA"));
            if (!g_getPlayerOvr) g_getPlayerOvr = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z27PlayerData_GetCachedOverallPK10PLAYERDATA"));
            g_getReb         = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z37BoxScoreMenu_InGame_GetPlayerReboundsPK10PLAYERDATA"));
            g_getAst         = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z36BoxScoreMenu_InGame_GetPlayerAssistsPK10PLAYERDATA"));
            g_getStl         = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z35BoxScoreMenu_InGame_GetPlayerStealsPK10PLAYERDATA"));
            g_getBlk         = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z35BoxScoreMenu_InGame_GetPlayerBlocksPK10PLAYERDATA"));
            g_getTo          = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z38BoxScoreMenu_InGame_GetPlayerTurnoversPK10PLAYERDATA"));
            g_getFgm         = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z43BoxScoreMenu_InGame_GetPlayerFieldGoalsMadePK10PLAYERDATA"));
            g_get3pm         = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z48BoxScoreMenu_InGame_GetPlayerThreePointShotsMadePK10PLAYERDATA"));
            g_getFtm         = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z43BoxScoreMenu_InGame_GetPlayerFreeThrowsMadePK10PLAYERDATA"));
            g_statGetPlayerStat = reinterpret_cast<GetPlayerStatFloat_t>(dlsym(h, "_Z18Stat_GetPlayerStatPK10PLAYERDATA9STAT_STAT9STAT_TIMEi"));
            g_getPm          = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z38BoxScoreMenu_InGame_GetPlayerPlusMinusPK10PLAYERDATA"));
            g_getAiPm        = reinterpret_cast<GetStatIntPeriod_t>(dlsym(h, "_Z24AI_PlayerStats_PlusMinusP10PLAYERDATAi"));
            g_getTeamPlayer  = reinterpret_cast<GetStarter_t>(dlsym(h, "_Z18TeamData_GetPlayerPK8TEAMDATAi"));
            g_getJersey      = reinterpret_cast<GetJerseyNum_t>(dlsym(h, "_Z26PlayerData_GetJerseyNumberPK10PLAYERDATA"));
            g_getFirstName   = reinterpret_cast<GetPlayerName_t>(dlsym(h, "_Z23PlayerData_GetFirstNamePK10PLAYERDATA"));
            g_getLastName    = reinterpret_cast<GetPlayerName_t>(dlsym(h, "_Z22PlayerData_GetLastNamePK10PLAYERDATA"));
            g_getTeamByIndex = reinterpret_cast<GetTeamByIndex_t>(dlsym(h, "_Z27GameMode_GetTeamDataByIndexi"));
            g_vcLocalize     = reinterpret_cast<VCLocalize_t>(dlsym(h, "_Z10VCLocalizev"));
            g_localizeGet    = reinterpret_cast<LocalizeGet_t>(dlsym(h, "_ZN10VCLOCALIZE9GetStringE10string_crc"));
            g_getHomeTeam    = reinterpret_cast<GetTeam_t>(dlsym(h, "_Z20GameData_GetHomeTeamv"));
            g_getAwayTeam    = reinterpret_cast<GetTeam_t>(dlsym(h, "_Z20GameData_GetAwayTeamv"));
            g_assocGetDate      = reinterpret_cast<AssocGetDate_t>(dlsym(h, "_Z23GameMode_GetCurrentDatev"));
            g_assocFindGameOff  = reinterpret_cast<AssocFindGameOff_t>(dlsym(h, "_Z38SeasonSchedule_FindGameByOffsetForTeamjiPK8TEAMDATA"));
            g_assocFindNextGame = reinterpret_cast<AssocFindNextGame_t>(dlsym(h, "_Z34SeasonSchedule_FindNextGameForTeamjPK8TEAMDATA"));
            g_assocGamePlayed   = reinterpret_cast<AssocGameBool_t>(dlsym(h, "_Z22SeasonGame_GetIsPlayedPK11SEASON_GAME"));
            g_assocGamePlayoff  = reinterpret_cast<AssocGameBool_t>(dlsym(h, "_Z27SeasonGame_GetIsPlayoffGamePK11SEASON_GAME"));
            g_assocGameHome     = reinterpret_cast<AssocGamePtr_t>(dlsym(h, "_Z22SeasonGame_GetHomeTeamPK11SEASON_GAME"));
            g_assocGameAway     = reinterpret_cast<AssocGamePtr_t>(dlsym(h, "_Z22SeasonGame_GetAwayTeamPK11SEASON_GAME"));
            g_assocGameWinner   = reinterpret_cast<AssocGamePtr_t>(dlsym(h, "_Z20SeasonGame_GetWinnerPK11SEASON_GAME"));
            g_assocGameOpp      = reinterpret_cast<AssocGameOpp_t>(dlsym(h, "_Z22SeasonGame_GetOpponentPK11SEASON_GAMEPK8TEAMDATA"));
            g_assocGameScore    = reinterpret_cast<AssocGameScore_t>(dlsym(h, "_Z24SeasonGame_GetFinalScorePK11SEASON_GAME15SEASON_GAMETEAM"));
            g_assocGameOT       = reinterpret_cast<AssocGameBool_t>(dlsym(h, "_Z28SeasonGame_GetOvertimePlayedPK11SEASON_GAME"));
            g_assocPlayoffRound = reinterpret_cast<AssocGameInt_t>(dlsym(h, "_Z34PresentationHelper_GetPlayoffRoundPK11SEASON_GAME"));
            g_assocSeriesLen    = reinterpret_cast<AssocGameInt_t>(dlsym(h, "_Z34PresentationHelper_GetSeriesLengthPK11SEASON_GAME"));
            g_assocSeriesGameNo = reinterpret_cast<AssocGameInt_t>(dlsym(h, "_Z33NewTournament_GetSeriesGameNumberPK11SEASON_GAME"));
            g_assocPlayoffSeed  = reinterpret_cast<AssocTeamInt_t>(dlsym(h, "_Z40PresentationUtil_PlayoffSeed_GetTeamSeedPK8TEAMDATA"));
            g_assocWinPct       = reinterpret_cast<AssocTeamFloat_t>(dlsym(h, "_Z29TeamData_GetWinningPercentagePK8TEAMDATA"));
            g_assocWinStreak    = reinterpret_cast<AssocTeamInt_t>(dlsym(h, "_Z25TeamData_GetWinningStreakPK8TEAMDATA"));
            g_assocLoseStreak   = reinterpret_cast<AssocTeamInt_t>(dlsym(h, "_Z24TeamData_GetLosingStreakPK8TEAMDATA"));
            g_assocLast10W      = reinterpret_cast<AssocTeamIntArg_t>(dlsym(h, "_Z22TeamData_GetLast10WinsPK8TEAMDATA11LAST10_TYPE"));
            g_assocLast10L      = reinterpret_cast<AssocTeamIntArg_t>(dlsym(h, "_Z24TeamData_GetLast10LossesPK8TEAMDATA11LAST10_TYPE"));
            g_assocConfRank     = reinterpret_cast<AssocTeamConfRank_t>(dlsym(h, "_Z26TeamData_GetConferenceRankPK8TEAMDATAPiP5_bool"));
            g_assocConf         = reinterpret_cast<AssocTeamInt_t>(dlsym(h, "_Z22TeamData_GetConferencePK8TEAMDATA"));
            g_assocGamesBack    = reinterpret_cast<AssocTeamFloat_t>(dlsym(h, "_Z33TeamData_GetGamesBackInConferencePK8TEAMDATA"));
            g_assocMatchupW     = reinterpret_cast<AssocMatchupInt_t>(dlsym(h, "_Z27MatchupData_GetNumberOfWinsPK8TEAMDATAS1_"));
            g_assocMatchupL     = reinterpret_cast<AssocMatchupInt_t>(dlsym(h, "_Z29MatchupData_GetNumberOfLossesPK8TEAMDATAS1_"));
            g_getUserTeam       = reinterpret_cast<GetUserTeam_t>(dlsym(h, "_Z33GameMode_GetFirstUserSelectedTeamv"));
            g_getUserTeamFlag   = reinterpret_cast<GetUserTeamFlag_t>(dlsym(h, "_Z32GameMode_GetUserSelectedTeamFlagPK8TEAMDATA"));
            g_getPlayerPos      = reinterpret_cast<GetPlayerPos_t>(dlsym(h, "_Z27PlayerData_GetAwardPositionPK10PLAYERDATA"));
            g_pauseResume       = reinterpret_cast<PauseVoidFn_t>(dlsym(h, "_Z31SlideOnNav_PauseMenu_ResumeGameP16PROCESS_INSTANCE"));
            g_pauseIsMain       = reinterpret_cast<PauseBoolFn_t>(dlsym(h, "_Z25PauseMenu_IsMainPauseMenuv"));
            g_pauseTimeoutOk    = reinterpret_cast<PauseBoolFn_t>(dlsym(h, "_Z26PauseMenu_IsTimeoutAllowedv"));
            g_pauseCallTimeout  = reinterpret_cast<PauseVoidFn_t>(dlsym(h, "_Z22TimeOut_UpdateOnDemandP16PROCESS_INSTANCE"));
            g_assocIsPlayoffs   = reinterpret_cast<PauseBoolFn_t>(dlsym(h, "_Z19GameMode_IsPlayoffsv"));
            g_refInPregame      = reinterpret_cast<PauseBoolFn_t>(dlsym(h, "_Z24REF_IsInPregamePlayStatev"));
            g_crowdReady        = reinterpret_cast<PauseBoolFn_t>(dlsym(h, "_Z19Crowd_IsInitializedv"));
            g_pauseEndFn        = reinterpret_cast<PauseEndFn_t>(dlsym(h, "_Z22CON_HandlePauseMenuEndi"));
            g_evtPauseEnd       = reinterpret_cast<PauseEvtVoidFn_t>(dlsym(h, "_Z16EVT_PauseMenuEndv"));
            g_cameraMenuActive  = reinterpret_cast<PauseBoolFn_t>(dlsym(h, "_Z19CameraMenu_IsActivev"));
            g_replayNike       = reinterpret_cast<PauseBoolFn_t>(dlsym(h, "_Z19NikeReplay_IsActivev"));
            g_replayInstPlay   = reinterpret_cast<PauseBoolFn_t>(dlsym(h, "_Z27InstantReplay_IsPlayingBackv"));
            g_replayInstTape   = reinterpret_cast<PauseBoolFn_t>(dlsym(h, "_Z27InstantReplay_IsTapePlayingv"));
            g_replayLoaded     = reinterpret_cast<PauseBoolFn_t>(dlsym(h, "_Z28Replay_IsPlayingLoadedReplayv"));
            g_replayCommentary = reinterpret_cast<PauseBoolFn_t>(dlsym(h, "_Z29CommentaryReplay_IsInProgressv"));
            g_instantReplayInit = reinterpret_cast<PauseVoidFn_t>(dlsym(h, "_Z27InstantReplay_Game_InitMenuP16PROCESS_INSTANCE"));
            // Unsafe ActivateItem_* lookups removed (only mutate [x1+off] flags, segfault on nullptr).
            g_evtPauseStart     = reinterpret_cast<PauseEvtVoidFn_t>(dlsym(h, "_Z18EVT_PauseMenuStartv"));
            g_pauseGameFn       = reinterpret_cast<PauseVoidFn_t>(dlsym(h, "_Z30SlideOnNav_PauseMenu_PauseGameP16PROCESS_INSTANCE"));
            g_pausePopupFn      = reinterpret_cast<PausePopupFn_t>(dlsym(h, "_Z26SlideOnNav_PauseMenu_PopupP16PROCESS_INSTANCEPK4MENU"));
            g_pausePushCascadeFn = reinterpret_cast<PausePopupFn_t>(dlsym(h, "_Z37SlideOnNav_PauseMenu_PushPauseCascadeP16PROCESS_INSTANCEPK4MENU"));
            g_procPopSwitchTo   = reinterpret_cast<PausePopupFn_t>(dlsym(h, "_Z19Process_PopSwitchToP16PROCESS_INSTANCEPK4MENU"));
            g_menuBoxScoreInGame = dlsym(h, "BoxScoreMenu_InGame");
            g_menuPauseTeamStats = dlsym(h, "PauseTeamStatsMenu");
            g_menuOptionsGamePlay = dlsym(h, "OptionsMenu_GamePlay");
            g_menuOptionsGameRules = dlsym(h, "OptionsMenu_GameRules");
            g_menuOptionsPresentation = dlsym(h, "OptionsMenu_Presentation");
            g_menuOptionsVideo  = dlsym(h, "OptionsMenu_VideoSettings");
            g_menuControllerCfg = dlsym(h, "ControllerConfigMenu");
            g_menuAdvControls   = dlsym(h, "AdvancedControlsMenu_Mobile");
            g_menuChooseSide    = dlsym(h, "ControllerAssignMenu_Pause");
            g_menuCamera        = dlsym(h, "CameraMenu");
            g_menuInstantReplay = dlsym(h, "InstantReplayMenu");

            // Verified Menu_CommonDraw bl 0xf2e4f0 call site (0xf346a8, word 0x97ffe792)
            // Leaves sigx_app patch @ 0xf3462c untouched; safe no-op on other APKs.
            // Only record base pointer at startup (no mprotect on .text -> keeps auto-load clean)
            if (!g_gameBase && g_pauseIsMain) {
                Dl_info pdi{};
                if (dladdr(reinterpret_cast<void*>(g_pauseIsMain), &pdi) && pdi.dli_fbase) {
                    g_gameBase = reinterpret_cast<uintptr_t>(pdi.dli_fbase);
                    LOGI("recorded game base @ %p for lazy pause/overlay toggle", reinterpret_cast<void*>(g_gameBase));
                    InstallPregameStateObservers(g_gameBase);
                    InstallVcuiLogHook(g_gameBase);
                    InstallCreditsModHubHook(g_gameBase);
                    InstallCreditsRenameHook(g_gameBase);
                    InstallHalftimeMenuHook(g_gameBase);
                }
            }

            // Verified audio/volume symbols from gamesettings_audio.txt + pause_deep.txt (0..7)
            // Use GlobalData_* directly: matches GlobalData_Get* (0.0..1.0 float) AND calls UpdateAudioSlider().
            auto loadAud = [&](int idx, const char* getSym, const char* incSym, const char* decSym) {
                g_audioCh[idx].get = reinterpret_cast<AudioGetFloatFn_t>(dlsym(h, getSym));
                g_audioCh[idx].inc = reinterpret_cast<AudioVoidFn_t>(dlsym(h, incSym));
                g_audioCh[idx].dec = reinterpret_cast<AudioVoidFn_t>(dlsym(h, decSym));
            };
            // Verified via options_dis.txt: InGameOrFEOption_* writes GameData [x8+0xc40..0xc64],
            // which GlobalData_UpdateAudioSlider() copies into the live audio engine when Game_IsInProgress().
            loadAud(0, "_Z37InGameOrFEOption_GetCommentatorVolumev",
                       "_Z37InGameOrFEOption_IncCommentatorVolumev", "_Z37InGameOrFEOption_DecCommentatorVolumev");
            loadAud(1, "_Z38InGameOrFEOption_GetSoundEffectsVolumev",
                       "_Z38InGameOrFEOption_IncSoundEffectsVolumev", "_Z38InGameOrFEOption_DecSoundEffectsVolumev");
            loadAud(2, "_Z31InGameOrFEOption_GetCrowdVolumev",
                       "_Z31InGameOrFEOption_IncCrowdVolumev", "_Z31InGameOrFEOption_DecCrowdVolumev");
            loadAud(3, "_Z28InGameOrFEOption_GetPAVolumev",
                       "_Z28InGameOrFEOption_IncPAVolumev", "_Z28InGameOrFEOption_DecPAVolumev");
            loadAud(4, "_Z27GlobalData_GetPAMusicVolumev",
                       "_Z27GlobalData_IncPAMusicVolumev", "_Z27GlobalData_DecPAMusicVolumev");
            loadAud(5, "_Z36InGameOrFEOption_GetBeatsMusicVolumev",
                       "_Z36InGameOrFEOption_IncBeatsMusicVolumev", "_Z36InGameOrFEOption_DecBeatsMusicVolumev");
            loadAud(6, "_Z31InGameOrFEOption_GetSmackVolumev",
                       "_Z31InGameOrFEOption_IncSmackVolumev", "_Z31InGameOrFEOption_DecSmackVolumev");
            loadAud(7, "_Z35InGameOrFEOption_GetMenuMusicVolumev",
                       "_Z35InGameOrFEOption_IncMenuMusicVolumev", "_Z35InGameOrFEOption_DecMenuMusicVolumev");
            g_globalUpdateAudio = reinterpret_cast<AudioVoidFn_t>(dlsym(h, "_Z28GlobalData_UpdateAudioSliderv"));
            g_gameUpdateAudio   = reinterpret_cast<AudioVoidFn_t>(dlsym(h, "_Z26GameData_UpdateAudioSliderv"));
            g_mainGetInst   = reinterpret_cast<MainGetInst_t>(dlsym(h, "_Z16Main_GetInstancev"));
            g_menuGetCtrlId = reinterpret_cast<MenuGetCtrlId_t>(dlsym(h, "_Z20Menu_GetControllerIDPK16PROCESS_INSTANCE"));
            g_gdGetCtrlCfg  = reinterpret_cast<CtrlGetInt_t>(dlsym(h, "_Z37GlobalData_GetControllerConfigurationi"));
            g_gdIncCtrlCfg  = reinterpret_cast<CtrlVoidInt_t>(dlsym(h, "_Z37GlobalData_IncControllerConfigurationi"));
            g_gdDecCtrlCfg  = reinterpret_cast<CtrlVoidInt_t>(dlsym(h, "_Z37GlobalData_DecControllerConfigurationi"));
            g_gdGetCtrlSize = reinterpret_cast<CtrlGetInt_t>(dlsym(h, "_Z28GlobalData_GetControllerSizei"));
            g_gdSetCtrlSize = reinterpret_cast<CtrlSetInt_t>(dlsym(h, "_Z28GlobalData_SetControllerSizei33GLOBALDATA_VIRTUALCONTROLLER_SIZE"));
            g_gdGetCtrlLS   = reinterpret_cast<CtrlGetInt_t>(dlsym(h, "_Z30GlobalData_GetControllerLSModei"));
            g_gdIncCtrlLS   = reinterpret_cast<CtrlVoidInt_t>(dlsym(h, "_Z30GlobalData_IncControllerLSModei"));
            g_gdDecCtrlLS   = reinterpret_cast<CtrlVoidInt_t>(dlsym(h, "_Z30GlobalData_DecControllerLSModei"));
            g_gdGetCtrlRSS  = reinterpret_cast<CtrlGetInt_t>(dlsym(h, "_Z31GlobalData_GetControllerRSSModei"));
            g_gdSetCtrlRSS  = reinterpret_cast<CtrlSetInt_t>(dlsym(h, "_Z31GlobalData_SetControllerRSSModei19GLOBALDATA_RSS_MODE"));
            g_switchGameRules   = reinterpret_cast<SwitchMenuFn_t>(dlsym(h, "_Z30OptionsMenu_SwitchTo_GameRulesP16PROCESS_INSTANCEPK23MENU_NAVIGATION_SUBITEM"));
            g_switchPres        = reinterpret_cast<SwitchMenuFn_t>(dlsym(h, "_Z33OptionsMenu_SwitchTo_PresentationP16PROCESS_INSTANCEPK23MENU_NAVIGATION_SUBITEM"));

            g_getPeriodAndTime = reinterpret_cast<GetPeriodAndTime_t>(dlsym(h, "_Z41REF_GetPeriodAndTimeRemainingForSimulatorPiPf"));
            g_getStarter     = reinterpret_cast<GetStarter_t>(dlsym(h, "_Z19TeamData_GetStarterPK8TEAMDATAi"));
            g_getHomeScore   = reinterpret_cast<GetScore_t>(dlsym(h, "_Z20REF_GetHomeTeamScorev"));
            g_getAwayScore   = reinterpret_cast<GetScore_t>(dlsym(h, "_Z20REF_GetAwayTeamScorev"));
            g_getShotClock   = reinterpret_cast<GetShotClock_t>(dlsym(h, "_Z22CCH_GetTimeOnShotClockv"));
            g_inBonus        = reinterpret_cast<InBonus_t>(dlsym(h, "_Z40PresentationHelper_Game_InBonusSituationPK8TEAMDATA"));
            g_getPlayerFouls = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z34BoxScoreMenu_InGame_GetPlayerFoulsPK10PLAYERDATA"));
            if (!g_getPlayerFouls) g_getPlayerFouls = reinterpret_cast<GetStatInt_t>(dlsym(h, "_Z29SubstituteMenu_GetPlayerFoulsPK10PLAYERDATA"));
            // Verified via llvm-objdump: PTPlayer_Game_GetPlayerData loads real PLAYERDATA* at [AI_PLAYER + 0xb70]
            // (Def_GetPlayerData returns a 0x70-byte DEF struct, NOT PLAYERDATA*!)
            g_defGetPlayerData = reinterpret_cast<GetPlayerDataFromAi_t>(dlsym(h, "_Z27PTPlayer_Game_GetPlayerDataP9AI_PLAYER"));
            if (!g_defGetPlayerData) g_defGetPlayerData = reinterpret_cast<GetPlayerDataFromAi_t>(dlsym(h, "_Z22PTPlayer_GetPlayerDataP9AI_PLAYER"));
            g_getTeamFouls   = reinterpret_cast<TeamStatInt_t>(dlsym(h, "_Z18AI_TeamStats_Fouls5_booli"));
            g_getTeamTO      = reinterpret_cast<TeamStatInt_t>(dlsym(h, "_Z30AI_TeamStats_TimeoutsRemaining5_booli"));
            g_subGetEnergy    = reinterpret_cast<GetPlayerEnergy_t>(dlsym(h, "_Z30SubstituteMenu_GetPlayerEnergyPK10PLAYERDATA"));
            g_subGetCount     = reinterpret_cast<GetNumByLineup_t>(dlsym(h, "_Z41SubstituteMenu_GetNumberOfPlayersByLineupi"));
            g_subGetByIdx     = reinterpret_cast<GetPlayerByLineup_t>(dlsym(h, "_Z40SubstituteMenu_GetPlayerByIndexAndLineupii"));
            g_isPlayerOnCourt = reinterpret_cast<IsOnCourt_t>(dlsym(h, "_Z35PTGroup_Game_IsPlayerInOnCourtGroupPK10PLAYERDATA"));
            g_subAreAllowed   = reinterpret_cast<AreSubsAllowed_t>(dlsym(h, "_Z27REF_AreSubstitutionsAllowedv"));
            g_subSetPending   = reinterpret_cast<SetPendingPlayers_t>(dlsym(h, "_Z47CoachsClipboard_Substitutions_SetPendingPlayers15PLAYERDATA_TEAMPP10PLAYERDATA"));
            g_subApplyPending = reinterpret_cast<SubPendingPlayers_t>(dlsym(h, "_Z54CoachsClipboard_Substitutions_SubstitutePendingPlayersi"));
            g_subGetAuto      = reinterpret_cast<GetAutoSubs_t>(dlsym(h, "_Z47CoachsClipboard_Substitutions_GetAutoSubsActive15PLAYERDATA_TEAM"));
            g_subSetAuto      = reinterpret_cast<SetAutoSubs_t>(dlsym(h, "_Z47CoachsClipboard_Substitutions_SetAutoSubsActive5_bool15PLAYERDATA_TEAM"));
            void* hAndroid = dlopen("libandroid.so", RTLD_NOLOAD);
            if (!hAndroid) hAndroid = dlopen("libandroid.so", RTLD_LAZY);
            auto resolveAndroid = [&](const char* sym) -> void* {
                void* p = hAndroid ? dlsym(hAndroid, sym) : nullptr;
                return p ? p : dlsym(RTLD_DEFAULT, sym);
            };
            g_fnAInputFinish    = reinterpret_cast<AInputQueue_finishEvent_t>(resolveAndroid("AInputQueue_finishEvent"));
            g_fnInputGetType    = reinterpret_cast<AInputEvent_getType_t>(resolveAndroid("AInputEvent_getType"));
            g_fnMotionGetAction = reinterpret_cast<AMotionEvent_getAction_t>(resolveAndroid("AMotionEvent_getAction"));
            g_fnMotionGetX      = reinterpret_cast<AMotionEvent_getCoord_t>(resolveAndroid("AMotionEvent_getX"));
            g_fnMotionGetY      = reinterpret_cast<AMotionEvent_getY_t>(resolveAndroid("AMotionEvent_getY"));
            g_fnMotionGetRawY   = reinterpret_cast<AMotionEvent_getCoord_t>(resolveAndroid("AMotionEvent_getRawY"));
            LOGI("input syms: getType=%d getAct=%d getX=%d getY=%d rawY=%d fin=%d",
                 g_fnInputGetType ? 1 : 0, g_fnMotionGetAction ? 1 : 0, g_fnMotionGetX ? 1 : 0,
                 g_fnMotionGetY ? 1 : 0, g_fnMotionGetRawY ? 1 : 0, g_fnAInputFinish ? 1 : 0);
            LOGI("toast symbols: playerFouls=%d defGetPD=%d", g_getPlayerFouls ? 1 : 0, g_defGetPlayerData ? 1 : 0);
            LOGI("lineup symbols=%d", (g_getHomeTeam && g_getAwayTeam && g_getStarter && g_getHomeScore && g_getAwayScore) ? 1 : 0);
            LOGI("localize=%d", (g_vcLocalize && g_localizeGet) ? 1 : 0);
            g_foundScorer    = (g_getLastScorer != nullptr);
            g_foundStats     = (g_getPts && g_getReb && g_getAst);
            g_foundTeam      = (g_getTeamByIndex != nullptr);
            LOGI("resolved scorer=%d stats=%d team=%d", g_foundScorer ? 1 : 0, g_foundStats ? 1 : 0, g_foundTeam ? 1 : 0);
        }
    }

    if (kHideDefaultScorebug && !g_sbVtablePatched && std::strstr(info->dlpi_name, "libnba2k20")) {
        void* h = dlopen(info->dlpi_name, RTLD_NOLOAD);
        if (h) {
            void* vtSym        = dlsym(h, "_ZTV18SCOREBUG_MAIN_GAME");
            void* fnIsValid    = dlsym(h, "_ZN18SCOREBUG_MAIN_GAME21IsValidForCurrentGameEv");
            void* fnAutoShow   = dlsym(h, "_ZN18SCOREBUG_MAIN_GAME8AutoShowEv");
            void* fnShowInt    = dlsym(h, "_ZN18SCOREBUG_MAIN_GAME12ShowInternalEv");
            void* fnUpdateInt  = dlsym(h, "_ZN18SCOREBUG_MAIN_GAME14UpdateInternalEf");
            void* fnHideInt    = dlsym(h, "_ZN18SCOREBUG_MAIN_GAME12HideInternalEv");
            void* fnHandleReq  = dlsym(h, "_ZN18SCOREBUG_MAIN_GAME13HandleRequestEPN8SCOREBUG7REQUESTE");
            if (fnHideInt && !g_origSbHideInternal) {
                g_origSbHideInternal = reinterpret_cast<SbVoidFn_t>(fnHideInt);
            }
            if (vtSym && IsMapped(vtSym, 40 * sizeof(void*))) {
                const uintptr_t page = static_cast<uintptr_t>(sysconf(_SC_PAGESIZE));
                void** vt = reinterpret_cast<void**>(vtSym);
                int patched = 0;
                for (int i = 0; i < 40; ++i) {
                    void* entry = vt[i];
                    void* repl  = nullptr;
                    if (fnIsValid   && entry == fnIsValid)   repl = reinterpret_cast<void*>(&vtable_SbIsValidFalse);
                    else if (fnAutoShow  && entry == fnAutoShow)  repl = reinterpret_cast<void*>(&vtable_SbNoOp);
                    else if (fnShowInt   && entry == fnShowInt)   repl = reinterpret_cast<void*>(&vtable_SbNoOp);
                    else if (fnUpdateInt && entry == fnUpdateInt) repl = reinterpret_cast<void*>(&vtable_SbUpdateInternal);
                    else if (fnHandleReq && entry == fnHandleReq) repl = reinterpret_cast<void*>(&vtable_SbHandleRequestNoOp);
                    if (repl) {
                        void* start = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(&vt[i]) & ~(page - 1));
                        if (mprotect(start, page, PROT_READ | PROT_WRITE) == 0) {
                            __atomic_store_n(&vt[i], repl, __ATOMIC_SEQ_CST);
                            ++patched;
                        }
                    }
                }
                g_sbVtablePatched = true;
                LOGI("patched _ZTV18SCOREBUG_MAIN_GAME vtable slots=%d", patched);
            }
        }
    }

    if (!g_qtrVtablePatched && std::strstr(info->dlpi_name, "libnba2k20")) {
        void* h = dlopen(info->dlpi_name, RTLD_NOLOAD);
        if (h) {
            const uintptr_t page = static_cast<uintptr_t>(sysconf(_SC_PAGESIZE));
            auto patchVtPair = [&](const char* vtName, const char* enterName, const char* exitName,
                                   void* enterRepl, void** enterOrig, void* exitRepl, void** exitOrig) -> int {
                void* vtSym   = dlsym(h, vtName);
                void* fnEnter = dlsym(h, enterName);
                void* fnExit  = dlsym(h, exitName);
                if (!vtSym || !IsMapped(vtSym, 24 * sizeof(void*))) return 0;
                void** vt = reinterpret_cast<void**>(vtSym);
                int n = 0;
                for (int i = 0; i < 24; ++i) {
                    void* entry = vt[i];
                    void* repl  = nullptr;
                    if (fnEnter && entry == fnEnter) {
                        if (*enterOrig == nullptr) *enterOrig = fnEnter;
                        repl = enterRepl;
                    } else if (fnExit && entry == fnExit) {
                        if (*exitOrig == nullptr) *exitOrig = fnExit;
                        repl = exitRepl;
                    }
                    if (repl) {
                        void* start = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(&vt[i]) & ~(page - 1));
                        if (mprotect(start, page, PROT_READ | PROT_WRITE) == 0) {
                            __atomic_store_n(&vt[i], repl, __ATOMIC_SEQ_CST);
                            ++n;
                        }
                    }
                }
                return n;
            };
            int p1 = patchVtPair("_ZTV19QUARTER_START_STATE",
                                 "_ZN19QUARTER_START_STATE5EnterEv",
                                 "_ZN19QUARTER_START_STATE4ExitE24FLOW_STATE_ADVANCE_EVENT",
                                 reinterpret_cast<void*>(&vtable_QtrStartEnter),
                                 reinterpret_cast<void**>(&g_origQtrStartEnter),
                                 reinterpret_cast<void*>(&vtable_QtrStartExit),
                                 reinterpret_cast<void**>(&g_origQtrStartExit));
            int p2 = patchVtPair("_ZTV26QUARTER_SUBSTITUTION_STATE",
                                 "_ZN26QUARTER_SUBSTITUTION_STATE5EnterEv",
                                 "_ZN26QUARTER_SUBSTITUTION_STATE4ExitE24FLOW_STATE_ADVANCE_EVENT",
                                 reinterpret_cast<void*>(&vtable_QtrSubEnter),
                                 reinterpret_cast<void**>(&g_origQtrSubEnter),
                                 reinterpret_cast<void*>(&vtable_QtrSubExit),
                                 reinterpret_cast<void**>(&g_origQtrSubExit));
            int p3 = patchVtPair("_ZTV20QUARTER_RETURN_STATE",
                                 "_ZN20QUARTER_RETURN_STATE5EnterEv",
                                 "_ZN20QUARTER_RETURN_STATE4ExitE24FLOW_STATE_ADVANCE_EVENT",
                                 reinterpret_cast<void*>(&vtable_QtrRetEnter),
                                 reinterpret_cast<void**>(&g_origQtrRetEnter),
                                 reinterpret_cast<void*>(&vtable_QtrRetExit),
                                 reinterpret_cast<void**>(&g_origQtrRetExit));
            // Also patch GetOverlayName directly in _ZTV20QUARTER_RETURN_STATE (virtual call bypasses PLT)
            void* vtQtrRet = dlsym(h, "_ZTV20QUARTER_RETURN_STATE");
            void* fnQtrOvl = dlsym(h, "_ZN20QUARTER_RETURN_STATE14GetOverlayNameEv");
            if (vtQtrRet && fnQtrOvl && IsMapped(vtQtrRet, 24 * sizeof(void*))) {
                void** vt = reinterpret_cast<void**>(vtQtrRet);
                for (int i = 0; i < 24; ++i) {
                    if (vt[i] == fnQtrOvl) {
                        if (!g_origQtrReturnOvl) g_origQtrReturnOvl = reinterpret_cast<QtrOverlayName_t>(fnQtrOvl);
                        void* start = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(&vt[i]) & ~(page - 1));
                        if (mprotect(start, page, PROT_READ | PROT_WRITE) == 0) {
                            __atomic_store_n(&vt[i], reinterpret_cast<void*>(&hooked_QtrReturnOverlayName), __ATOMIC_SEQ_CST);
                            ++p3;
                        }
                    }
                }
            }
            if (p1 > 0 || p2 > 0 || p3 > 0) {
                g_qtrVtablePatched = true;
                LOGI("patched quarter break vtables start=%d sub=%d ret=%d", p1, p2, p3);
            }
        }
    }

    const ElfW(Dyn)* dyn = nullptr;
    for (int i = 0; i < info->dlpi_phnum; ++i)
        if (info->dlpi_phdr[i].p_type == PT_DYNAMIC)
            dyn = reinterpret_cast<const ElfW(Dyn)*>(base + info->dlpi_phdr[i].p_vaddr);
    if (!dyn) return 0;

    const char* strtab = nullptr;
    const ElfW(Sym)* symtab = nullptr;
    const ElfW(Rela)* plt  = nullptr;
    size_t pltSize         = 0;
    const ElfW(Rela)* rela = nullptr;
    size_t relaSize        = 0;
    for (; dyn->d_tag != DT_NULL; ++dyn) {
        if (dyn->d_tag == DT_STRTAB)   strtab   = reinterpret_cast<const char*>(base + dyn->d_un.d_ptr);
        if (dyn->d_tag == DT_SYMTAB)   symtab   = reinterpret_cast<const ElfW(Sym)*>(base + dyn->d_un.d_ptr);
        if (dyn->d_tag == DT_JMPREL)   plt      = reinterpret_cast<const ElfW(Rela)*>(base + dyn->d_un.d_ptr);
        if (dyn->d_tag == DT_PLTRELSZ) pltSize  = dyn->d_un.d_val;
        if (dyn->d_tag == DT_RELA)     rela     = reinterpret_cast<const ElfW(Rela)*>(base + dyn->d_un.d_ptr);
        if (dyn->d_tag == DT_RELASZ)   relaSize = dyn->d_un.d_val;
    }
    if (!strtab || !symtab || !plt) return 0;

    const uintptr_t page = static_cast<uintptr_t>(sysconf(_SC_PAGESIZE));
    for (size_t i = 0; i < pltSize / sizeof(ElfW(Rela)); ++i) {
        const char* name = strtab + symtab[ELF64_R_SYM(plt[i].r_info)].st_name;
        void** slot = reinterpret_cast<void**>(base + plt[i].r_offset);

        if (std::strcmp(name, "eglSwapBuffers") == 0 && std::strstr(info->dlpi_name, "libnba2k20")) {
            if (install_swap_got_hook(slot, &hooked_eglSwapBuffers, page)) {
                g_hookedEgl = true;
                LOGI("hooked eglSwapBuffers (3-way chain) in %s", info->dlpi_name);
            }
            SpliceJersey(slot, page);
            SpliceController(slot);
        } else if (std::strcmp(name, kWipeDrawSym) == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_WipeDraw),
                             reinterpret_cast<void**>(&g_origWipeDraw), page)) {
                g_hookedWipe = true;
                LOGI("hooked Wipe_Draw in %s", info->dlpi_name);
            }
        } else if (!g_origHuddleBreak && std::strcmp(name, "_Z23EVT_HuddleBreakToTipoffv") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_HuddleBreak),
                             reinterpret_cast<void**>(&g_origHuddleBreak), page)) LOGI("hooked HuddleBreakToTipoff");
        } else if (!g_origJumpBall && std::strcmp(name, "_Z17EVT_JumpBallStartv") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_JumpBall),
                             reinterpret_cast<void**>(&g_origJumpBall), page)) LOGI("hooked JumpBallStart");
        } else if (!g_origPregameGetMode && std::strcmp(name, "_Z30PregameStartingLineups_GetModev") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_PregameGetMode),
                             reinterpret_cast<void**>(&g_origPregameGetMode), page)) LOGI("hooked PregameGetMode");
        } else if (!g_origLineupInit && std::strcmp(name, "_Z46PresentationHelper_Game_InitStartingLineupDatav") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_LineupInit),
                             reinterpret_cast<void**>(&g_origLineupInit), page)) LOGI("hooked LineupInit");
        } else if (!g_origLineupPlayer && std::strcmp(name, "_Z47PresentationHelper_Game_GetStartingLineupPlayeri") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_LineupPlayer),
                             reinterpret_cast<void**>(&g_origLineupPlayer), page)) LOGI("hooked LineupPlayer");
        } else if (!g_origQuarterStart && std::strcmp(name, "_Z16EVT_QuarterStarti") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_QuarterStart),
                             reinterpret_cast<void**>(&g_origQuarterStart), page)) LOGI("hooked QuarterStart");
        } else if (!g_origEvtGQuarterStart && std::strcmp(name, "_Z22EvtGame_QuarterStartedi") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGQuarterStarted),
                             reinterpret_cast<void**>(&g_origEvtGQuarterStart), page)) LOGI("hooked EvtGame_QuarterStarted");
        } else if (!g_origQtrReturnOvl && std::strcmp(name, "_ZN20QUARTER_RETURN_STATE14GetOverlayNameEv") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_QtrReturnOverlayName),
                             reinterpret_cast<void**>(&g_origQtrReturnOvl), page)) LOGI("hooked QUARTER_RETURN_STATE::GetOverlayName");
        } else if (!g_origQuarterEnded && std::strcmp(name, "_Z16EVT_QuarterEndedi") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_QuarterEnded),
                             reinterpret_cast<void**>(&g_origQuarterEnded), page)) LOGI("hooked QuarterEnded");
        } else if (!g_origHalfTimeStart && std::strcmp(name, "_Z17EVT_HalfTimeStartv") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_HalfTimeStart),
                             reinterpret_cast<void**>(&g_origHalfTimeStart), page)) LOGI("hooked HalfTimeStart");
        } else if (!g_origGameEndedInt && std::strcmp(name, "_Z13EVT_GameEndedi") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_GameEndedInt),
                             reinterpret_cast<void**>(&g_origGameEndedInt), page)) LOGI("hooked EVT_GameEnded");
        } else if (!g_origGameEndedVoid && std::strcmp(name, "_Z17EvtGame_GameEndedv") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_GameEndedVoid),
                             reinterpret_cast<void**>(&g_origGameEndedVoid), page)) LOGI("hooked EvtGame_GameEnded");
        } else if (!g_origHalftimeDraw && std::strcmp(name, "_Z27HalftimeShowState_Menu_DrawP16PROCESS_INSTANCE") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_HalftimeMenuDraw),
                             reinterpret_cast<void**>(&g_origHalftimeDraw), page)) LOGI("hooked HalftimeMenuDraw");
        } else if (!g_origSbAutoShow && std::strcmp(name, "_ZN18SCOREBUG_MAIN_GAME8AutoShowEv") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_SbAutoShow),
                             reinterpret_cast<void**>(&g_origSbAutoShow), page)) LOGI("hooked SbAutoShow");
        } else if (!g_origSbShowInternal && std::strcmp(name, "_ZN18SCOREBUG_MAIN_GAME12ShowInternalEv") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_SbShowInternal),
                             reinterpret_cast<void**>(&g_origSbShowInternal), page)) LOGI("hooked SbShowInternal");
        } else if (!g_origSbFlyoutReq && std::strcmp(name, "_ZN8SCOREBUG13FlyoutRequestENS_12FLYOUT_PANELENS_11FLYOUT_TEXTEff") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_SbFlyoutRequest),
                             reinterpret_cast<void**>(&g_origSbFlyoutReq), page)) LOGI("hooked SbFlyoutRequest");
        } else if (!g_origSbViolReq && std::strcmp(name, "_ZN8SCOREBUG16ViolationRequestEff10string_crcS0_S0_") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_SbViolationRequest),
                             reinterpret_cast<void**>(&g_origSbViolReq), page)) LOGI("hooked SbViolationRequest");
        } else if (!g_origSbSetupFlyout && std::strcmp(name, "_ZN18SCOREBUG_MAIN_GAME11SetupFlyoutEN8SCOREBUG12FLYOUT_PANELENS0_11FLYOUT_TEXTE") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_SbSetupFlyout),
                             reinterpret_cast<void**>(&g_origSbSetupFlyout), page)) LOGI("hooked SbSetupFlyout");
        } else if (!g_origSubOverlayShow && std::strcmp(name, "_Z24SubstitutionOverlay_Showv") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_SubOverlayShow),
                             reinterpret_cast<void**>(&g_origSubOverlayShow), page)) LOGI("hooked SubOverlayShow");
        } else if (!g_origGameClockTick && std::strcmp(name, "_Z17EVT_GameClockTickii") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_GameClockTick),
                             reinterpret_cast<void**>(&g_origGameClockTick), page)) LOGI("hooked GameClockTick");
        } else if (!g_origShotClockTick && std::strcmp(name, "_Z17EVT_ShotClockTicki") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_ShotClockTick),
                             reinterpret_cast<void**>(&g_origShotClockTick), page)) LOGI("hooked ShotClockTick");
        } else if (!g_origShotClockReset && std::strcmp(name, "_Z18EVT_ShotClockResetf") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_ShotClockReset),
                             reinterpret_cast<void**>(&g_origShotClockReset), page)) LOGI("hooked ShotClockReset");
        } else if (!g_origPerformSub && std::strcmp(name, "_Z23EVT_PerformSubstitutionP7AI_TEAMPK10PLAYERDATAS3_") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_PerformSubstitution),
                             reinterpret_cast<void**>(&g_origPerformSub), page)) LOGI("hooked PerformSubstitution");
        } else if (!g_origTimeoutCalled && std::strcmp(name, "_Z17EVT_TimeoutCalledP7AI_TEAMi16REF_TIMEOUT_TYPE18CCH_TIMEOUT_REASON5_bool") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_TimeoutCalled),
                             reinterpret_cast<void**>(&g_origTimeoutCalled), page)) LOGI("hooked TimeoutCalled");
        } else if (!g_origTimeoutEnd && std::strcmp(name, "_Z14EVT_TimeoutEndv") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_TimeoutEnd),
                             reinterpret_cast<void**>(&g_origTimeoutEnd), page)) LOGI("hooked TimeoutEnd");
        } else if (!g_origViolShotClock && std::strcmp(name, "_Z22EVT_ShotClockViolationv") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_ViolShotClock),
                             reinterpret_cast<void**>(&g_origViolShotClock), page)) LOGI("hooked ViolShotClock");
        } else if (!g_origViolBackcourt && std::strcmp(name, "_Z22EVT_BackcourtViolationv") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_ViolBackcourt),
                             reinterpret_cast<void**>(&g_origViolBackcourt), page)) LOGI("hooked ViolBackcourt");
        } else if (!g_origViolThreeSec && std::strcmp(name, "_Z24EVT_ThreeSecondViolationP9AI_PLAYER") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_ViolThreeSec),
                             reinterpret_cast<void**>(&g_origViolThreeSec), page)) LOGI("hooked ViolThreeSec");
        } else if (!g_origViolFiveSec && std::strcmp(name, "_Z23EVT_FiveSecondViolationP9AI_PLAYER") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_ViolFiveSec),
                             reinterpret_cast<void**>(&g_origViolFiveSec), page)) LOGI("hooked ViolFiveSec");
        } else if (!g_origViolEightSec && std::strcmp(name, "_Z24EVT_EightSecondViolationv") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_ViolEightSec),
                             reinterpret_cast<void**>(&g_origViolEightSec), page)) LOGI("hooked ViolEightSec");
        } else if (!g_origViolDefInKey && std::strcmp(name, "_Z25EVT_DefenseInKeyViolationP9AI_PLAYER") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_ViolDefInKey),
                             reinterpret_cast<void**>(&g_origViolDefInKey), page)) LOGI("hooked ViolDefInKey");
        } else if (!g_origBeginFrame && std::strcmp(name, "_Z19VCScreen_BeginFramev") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_VCScreenBeginFrame),
                             reinterpret_cast<void**>(&g_origBeginFrame), page)) LOGI("hooked VCScreen_BeginFrame");
        } else if (!g_origPauseMainInit && std::strcmp(name, "_Z19PauseMenu_Main_InitP16PROCESS_INSTANCE") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_PauseMainInit),
                             reinterpret_cast<void**>(&g_origPauseMainInit), page)) LOGI("hooked PauseMenu_Main_Init");
        } else if (!g_origPauseMainDeinit && std::strcmp(name, "_Z21PauseMenu_Main_DeinitP16PROCESS_INSTANCE") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_PauseMainDeinit),
                             reinterpret_cast<void**>(&g_origPauseMainDeinit), page)) LOGI("hooked PauseMenu_Main_Deinit");
        } else if (!g_origPauseSlideInit && std::strcmp(name, "_Z30SlideOnNav_PauseMenu_Main_InitP16PROCESS_INSTANCE") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_PauseSlideInit),
                             reinterpret_cast<void**>(&g_origPauseSlideInit), page)) LOGI("hooked SlideOnNav_PauseMenu_Main_Init");
        } else if (!g_origPauseSlideExit && std::strcmp(name, "_Z30SlideOnNav_PauseMenu_Main_ExitP16PROCESS_INSTANCEPK29MENU_NAVIGATION_INSTANCE_ITEM") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_PauseSlideExit),
                             reinterpret_cast<void**>(&g_origPauseSlideExit), page)) LOGI("hooked SlideOnNav_PauseMenu_Main_Exit");

        } else if (!g_origHistSingleSub && std::strcmp(name, "_Z43History_HandleSinglePlayerSubstitutionEventPK10PLAYERDATAS1_") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_HistSingleSub),
                         reinterpret_cast<void**>(&g_origHistSingleSub), page);
        } else if (!g_origViolCloselyG && std::strcmp(name, "_Z27EVT_CloselyGuardedViolationP9AI_PLAYER") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_ViolCloselyGuarded),
                         reinterpret_cast<void**>(&g_origViolCloselyG), page);
        } else if (!g_origViol5sBack && std::strcmp(name, "_Z35EVT_FiveSecondBackToBasketViolationP9AI_PLAYER") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_Viol5sBackToBasket),
                         reinterpret_cast<void**>(&g_origViol5sBack), page);
        } else if (!g_origEvtGShotClock && std::strcmp(name, "_Z26EvtGame_ShotClockViolationP7AI_TEAM") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGShotClock),
                         reinterpret_cast<void**>(&g_origEvtGShotClock), page);
        } else if (!g_origEvtGBackcourt && std::strcmp(name, "_Z26EvtGame_BackcourtViolationv") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGBackcourt),
                         reinterpret_cast<void**>(&g_origEvtGBackcourt), page);
        } else if (!g_origEvtGThreeSec && std::strcmp(name, "_Z28EvtGame_ThreeSecondViolationP9AI_PLAYER") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGThreeSec),
                         reinterpret_cast<void**>(&g_origEvtGThreeSec), page);
        } else if (!g_origEvtGFiveSec && std::strcmp(name, "_Z27EvtGame_FiveSecondViolationP9AI_PLAYER") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGFiveSec),
                         reinterpret_cast<void**>(&g_origEvtGFiveSec), page);
        } else if (!g_origEvtGEightSec && std::strcmp(name, "_Z28EvtGame_EightSecondViolationv") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGEightSec),
                         reinterpret_cast<void**>(&g_origEvtGEightSec), page);
        } else if (!g_origEvtGDefInKey && std::strcmp(name, "_Z29EvtGame_DefenseInKeyViolationP9AI_PLAYER") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGDefInKey),
                         reinterpret_cast<void**>(&g_origEvtGDefInKey), page);
        } else if (!g_origEvtGTimeout && std::strcmp(name, "_Z21EvtGame_TimeoutCalledP7AI_TEAM") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGTimeout),
                         reinterpret_cast<void**>(&g_origEvtGTimeout), page);
        } else if (!g_origEvtGTimeoutEnd && std::strcmp(name, "_Z18EvtGame_TimeoutEndv") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGTimeoutEnd),
                         reinterpret_cast<void**>(&g_origEvtGTimeoutEnd), page);
        } else if (!g_origRefTimeout && std::strcmp(name, "_Z17REF_TimeoutCalledP7AI_TEAM16REF_TIMEOUT_TYPE18CCH_TIMEOUT_REASON5_bool") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_RefTimeout),
                         reinterpret_cast<void**>(&g_origRefTimeout), page);
        } else if (!g_origEvtGShootFoul && std::strcmp(name, "_Z20EvtGame_ShootingFoulP9AI_PLAYERS0_5_bool") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGShootFoul),
                         reinterpret_cast<void**>(&g_origEvtGShootFoul), page);
        } else if (!g_origEvtGBlockFoul && std::strcmp(name, "_Z20EvtGame_BlockingFoulP9AI_PLAYERS0_5_bool") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGBlockFoul),
                         reinterpret_cast<void**>(&g_origEvtGBlockFoul), page);
        } else if (!g_origEvtGChargeFoul && std::strcmp(name, "_Z20EvtGame_ChargingFoulP9AI_PLAYERS0_") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGChargeFoul),
                         reinterpret_cast<void**>(&g_origEvtGChargeFoul), page);
        } else if (!g_origEvtGCharge && std::strcmp(name, "_Z14EvtGame_ChargeP9AI_PLAYERS0_") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGCharge),
                         reinterpret_cast<void**>(&g_origEvtGCharge), page);
        } else if (!g_origEvtGReachFoul && std::strcmp(name, "_Z20EvtGame_ReachingFoulP9AI_PLAYERS0_") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGReachFoul),
                         reinterpret_cast<void**>(&g_origEvtGReachFoul), page);
        } else if (!g_origEvtGLooseFoul && std::strcmp(name, "_Z21EvtGame_LooseballFoulP9AI_PLAYERS0_") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGLooseFoul),
                         reinterpret_cast<void**>(&g_origEvtGLooseFoul), page);
        } else if (!g_origEvtGOverBack && std::strcmp(name, "_Z23EvtGame_OverTheBackFoulP9AI_PLAYERS0_") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGOverBack),
                         reinterpret_cast<void**>(&g_origEvtGOverBack), page);
        } else if (!g_origEvtGIntentFoul && std::strcmp(name, "_Z23EvtGame_IntentionalFoulP9AI_PLAYERS0_5_bool") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGIntentFoul),
                         reinterpret_cast<void**>(&g_origEvtGIntentFoul), page);
        } else if (!g_origEvtGTechFoul && std::strcmp(name, "_Z21EvtGame_TechnicalFoulP12AI_NBA_ACTOR") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGTechFoul),
                         reinterpret_cast<void**>(&g_origEvtGTechFoul), page);
        } else if (!g_origEvtDefOffball && std::strcmp(name, "_Z24EVT_DefensiveOffballFoulP9AI_PLAYERS0_") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtDefOffball),
                         reinterpret_cast<void**>(&g_origEvtDefOffball), page);
        } else if (!g_origEvtGTravel && std::strcmp(name, "_Z17EvtGame_TravelingP9AI_PLAYER") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGTravel),
                         reinterpret_cast<void**>(&g_origEvtGTravel), page);
        } else if (!g_origEvtDblDribble && std::strcmp(name, "_Z17EVT_DoubleDribbleP9AI_PLAYER") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtDblDribble),
                         reinterpret_cast<void**>(&g_origEvtDblDribble), page);
        } else if (!g_origEvtGGoaltend && std::strcmp(name, "_Z16EvtGame_GoaltendP9AI_PLAYER") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGGoaltend),
                         reinterpret_cast<void**>(&g_origEvtGGoaltend), page);
        } else if (!g_origEvtGKickBall && std::strcmp(name, "_Z18EvtGame_KickedBallP9AI_PLAYER") == 0) {
            PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGKickBall),
                         reinterpret_cast<void**>(&g_origEvtGKickBall), page);
        } else if (!g_origEvtGBallOob && std::strcmp(name, "_Z23EvtGame_BallOutOfBounds5_booli") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtGBallOob),
                             reinterpret_cast<void**>(&g_origEvtGBallOob), page)) LOGI("hooked EvtGame_BallOutOfBounds");
        } else if (!g_origEvtBallOob && std::strcmp(name, "_Z19EVT_BallOutOfBoundsP7AI_BALL5_booli") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtBallOob),
                             reinterpret_cast<void**>(&g_origEvtBallOob), page)) LOGI("hooked EVT_BallOutOfBounds");
        } else if (!g_origEvtHandlerOob && std::strcmp(name, "_Z26EVT_BallHandlerOutOfBoundsP9AI_PLAYERj") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_EvtHandlerOob),
                             reinterpret_cast<void**>(&g_origEvtHandlerOob), page)) LOGI("hooked EVT_BallHandlerOutOfBounds");
        } else if (!g_origSetTexNTS && std::strcmp(name, "_ZN26VCEFFECT_SAMPLER_REFERENCE23SetTextureNonThreadSafeEP9VCTEXTURE5_bool") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_SetTextureNonThreadSafe),
                             reinterpret_cast<void**>(&g_origSetTexNTS), page)) {
                LOGI("hooked SetTextureNonThreadSafe in %s", info->dlpi_name);
            }
        } else if (!g_origVCTexNewestFrame && std::strcmp(name, "_Z30VCTexture_GetNewestFrameNumberPK9VCTEXTURE") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_VCTexture_GetNewestFrameNumber),
                             reinterpret_cast<void**>(&g_origVCTexNewestFrame), page)) {
                LOGI("hooked VCTexture_GetNewestFrameNumber in %s", info->dlpi_name);
            }
        } else if (!g_origVCStringGetLength && std::strcmp(name, "_Z18VCString_GetLengthPKw") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_VCString_GetLength),
                             reinterpret_cast<void**>(&g_origVCStringGetLength), page)) {
                LOGI("hooked VCString_GetLength in %s", info->dlpi_name);
            }
        } else if (!g_origAInputGetEvent && std::strcmp(name, "AInputQueue_getEvent") == 0) {
            if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_AInputQueue_getEvent),
                             reinterpret_cast<void**>(&g_origAInputGetEvent), page)) LOGI("hooked AInputQueue_getEvent (PLT)");
        }
    }
    if (!g_origAInputGetEvent && rela && relaSize > 0) {
        for (size_t i = 0; i < relaSize / sizeof(ElfW(Rela)); ++i) {
            const uint32_t symIdx = ELF64_R_SYM(rela[i].r_info);
            if (!symIdx) continue;
            const char* name = strtab + symtab[symIdx].st_name;
            if (std::strcmp(name, "AInputQueue_getEvent") == 0) {
                void** slot = reinterpret_cast<void**>(base + rela[i].r_offset);
                if (PatchGotSlot(slot, reinterpret_cast<void*>(&hooked_AInputQueue_getEvent),
                                 reinterpret_cast<void**>(&g_origAInputGetEvent), page)) {
                    LOGI("hooked AInputQueue_getEvent (RELA)");
                    break;
                }
            }
        }
    }
    return 0;
}

static void* HookThread(void*) {
    Dl_info me{};
    if (!dladdr(reinterpret_cast<void*>(&HookThread), &me)) return nullptr;
    sleep(2);
    // Outlast libshot.so re-patching (~2 min) while preserving libcourtstyle.so in the chain
    for (int i = 0; i < 180; ++i) {
        dl_iterate_phdr(PatchLibrary, me.dli_fbase);
        sleep(1);
    }
    return nullptr;
}

__attribute__((constructor))
static void libpwipe_init() {
    LOGI("lightweight libpwipe loaded (debug=%d, hideDefault=%d)", kDebugMode ? 1 : 0, kHideDefaultWipe ? 1 : 0);
    pthread_t t;
    if (pthread_create(&t, nullptr, HookThread, nullptr) == 0) pthread_detach(t);
}