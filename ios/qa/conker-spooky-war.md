# QA checklist: Spooky and It's War

Member: team/spooky-war. Status key: **tested-on-Linux** (CBFD-Recompiled built on Linux from the
owner's ROM with conker-ios's patches/cbfd-recomp hooks and patches/cbfd, plus ios/app/conker_ios_game.cpp
built in; no touch view, taps fed through `conker::ios::request_skip`), **code-review** (read, not
run), **needs-phone**, **not-reached**.

How the Linux runs reach the chapters: a rig-only driver (not in the repo) starts a scene the way
the game's Chapters menu does (func_151E30C4's chapter path: D_8008FDB4 set, the scene's index in
the halfword D_8008FDAC, D_800E0A88 the deferred call), once the intro is skipped. Each run logs
room changes, the playing cutscene (D_800C35E8) and Conker's state (gObjects[0] +0x4).

Rig notes (Linux only, not the phone): `--seconds` quits with a crash or a hang in ultramodern's
thread shutdown (`run_next_thread_and_wait`, signal 11) after the null renderer shuts down, in most
runs; the game had already stopped. The data folder sits next to the executable
(`host/build/conker_data`), so parallel runs must each have their own copy or link.

## Input shared by both chapters (aiming)

| Item | Status | Notes |
| --- | --- | --- |
| Touch left stick feeds the N64 stick (frontend.cpp, patches/cbfd/0001) | code-review | Overrides the controller's stick only when not centred. |
| Touch right stick and drags go in as mouse movement (`recompinput::add_mouse_deltas`) | code-review | Mouse: Sensitivity defaults to 100% on iOS (patches/cbfd/0001, look_aim.cpp), so they aim in R-Look, the shotgun and the scope, and turn the camera (Mouse: Turn the Camera, On). |
| Gyro (GYRO TOUCH / ON) goes in as mouse movement too | code-review, needs-phone | Not recompinput's gyro, so Gyro: Sensitivity and Gyro: Invert in the menus don't affect it; Mouse: Invert does. Feel needs the phone. |
| **Aiming: Swap Sticks with the touch stick** | **bug, fixed** | The touch stick was written into the N64 stick after read_port's swap, so while aiming it aimed as well and nothing moved Conker (both touch sticks aimed). Now, while swapped, it presses the C-buttons as the keyboard's keys do, minus C-Left/Right while Z turns the shotgun's aim. Needs the phone to confirm the feel. |
| Aiming: Lock-On (shotgun on zombies) | code-review | `conker_aim_lock_on` zeroes $t1 when Off; input-independent, same on iOS. |
| Aiming: Reticle (recompui context, takes no mouse) | code-review | Doesn't hide the touch controls (`controls_wanted` checks mouse capture only). |

## Tap-to-skip (ios/app/conker_ios_game.cpp, hook in func_1501E05C)

| Item | Status | Notes |
| --- | --- | --- |
| Skip Intro (logos, then the bar with Start pressed) | tested-on-Linux | Headless: room 25, then 1D, "[ios] intro skipped" about 0.4 s in. |
| A tap on the open screen (stick areas included) skips the playing cutscene | tested-on-Linux (the hook), needs-phone (the touch) | The game asks func_1501E05C every frame of a skippable cutscene (its caller func_1501E1B4), and the hook answers yes after a tap. |
| **A tap in play just before a cutscene began skipped it unseen** | **bug, fixed** | `request_skip` held a tap for 600 ms whether or not a cutscene was playing, and the game asks from a cutscene's first frame, so one that began within 0.6 s of a tap (walking into it, tapping to look) was skipped at once. Seen on Linux as "cutscene skipped" on the first frame of a scene's cutscene with taps every second. A tap now counts only while one plays. |
| Skipping every cutscene in Spooky and It's War leaves the chapter playable | pending rig | |
| Game over (throne room 0x18, cutscene 0x0F) is not force-skipped | code-review | |

## Scene runs (Linux)

