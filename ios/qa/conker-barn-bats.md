# QA checklist: Barn Boys and Bats Tower

Area: Franky and the pitchfork, the barn's bats, the Haybot boss and the barn's escape, Bats Tower
(its waterways, swimming and the air meter, the cogs, the Catfish boss), and tap-to-skip on every
cutscene in these chapters.

Status words: **tested-on-Linux**, **reviewed** (code read, not run), **needs-phone**,
**not-reached**. Each says what happened.

## How it was tested

CBFD-Recompiled (the commit conker-ios pins) built on Linux with its own `build.sh`, after applying
conker-ios's `patches/cbfd-recomp/0001` to `conker.toml`, so the game code has the phone's skip
hooks. conker-ios's `ios/app/conker_ios_game.cpp` is compiled into the Linux host unchanged, so
Skip Intro and tap-to-skip run the phone's code. RT64 on Vulkan through Mesa's lavapipe, under
Xvfb, window 960x540 (16:9, so widescreen is on), dummy audio.

A small QA driver (kept outside the repo; the shared rig on `team/rig` does the same things)
starts a chapter scene the way the Chapters menu does (the game's own chapter start,
`func_151E30C4`, with the scene index), calls `conker::ios::request_skip()` at set times (a tap on
the open screen), feeds scripted N64 input, asks for save states, and logs room loads and when the
game's "skip this cutscene?" check starts and stops being asked (the iOS code's own
`cutscene_playing()`).

Scene indexes in the Chapters table: Barn Boys 0x3C-0x44, Bats Tower 0x45-0x55 (0x3C Franky,
0x3D burn the bats, 0x3F free Franky, 0x41 giant haystack, 0x42 barn cash, 0x43 Terminator
Haystack (Haybot), 0x44 barn arena escape, 0x45 meet the catfish, 0x46 open the safe, 0x48
dogfish escapes, 0x4B-0x4F the second safe lock and the blast doors, 0x50 the Clangs' domain,
0x51 the cog and his women, 0x53 pull the dogfish in, 0x55 the Vampire Bats tower).

All results here are from Linux. What needs the phone is listed at the end.

## Code review

| Item | Status | Notes |
| --- | --- | --- |
| Tap-to-skip hook (`func_1501E05C` at its common return, `conker_skip_cutscene_result`) | reviewed, tested-on-Linux | The check runs once per game frame while a cutscene plays and isn't fading out (`func_1501E1B4`). Forcing it to 1 does what the game's own L skip does (the fade and the end), for every cutscene, as the Skip Any Cutscene mod's "unskippable too" option does. **Bug fixed:** a tap armed the skip even with no cutscene playing (below). |
| Taps in a cutscene's last 90 frames | reviewed | The game only fades out a skip with 91 or more frames left, so a tap then does nothing, yet the toast says "Skipping" and the tap is used up. Harmless (the cutscene ends by itself within 1.5 s); not changed. |
| Skip Intro hooks | reviewed, tested-on-Linux | Reaches Done at the bar every run and never fires again in later rooms. |
| Display list room (`render_fixes.cpp`) | reviewed | Lists are sized per level from the game's heap and freed with the level: nothing grows per level. |
| Widescreen culls, backdrop cells, circle wipe | reviewed, tested-on-Linux | The wipe (deaths, respawns) reaches the window's edges in 16:9. |
| Save states (`save_states.cpp`) | reviewed, tested-on-Linux | Written to a temporary file, then renamed (atomic). |
| Header comment in `conker_ios_game.cpp` | fixed | It named `patches/cbfd/0002`; the hooks are in `patches/cbfd-recomp/0001`. |

## Barn Boys

