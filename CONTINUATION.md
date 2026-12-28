# NBA 2K20 -> 2K27 (`libpwipe.so`) — Continuation State (v27.12 unified)

## 1. Environment & Repo
- **Device:** Rooted Xiaomi Mi 6 (`sagit`), LineageOS `22.2-20261106-NIGHTLY-sagit` (renders **720p** on 1080p panel).
- **Target APK:** `com.t2ksports.nba2k20and` (`libnba2k20_clean_opt.so`, `SIZE: 251076447`, `SHA1: 8ab0b6fe166f7b7b972c922bc21a1b3a67467fac`, `BuildId: e8317c4f978861414000a5851641ad5543f7fc6b`).
- **Installed `.so` path:** `/data/app/~~r90iwqDwN9Ivgs1J3Pf8Ng==/com.t2ksports.nba2k20and-qLAUaMmqOMMSRDnrPEmuXg==/lib/arm64/libnba2k20_clean_opt.so`
- **Repo:** `https://github.com/rhypoutato/PLAYER-WIPE.git` (`main`, exact username `rhypoutato`).
- **Load order:** `c++_shared -> nba2k20_clean_opt -> fmod -> RJD2Kcontroller -> BodyHook -> pwipe -> courtstyle -> jersey -> shot`.
- **Swap-chain:** `game+0x26188c0 -> pwipe -> controller -> jersey -> courtstyle -> shot -> EGL`.

## 2. Hard Rules & Constraints
- **NO `logcat` ever.** Redirect Termux output to `/sdcard/Download/<name>.txt`.
- **NO unrequested edits, file creation, or zip packaging** unless explicitly requested (`"go"`).
- **NEVER re-add startup `.text` `mprotect(RWX)`** — proven via `v27.7` A/B test to break built-in mod auto-load. Always keep `WriteTextWordSafe` lazy & RX-restored (`v27.8+`).
- **NEVER touch** `SpliceJersey()`, `SpliceController()`, or the pregame ritual flow.
- Zero blur, zero FBOs, `kDebugMode = false`, flat 2D ImGui only.

## 3. Current v27.12 Unified Source Files

> Merged onto `pwipe_v27_11_all_files.zip`: added clickable top-left `nba.png` pause button (`EVT_PauseMenuStart` / `PauseGame` fallback), `TriggerLineup()` self-block fix (`g_titleShownForGame` / `g_lineupShownForGame` + `quarter >= 2` guard), and direct `SlideOnNav_PauseMenu_Popup` launchers (`OptionsMenu_GamePlay`, `BoxScoreMenu_InGame`).
| File | Lines | Bytes | Summary |
|---|---:|---:|---|
| `main.cpp` | `4,116` | `213,833` | Built on `v27.10` (lazy `WriteTextWordSafe` preserved). Reordered pregame (`2K27 Title Card -> STARTING 5 -> PLAYER MATCHUP`), `InGameOrFEOption_*` + `GlobalData_UpdateAudioSlider()` + `GameData_UpdateAudioSlider()` live audio fix, direct `GAME SETTINGS` (`OptionsMenu_SwitchTo_GameRules`) and `QUIT` (`OnlineMenus_QueryQuitConsent(proc, 2)`), `QueueSbFoulToast()` tie-break prefers `pdA` (violator/fouler). |
| `title_card.h` | `605` | `27,678` | Redesigned tip-off card: slim straight-90° matte graphite bar, tight gold-trimmed red `NBA 2K27 / TIP-OFF` box, oversized breakout logos, side-placed city/mascot text (zero overlap), centered arena strip, brighter `SG`/`PF` rows on `PLAYER MATCHUP`, optional `arena_bg.jpg` backdrop. |
| `starting_lineup.h` | `533` | `23,248` | Fixed `"ARTING 5"` rotated left-rail clipping headroom (`rotFs = 38.0f * c.s`, `maxRotW = (bodyH - 116.0f) * c.s`), optional `arena_bg.jpg` backdrop. |
| `pause_menu.h` | `681` | `34,335` | `v27.1` horizontal 6-tile top bar ported onto `v27.10`, **6-tile row shifted flush-left** (`L.stripX0 = sidePad`), empty `MyNBA` logo/score gap removed (only advances when logo draws, else compact `aAb`/`hAb` abbrev), optional `pause_bg.jpg` -> `arena_bg.jpg` backdrop with dark scrim. |
| `sub_menu.h` | `422` | `21,983` | `v27.1` gear-cleared Close `X` (`topClearY = py0 + ph + 46.0f * s`). |
| `scorebug.h` | `2,870` | `160,865` | NBC home team color contrast fixed (`pickNbcContrast(homePri, homeSec, true, ...)`). Integrated `Scorebug_DrawNbcDrawer` across NBC (`1823`, `y0, sbW`), Sportsnet (`1985`, `y0, sbW`), and 2K27 (`2868`, `coreY, coreW`). |
| `end_quarter.h` | `536` | `26,966` | Added horizontal padding around each `Q1: ...` segment in bottom strip. |

