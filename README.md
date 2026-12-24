# Lightweight libpwipe (PatatasPortraits)

Ultra-lightweight ARM64 (`arm64-v8a`) broadcast transition wipe replacing the heavy 6.6 MB blur/framebuffer `libpwipe.so`.

## 2-Step Wipe Layout
1. **Team Wipe Intro (`0.00s – 0.70s`):** Full-screen diagonal gradient, centered team crest + faint 10% watermark, slanted translucent divider stripe, and uppercase team name.
2. **Player Highlights Card (`0.70s – 2.20s`):** `PLAYER HIGHLIGHTS` header, small team crest + team name, stacked `FIRST / LAST` player name, `POS | #NUM`, slanted `PTS / REB / AST` strip, and right-side portrait cutout with 1 ghosted echo quad.

## Why It's Fast on Low-End Phones
- Zero `glCopyTexImage2D`, zero extra framebuffers, zero mipmaps, zero blur/glow shaders.
- Skips ImGui completely when idle (0% FPS overhead during normal play).
- `HookThread()` exits right after hooks install; `PROT_READ` is restored after GOT patching.
- Embedded `ChakraPetch-Bold`, `LiberationSansNarrow-Bold` and `BarlowCondensed-BlackItalic` fonts (no external font files needed).

## Portrait & Logo Folders
- Player portraits: `/sdcard/PatatasPortraits/<player>.png` (`default.png` fallback, max `1024x1024`)
- NBA badge: `/sdcard/PatatasPortraits/logos/nba.png` (next to 2K27, and used when no team matches)
- Team crests: `/sdcard/PatatasPortraits/logos/<team>.png` (`default.png` fallback, max `1024x1024`)

## Build (GitHub Actions — Public Repo)
1. Upload all files in this folder to a **Public** GitHub repository.
2. Open the **Actions** tab and run **Build libpwipe (arm64-v8a)**.
3. Download the `libpwipe-arm64-v8a` artifact zip.
