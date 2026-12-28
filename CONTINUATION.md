# NBA 2K20 (2K27 mod): libpwipe.so handoff, v9 to v10

Written 2026-12-26. Repo: `rhypouta/PLAYER-WIPE` (GitHub Actions, arm64-v8a).
Base document: `CONTINUATION_V9.md`. Its environment, symbols, vtables and portrait fallback order still apply.

## Standing rules
- Never break the swap chain: `game+0x26188c0 → pwipe → controller → jersey → courtstyle → shot → EGL`.
- Do not touch `SpliceJersey()` or `SpliceController()`.
- No logcat. Diagnostics go to `~/storage/downloads/<name>.txt`.
- No blur, no FBOs, `kDebugMode = false`.
- Ask before creating or packaging files. One feature at a time.
- Send only changed files.

## Status
| Item | State |
|---|---|
| v8 polish | In source, never built or tested |
| Phase 1: Messi2K score animation | Done, not built or tested |
| Phase 2: team-tinted +3 hand | Done, not built or tested |
| Phase 3: foul/violation toast | Not started |

**Latest code:** the `scorebug.h` sent after phase 2. It replaces `pwipe_src/scorebug.h`. `libpwipe_v9a.zip` has phase 1 only. The other 14 files are unchanged from v8.

Checks so far: `g++ -fsyntax-only` on `scorebug.h` with stand-in ImGui/GLES headers. The first real compile is the Actions build.

## What changed (all in `scorebug.h`)
- Score burst lasts 42 frames, 52 for a 3PT, at 30 fps.
- `DrawScoreSweep`: light sweep and trailing shadow over the scoring team's half.
- `DrawTeamLogo`: oversized logo rises, then settles into its slot.
- `DrawScoreTransition`: old score slides up (frames 0-10), new slides in (10-22). `+1`/`+2`/`+3` badges removed. Score hides under the hand on a 3PT.
- `HandTexture` + `DrawThreeHand`: hand drawn in code (no PNG), rasterized once to two GL textures. Frames 2-48, mirrored for home. Added `#include <vector>`.

## Test in game
1. 2PT, both teams: sweep, logo rise, score roll.
2. 3PT, both teams: hand, colors, mirror, score returns.
3. Pale-primary and dark-primary teams: outline and `+3` readable.
4. Foul shot (1PT): animation is short and clean.
5. v8 items: `620×88` scorebug, `364×88` drawer, halftime `+/-`, foul pill team count.

## Next: phase 3, top-right foul/violation toast
Confirm mockup tweaks with the user first (`mockups/violation_panel_mockup.html`).

- Top-right, 24 px margin, slides in and out from the right.
- Violations, about `240×38`: amber bar, `VIOLATION` tag, call name.
- Player fouls, about `310×58`: team tint, red bar, 42 px portrait via `DrawPortrait`, `PF`/`OFF`/`TECH` badge, `#jersey LASTNAME · P<pf> · T<tf>`, optional `TEAM BONUS`.
- `main.cpp`: resolve `Def_GetPlayerData` (confirm the mangled name; backup `PTPlayer_Game_GetPlayerData`) and `_Z34BoxScoreMenu_InGame_GetPlayerFoulsPK10PLAYERDATA`. Pass the fouler's `SbPlayerSlot`, `pf`, `tf` from the foul hooks. If the toast shows the shooter, swap `a`/`b`.

Refs and mockups are in `pwipe_v9_continuation_pack.zip`.