Static delimiter balance verified (`{}=0`, `()=0`, `[]=0`) on all 7 files. **Note:** v27.11 build fix for `scorebug.h` (`coreY, coreW` at line `2868`, `y0, sbW` restored at line `1823`) has not yet been re-run on GitHub Actions or tested in-game.

## 4. Verified Symbols & Findings (`options_nav.txt` + `options_dis.txt`)
- **Live Audio Bug Root Cause (solved):**
  - `_Z28GlobalData_UpdateAudioSliderv` (`0x00de85d8`) branches on `Game_IsInProgress()`. During a match, it ignores `UserSavedItems` (`GlobalData_Inc/Dec*`) and copies **from `GameData` `[x8+0xc40..0xc64]`** into the live audio engine (`0x26ebd70+`).
  - `_Z26GameData_UpdateAudioSliderv` (`0x01583a64`) syncs the `0x2926dc4` / `0x3a4ea10` mirrors.
  - `InGameOrFEOption_Get/Inc/Dec*Volume` writes `[x8+0xc40..0xc64]`, so calling `InGameOrFEOption_*` followed by `GlobalData_UpdateAudioSlider()` + `GameData_UpdateAudioSlider()` updates both the bar and live audio immediately. (Ch 4 `PAMusic` still uses `GlobalData_*` since no `InGameOrFEOption_*PAMusicVolume` symbol exists.)
- **Direct Menu Launchers:**
  - `_Z30OptionsMenu_SwitchTo_GameRulesP16PROCESS_INSTANCEPK23MENU_NAVIGATION_SUBITEM` (`0x00ee361c`) -> `Process_PopSwitchTo(proc, *(0x25f9008))` (`0xbb1f50`).
  - `_Z33OptionsMenu_SwitchTo_PresentationP16PROCESS_INSTANCEPK23MENU_NAVIGATION_SUBITEM` (`0x00ee3610`) -> `Process_PopSwitchTo(proc, *(0x25ecd10))` (`0xbb1f50`).
  - `_Z42SlideOnNav_PauseMenu_Main_QueryQuitConsentP16PROCESS_INSTANCEP29MENU_NAVIGATION_INSTANCE_ITEM` (`0x019a2468`) -> `OnlineMenus_QueryQuitConsent(proc, 2)` (`0xb93a50`).
  - `_Z37SlideOnNav_PauseMenu_PushPauseCascadeP16PROCESS_INSTANCEPK4MENU` (`0x019a1898`) -> `NavigationMenu_SlideOn_CreateCascade(proc, *(0x25f3aa8))` (`0xb69770`) for exitCode `< 4`.
- **Hiding Stock Pause / EOQ / SOQ (confirmed working in-game since `v27.10`):**
  - `Menu_CommonDraw` (`0x00f3462c`): draw-call site `0xf346a8` (orig `0x97ffe792u`, NOP `0xd503201fu`).
  - `Game_DrawCommon2D` (`0x157da60`): Test-B NOP sites `0x157da8cu`, `0x157da90u`, `0x157daacu`.

## 5. Optional Assets
- Place `arena_bg.jpg` (16:9, ~1280x720) in the logo or portrait folder to replace dark/black pregame frames behind **2K27 Title Card**, **STARTING 5**, and **PLAYER MATCHUP**.
- Place optional `pause_bg.jpg` in the same folder for a dedicated **Pause Menu** backdrop (falls back to `arena_bg.jpg`, then live 3D frame).

## 6. Pending / Next Steps
1. Push fixed `scorebug.h` (`v27.11`) and confirm green GitHub Actions build + in-game Mi 6 test.
2. Verify in-game:
   - Pregame order (`2K27 Title Card -> STARTING 5 -> PLAYER MATCHUP`) + no `"ARTING 5"` clip + Towns `#32` fallback.
   - `Pause Menu` flush-left 6-tile row + zero `MyNBA` gap + live `PRESENTATION` audio sliders + 1-tap `GAME SETTINGS` / `QUIT`.
   - `NBC` home team colors + `Sportsnet` / `2K27` made-basket drawer (`Scorebug_DrawNbcDrawer`).
   - Violation/foul flyout now names the violator/fouler instead of the fouled player.
