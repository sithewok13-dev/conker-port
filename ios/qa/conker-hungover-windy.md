# QA checklist: Hungover and Windy

Branch `team/hungover-windy`. Tester: the Hungover/Windy QA session (Jan 1-2, 2027).

How: a Linux rig (CBFD-Recompiled at the pinned commit, `patches/cbfd-recomp/0001` applied before
generating the game code, `patches/cbfd/0001` applied, and conker-ios's own
`ios/app/conker_ios_game.cpp` built into the Linux host, so the Skip Intro and tap-to-skip code is
the phone's code). RT64 on Vulkan through Mesa's lavapipe under Xvfb, 640x480. A small driver feeds
a script through `conker::ios::set_touch_input` and `conker::ios::request_skip` (what a tap calls)
from the game's input poll, and logs room and cutscene changes. Nothing from the ROM is in this
repository.

Marks: **Linux** (tested on the Linux rig), **phone** (needs the phone), **not reached**.

## Opening and menus

| Item | Mark | Result |
| --- | --- | --- |
| Start Game skips the notices, logos and the chainsaw opening (rooms 0x25, then 0x1D) | Linux | Works: the bar (0x1D) is up about 2 s after the start, `[ios] intro skipped` logged. |
| The save menu appears without a press from the player | Linux | Works: "GAME 1" menu up and stays (the built-in Start press doesn't also pick a slot). |
| A tap on the save menu | Linux | Does nothing (no cutscene check runs there): the menu stays. |
| New game (A on an empty slot): the throne room opening, room 0x18 | Linux | Works. |
| Save: the game writes its EEPROM after the opening; A on Game 1 next launch resumes in Hungover (0x29) | Linux | Works. Written by librecomp (`pi.cpp`, `files.cpp`): to `.temp`, then the old file copied to `.bak` and the temp file **copied** over the save, not renamed. A kill during that copy leaves a short save, and the `.bak` is read only when the save file can't be opened, not when it's short. Shared runtime, not this area's: reported to the lead. |

## Cutscenes and tap-to-skip

The hooks in the generated code were checked: each sits on its function's only return
(`func_151DE6D4` before 0x151DE7CC, `func_15007A70` before 0x15007B34, and `func_1501E05C` at
0x1501E1A4, where every path has set `$v0`).

| Item | Mark | Result |
| --- | --- | --- |
| Tap on the throne room opening (0x18) | Linux | Skips it; Hungover (0x29) loads. |
| Tap on the hangover scene (0x29, marked unskippable by its script) | Linux | Skips it; Conker stands in the field, in control. |
| A tap in play, with no cutscene | Linux | Nothing skipped. |
| **Bug, fixed:** a double tap on the throne room opening also skipped the hangover scene, unseen | Linux | The second tap set a 600 ms request that the next cutscene's first check took. team/ios-layer's df8b64c (merged here) makes a tap ask only while a cutscene plays, which covers a tap in play and a second tap that comes more than 250 ms after the skip. It doesn't cover a fast double tap: right after the skip the game had asked about the cutscene moments before, so it still counted as playing. Measured headless, taps 3 frames apart: with df8b64c alone, the hangover scene was skipped too; with this branch's one added line (`cutscene_seen = 0` when a skip is made), it plays, and single taps still skip each scene. |
| The "Skipping" note shows only when a tap will skip | phone | Follows from the fix (it asks `cutscene_playing()`), needs a look. |

## Save states (desktop only)

F5 / F7 save and load on the Linux build work, in Hungover, loaded from the save menu. The iOS build
has no keys for them, so they are a rig tool here, not a phone feature.

## Hungover in play

| Item | Mark | Result |
| --- | --- | --- |
| Conker in control after the skipped hangover scene: walking, the camera, the pause menu (Quit / Continue, Quit's Yes / No), Quit back to the save menu, Play resumes in 0x29 | Linux | Works. |
| The tutorial, the gargoyle, the first B pads | not reached | The rig steers by Conker's position (0x800CC2E4 / 0x800CC2EC), but Hungover's fenced paths beat it, and headless and windowed runs of the same steps diverge. Still to do: **whether a tap that skips a B pad's hint or the gargoyle's talk still gives what the scene gives** (the same skip check runs for hints and tips, `cutscene_aspect.cpp`). Worth a look on the phone. |

## Every scene, started as the Chapters menu starts it

Each scene of the two chapters started from the bar as the game's Chapters menu does (the pokes in
team/spooky-war's scripts: D_8008FDB4, the scene in D_8008FDAC, the deferred call at D_800E0A88),
no unlocked save needed. Scripts: `rig/scripts/hungover-windy/`.

| Scenes (the game's chapter table) | Room | Mark | Result |
| --- | --- | --- | --- |
| The training scenes 0x00, 0x04, 0x05, 0x06, 0x09 (Hungover) | 0x29 | Linux | Each loads and Conker walks. 0x00 opens on a cutscene, which a tap skipped. |
| Windy 0x0A, 0x0B, 0x14, 0x19, 0x1C, 0x23, 0x27 | 0x06 | Linux | Each loads and Conker walks. Taps skipped the cutscenes of 0x0B, 0x14 and 0x1C; the others start in play. Windowed (0x0A): renders normally. |
| 0x22 | 0x19 | Linux | Loads, Conker walks. |
| 0x2A (the windmill) | 0x3B | Linux | Loads, Conker walks, renders normally. |
| 0x2B, 0x2C (the bee cavern) | 0x27 | Linux | Load, Conker walks, renders normally. |
| 0x2D (Marvin), 0x36 (the bees), 0x37, 0x38 (the sunflower), 0x3B | 0x0C | Linux | Each loads and Conker walks. Windowed (0x2D, 0x36, 0x37): renders normally. 0x3B passes through room 0x01 and back to 0x0C within a second of walking (left as found, not judged). |
| Memory over the tour | | Linux | Headless, 21 scenes and 42 room changes: 93 MB resident from start to end. The renderer's growth per new room is the rig member's finding (RT64's shaders, lavapipe). |
| B at each scene's start point | | Linux | Nothing starts and Conker doesn't move: no start point is on a B pad. |
| Birdy, feeding Marvin the cheese, Mrs Bee's bees, the Queen Bee's fight, the first B pads | | not reached | The scenes load, but playing each quest through needs steering the rig doesn't do reliably (see Hungover in play). |
| The Chapters menu itself | | not reached | The rig's `unlock_chapters` didn't make a Chapters choice appear (Game 1: Play / Erase only). The rig member never saw it either. |

## Rig-only findings (not player paths)

- A `warp` (the rig's forced room change) to some room numbers kills the process: 0x03, 0x09,
  0x15, 0x16, 0x1F and 0x2A from the bar, 0x0D from Hungover. Windowed, in 0x15, the heap grows by
  about 350 MB a second until the kernel kills it (heaptrack: `RT64::RDP::loadBlock`'s load
  operations and `RT64::Projection::addGameCall`, from one display list that doesn't end). Headless
  (no renderer) it stays flat. The forced warp leaves the game drawing nonsense, so this is not a
  path a player takes, but RT64 has no limit on one frame's work: if the game ever sent such a list on
  the phone, the app would be killed for memory instead of failing one frame.
- `--seconds` runs end with a segfault or D-Bus abort at quit on Linux. Desktop only.

## Needs the phone

- A quick double tap on a cutscene skips it once and then no more (the fix); the "Skipping" note.
- A tap on a B pad's hint, a thought-bubble tip and the gargoyle's talk, and that the reward or the
  next step still happens.
- The Chapters menu, and taps in it (they're the game's own menus, not RecompFrontend's).
- Windy from end to end, with the tap-to-skip on each of its scenes.

## Rig steps

`hungover-windy/rig-steps.patch` adds to team/rig's `rig.cpp`: `tap` (what a tap calls),
`pos`, `goto X Z [TOL] [FRAMES]`, `explore STEPS [SEED]` and `shot NAME`.