| Item | Status | Notes |
| --- | --- | --- |
| Start each scene from the Chapters table (0x3C, 0x3D, 0x3F, 0x41, 0x42, 0x43, 0x44) | tested-on-Linux | All load (room 01, the barn arena room 10), in play, no crash, no render faults seen. |
| Franky intro cutscene (0x3C), tap-to-skip | tested-on-Linux | Skipped 2 s after the tap, back in play by the barn door. Unskipped it runs about 80 s and ends the same way. |
| Burn the bats / free Franky openings (0x3D, 0x3F), tap-to-skip | tested-on-Linux | Skipped, in play. |
| Haybot intro cutscene (0x43), tap-to-skip | tested-on-Linux | Skipped, in the arena. Unskipped it runs longer than 55 s. |
| Barn arena escape opening (0x44), tap-to-skip | tested-on-Linux | Skipped, in play. |
| Haybot boss fight | not-reached | Needs real play (or a long input script); the arena loads and runs. |
| Pitchfork B pad, in-level cutscenes (freeing Franky, bats burning) | not-reached | Started by play, not by a chapter start. |
| Save after the chapter, load it back | not-reached | Save states in these rooms: see Bats Tower. |

## Bats Tower

| Item | Status | Notes |
| --- | --- | --- |
| Start each scene from the Chapters table (0x45, 0x46, 0x48, 0x4B, 0x4C, 0x4D, 0x4F, 0x50, 0x51, 0x53, 0x55) | tested-on-Linux | All load (rooms 07, 12, 17, 0B), no crash. |
| Catfish intro (0x45), dogfish escape (0x48), second safe lock (0x4B): tap-to-skip | tested-on-Linux | Each skipped within 2 s of the tap, back in play. 0x45 chains into a second cutscene, which the same skip ends too. |
| Other scene openings (0x46, 0x4C, 0x4D, 0x4F, 0x50, 0x51, 0x53, 0x55) | tested-on-Linux | Start in play with no cutscene, so nothing to skip. |
| Waterways: water renders | tested-on-Linux | The catfish's waterway (room 07) and the flooded rooms (0B): surface, underwater tint, bubbles and fish draw right in 16:9 on lavapipe. |
| Swimming, diving (B), the air meter | tested-on-Linux | Diving brings up the air meter beside the 4:3 area, it drains, and runs out into drowning. 4 minutes of swimming and floating: no fault. |
| Drowning, death and respawn | tested-on-Linux | Scenes 0x46, 0x50, 0x51, 0x55 start underwater: with no input Conker drowns in about 40 s. The wipe closes on him and waits for a button (the game's own wait, not a hang); after one, a short respawn and play resumes at the checkpoint. |
| Save state underwater, load it back | tested-on-Linux | Saved 7 s into a dive, loaded 16 s later: the air meter went back to its saved level and drained on. Notices shown, no crash. |
| The cogs (collect, place, cutscene) | not-reached | Needs play. |
| Catfish boss | not-reached | Needs play. |
| Chapter end cutscene, tap-to-skip | not-reached | |
| Chapters menu: both chapters listed and start | tested-on-Linux (partly) | The game's own chapter start runs for every scene; the menu screens themselves weren't driven. |

## Findings

1. **A tap outside a cutscene skipped the next one, unseen (fixed).** `conker::ios::request_skip()`
   armed a 600 ms skip on any tap on the open screen (or a short touch of the stick), whether a
   cutscene was playing or not, so a cutscene that started within that time was skipped at once,
   first-time story cutscenes included. On Linux, a tap as Barn Boys started (no cutscene playing)
   skipped Franky's intro 8 frames after it began. Fix: `request_skip()` only arms while
   `cutscene_playing()`. After it, the same tap does nothing and the intro plays; a tap 4 s into
   the intro still skips it (checked on 0x3C and 0x45). Commit "Tap to skip only while a cutscene
   plays".
2. Not bugs, for whoever tests next: the desktop build aborts at quit (D-Bus), on Linux only, and
   the rig notes it too. Screenshots taken after `--seconds` ends are black, which can look like
   a hang. After drowning the game waits for a button on purpose.

## Checks only the phone can do

- Tap-to-skip with real fingers: a tap during a cutscene skips it and shows "Skipping"; a quick
  tap (or stick nudge) just before walking into Franky's or the Haybot's trigger no longer skips
  the cutscene that follows.
- Metal rendering of the water (surface, underwater tint, the fish) and the air meter's place in
  the phone's aspect ratio (notch, safe areas).
- Diving with the touch B button, holding it while steering with the stick, and the button the
  game waits for after a drowning (no controller: a touch button must get it through).
- Frame rate and heat in the flooded rooms (0x51, 0x55) at 60 and 120 fps.
- The Haybot fight, the cogs and the Catfish boss with touch controls (not reached on Linux).