3. Wire clickable live gameplay **`nba.png`** pause button (replaces hidden stock pause button).
4. Wire `Scorebug_DrawNbcDrawer` into **`SB_STYLE_2K25`** (`Scorebug_Draw2K25` didn't receive it when the fallback anchor hit `Scorebug_Draw2K27`).
5. Optional: PLT/GOT NULL guard for `_Z42VCString_GetNumericDifferenceMaxIgnoreCasePKwS0_i`.
6. Later: `pwipe` -> `patatas` rename (`libpatatas.so`, `classes.dex`, `CMakeLists.txt`, workflows) + cross-APK compatibility pass.

## v27.15 (State-Exact Pregame Observers + Process_PopSwitchTo Launchers)
- Added read-only vtable observers (`InstallPregameStateObservers`, exact-offset match in `.data.rel.ro`, zero `.text` `mprotect`, always calls `orig`):
  - `PREGAME_WELCOME_STATE::Enter` (`0x25bed38` / `0x1b329bc`) -> `2K27 Title Card`
  - `PREGAME_STARTING_LINEUPS_2D_STATE` (`0x25bea08`) / `3D_STATE` (`0x25bea78`) `Enter`/`Exit` -> close Title Card, open/close `STARTING 5`
  - `PREGAME_BREAK_HUDDLE_STATE::Enter` (`0x25bee90` / `0x1b32e4c`) -> close `STARTING 5`, trigger `PLAYER MATCHUP`
  - `PREGAME_JUMP_BALL_STATE::Enter` (`0x25bef78` / `0x1b32ff0`) -> clear all pregame overlays before jumpball
- Switched direct pause/options launchers to `Process_PopSwitchTo` (`_Z19Process_PopSwitchToP16PROCESS_INSTANCEPK4MENU`, proven working via `SwitchTo_GameRules`).
- Expanded `pause_menu.h` Options dropdown to 9 verified items (clamped above bottom `RESUME`/`BACK` pill at 720p):
  `GAME SETTINGS`, `GAME RULES`, `CONTROLLER`, `TOUCH CONTROLS`, `CHOOSE SIDE`, `CAMERA`, `VIDEO SETTINGS`, `PRESENTATION` (in-house 8-ch mixer), `INSTANT REPLAY`.
- Added 2nd-tap `TEAM STATS` direct launcher (`PauseTeamStatsMenu`) alongside `BOX SCORE` (`BoxScoreMenu_InGame`).

## v27.16 (Sub-Screen Overlay Fix + Pregame Order & Delay Fix + STARTING 5 Clip Fix)
- Fixed `LaunchStockPauseMenu()` and `g_switchGameRules` in `main.cpp` to set `g_pauseMenu.dismissed = true` immediately so opaque `arena_bg.png` never paints over native sub-screens (`GAME SETTINGS`, `GAME RULES`, `CONTROLLER`, `TOUCH CONTROLS`, `CHOOSE SIDE`, `CAMERA`, `VIDEO SETTINGS`, `TEAM STATS`, `BOX SCORE`, `INSTANT REPLAY`).
- Added `!onStockSubScreen` double-guard before `PauseMenu_Draw()`.
- Added `2.0s` delay (`g_titleBarDelayUntil`) on `early` `NBA 2K27 TIP-OFF` bar so it skips the `00:11–00:12` black loading fade-in and covers the scoreboard intro.
- Gated `obs_PregameBreakHuddleEnter` on `g_lineupShownForGame` so `PLAYER MATCHUP` can never fire before `STARTING 5`.
- Fixed rotated `"STARTING 5"` vertical label padding in `starting_lineup.h` (`bodyH - 156.0f`, `0.88f`, `0.48f` center) so `"ST"` no longer clips.

## v27.17 (Process_PushTo Sub-Menus + Instant Replay Fix + Longer Title Card)
- Verified via `pause_check.txt`: `OptionsMenu_SwitchTo_GameRules` (`0xee361c`) calls `Process_PopSwitchTo`.
- Switched sub-menus (`GAME SETTINGS`, `CONTROLLER`, `TOUCH CONTROLS`, `CHOOSE SIDE`, `INSTANT REPLAY`, `TEAM STATS`, `BOX SCORE`) to `Process_PushTo` (`_Z14Process_PushToP16PROCESS_INSTANCEPK4MENU`, `0x00f47384`) so `PauseMenu_Main` stays intact on the stack.
- Kept `Process_PopSwitchTo` for `CAMERA` (`CameraMenu`) and `VIDEO SETTINGS` (`OptionsMenu_VideoSettings`) — both proven working.
- Removed buggy direct call to `InstantReplay_Game_InitMenu` (`0xe3420c`, init callback, not a launcher) and switched `INSTANT REPLAY` to launch `InstantReplayMenu` (`0x2730b00`) directly.
- Reset `g_pauseMenu.inOptions = false` and `g_pauseMenu.showStats = false` on launch.
- Increased title card durations in `title_card.h`: `kTitleCardSec = 3.60s`, `kTipOffBarSec = 3.8s`.