Scenes by their index in the game's scene table (names only where CBFD-Recompiled's own
local_achievements.cpp has them). Each scene started as the Chapters menu does, with a tap every second (only counted while a cutscene
plays), 50 to 60 s headless; key ones again in a window (RT64 on lavapipe, Xvfb, a frame every 20 s,
looked at to see whether play had resumed; frames kept out of the repo). "Skips" counts the hook's
"cutscene skipped" lines. No run crashed in play: every crash was after `--seconds` quit (above).

| Scene | Chapter | Room(s) | Skips | Result |
| --- | --- | --- | --- | --- |
| 0xA6 Horror Intro | Spooky | 41 | 1 | tested-on-Linux: window shows Conker in play in the first room after the skip. |
| 0xA7 | Spooky | 41 | 0 | tested-on-Linux (headless): loads, no crash. |
| 0xA9 Count Batula | Spooky | 3C | 1 | tested-on-Linux: window shows play resumed in bat form after the skip. |
| 0xAB Zombie Fest | Spooky | 3C | 0 | tested-on-Linux: window, in play. |
| 0xAD | Spooky | 3C | 0 | headless, loads, no crash. |
| 0x8A Beach Assault Bloodbath | It's War | 04 | 1 | tested-on-Linux: window, in play after the skip. |
| 0x8D | It's War | 04, then 13 | 2 | tested-on-Linux (headless): skips the cutscene, moves on to room 13 and skips its cutscene too. |
| 0x8E | It's War | 1B | 1 | headless, loads. |
| 0x90 | It's War | 1E | 0 | headless, loads. |
| 0x91 | It's War | 26, then 2F | 2 | headless, skip carries on to the next room. |
| 0x92 | It's War | 26 | 0 | headless, loads. |
| 0x93 / 0x94 Saved Private Rodent | It's War | 1C | 1 / 0 | headless, loads. |
| 0x96 | It's War | 1C | 0 | headless, loads. |
| 0x9A / 0x9B A Tank Too Far | It's War | 0E | 0 | tested-on-Linux: window (0x9B) shows Conker in play in the tank's level. |
| 0x9C | It's War | 28 | 0 | headless, loads. |
| 0x9E / 0x9F | It's War | 13 | 0 | headless, loads. |
| 0xA1 | It's War | 23 | 1 | headless, loads, skipped. |
| 0xA2 War Boss / 0xA3 | It's War (the Experiment's lead-up) | 23 | 0 | tested-on-Linux: window, Conker in play in the arena. |
| 0xA4 | It's War | 2F | 1 | headless, loads, skipped. |
| 0xC1 | (not It's War) | 06 | 0 | Loads an early outdoor area, not the Experiment: not my chapter. |

Not covered on Linux: playing a chapter through from a skip to the next scene (it needs a person or
long input scripts), the chapter's saves (the game saves as scenes are reached; librecomp's EEPROM
file, shared with the other chapters' checks), and audio.

## Spooky

| Item | Status | Notes |
| --- | --- | --- |
| Chapter entry (0xA6), its cutscene skipped | tested-on-Linux | In play after the skip (window). |
| Graveyard and zombies, shotgun (0xA7, 0xAB) | tested-on-Linux (loads), needs-phone (aiming) | Aiming with the touch right stick, drags and gyro, Lock-On and Swap Sticks: see the input table. |
| Count Batula, bat transformation (0xA9) | tested-on-Linux | Play resumes in bat form after the skip (window). Flying with the touch stick: needs-phone. |
| Barrel ride (0xAD) | tested-on-Linux (loads) | Leaving Spooky after it: CBFD-Recompiled's render_fixes.cpp has a fix for a crash there (issue #98); not played through here. |
| Save / load in the chapter | not-reached | |

## It's War

| Item | Status | Notes |
| --- | --- | --- |
| Beach landing (0x8A, 0x8D) | tested-on-Linux | In play after the skip (window); 0x8D's skips carry on into the next room. |
| Tediz, tunnels, the gun nest, Private Rodent (0x8E to 0x96) | tested-on-Linux (loads) | Headless only. |
| Tank (0x9A to 0x9C) | tested-on-Linux | In play (window, 0x9B). Driving and the tank's aiming with touch: needs-phone. |
| The Experiment's lead-up (0xA1 to 0xA4, War Boss room 23) | tested-on-Linux | In play in the arena (window, 0xA2). The fight itself not played. |
| Save / load in the chapter | not-reached | |

## Second round (team/rig's scripts, with two local steps)

Run with team/rig's rig.cpp and cbfd-rig.patch on top of this branch's patches, in my own build.
Two steps were added locally and are not in the repo: `look DX DY N [BUTTONS]` (mouse movement each
frame, as touch_controls.mm's addLook sends the touch right stick, drags and gyro) and `aim` (logs the
played camera's yaw, D_800DBFF0 +0x37C, and its pivot at Conker's feet, +0x2A4). Mouse: Sensitivity
set to 100%, the iOS default. Scripts: ios/qa/rig/scripts/spooky-war/.

| Item | Status | Notes |
| --- | --- | --- |
| Touch-path aiming (right stick, drags, gyro) in R-Look, Spooky 0xAB | tested-on-Linux | Holding R, 450 px of mouse movement right over 30 frames turned the yaw 41 to 43 degrees (45 expected at 0.1 degree a pixel, less the game's smoothing); the same left brought it back; with R+Z the same; let go, the camera came back. |
| Aiming: Swap Sticks fix | tested-on-Linux (partly) | R held, the touch stick sideways for 45 frames: Swap Sticks Off, the view turned 146 degrees (the stick aims); On, about 20 to 56 degrees, the C-buttons' turn (the stick presses the C-buttons, as fixed). Walking while swapped needs the shotgun's aiming state, not reached here: needs-phone. |
| Memory, 30 minutes in Spooky's zombies (walking, aiming, firing, taps) | tested-on-Linux | Resident set 95 MB, flat: +0.0 MB/h over the second half; threads 15, files 5. |
| Memory over level changes: every Spooky and It's War scene in turn, from the bar each time | tested-on-Linux | 525 scene starts in 25 minutes, resident 96 MB, flat (+0.0 MB/h, anonymous memory and heap flat). |
| **Audio after an interruption** | **bug, reported** | Window run, SDL's disk driver (drains in real time). Normal play: the queue holds at 736 to 960 frames, the game pushes about 22,200 a second. The device paused 30 s (SDL does that on iOS for an audio-session interruption: a call, Siri, an alarm): the game keeps pushing, the queue grew about 20,000 frames a second to 514,000 (23 s of sound), and after resuming drained only about 2,500 a second net: the sound lags the picture by about 27 s for minutes. Sent to the lead for the audio queue cap another member is working on (suggested: clear the queue past a quarter second before queuing). Not fixed on this branch, to avoid a clashing patch. |
| Save states inside Spooky (Count Batula 0xA9): one save, then 50 loads with play between | tested-on-Linux | Window run: all 50 loaded ("Loaded the state in slot 1"), still in room 3C; memory flat over the loads (-0.1 MB/h resident, +0.0 anonymous, over the second half). |
| Game over in these chapters | tested-on-Linux | Random input got Conker killed twice: room 0x18, then back to the bar's menu (room 0x1D) a few seconds later, not stuck in the throne room. |
| Saves on disk | covered elsewhere | librecomp writes a temp file and copies it over the save (not a rename); team/ios-layer's dff6071 makes it a rename with a fallback to the backup. |
| Count Batula's fight, the tank driven, scene-to-scene play | not-reached | Needs a person (or input scripts written against the screen); blind scripts die or wander. |

## Checks only the phone can do

1. Aiming: Swap Sticks on, aim the shotgun in Spooky: the touch stick walks and strafes, the right stick and drags aim (the fix above).
2. With Swap Sticks, hold Z with R: the touch stick only walks forward and back.
3. Gyro (GYRO TOUCH and ON) aiming the shotgun; Mouse: Invert affects it, Gyro: Invert doesn't (it goes in as the mouse).
4. Lock-On Off with the touch right stick: the aim stays where you put it.
5. Tap to skip in a cutscene: "Skipping" toast, skipped. Tap in play then walk into a cutscene at once: it plays (the fix above).
6. Bat flight in Count Batula's mansion, and the tank, with the touch stick.
7. Sound after an interruption (a call, Siri, an alarm) mid-level: it should stay in step with the picture (see the audio row).
