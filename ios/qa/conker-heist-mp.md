# QA checklist: The Heist, the ending, Chapters, saves, game over, multiplayer

Branch `team/heist-mp`. Each item is marked **tested-on-Linux**, **code-review**
(read in the source, not run), **needs-phone** or **not-reached**, with what
happened. Nothing here was run on an iPhone.

## Saves (three slots, copy, erase)

- [x] **code-review** How the EEPROM save reaches the disk. The game's EEPROM
  writes go to librecomp's save buffer (`pi.cpp`); a thread writes the whole
  buffer out 10 ms after the last write, to `saves/<game id>.bin.temp`, then
  `finalize_output_file_with_backup` copied the old file to `.bak` and then
  **copied** the temp file over the save in place (`std::filesystem::copy_file`,
  overwrite). An app killed during that copy (iOS ends apps in the background
  without warning) could leave a cut-short `.bin`; the loader opens `.bin` first
  and falls back to `.bak` only when `.bin` can't be opened, so the short file
  would load and the rest of the EEPROM would read as zeros (lost slots).
  **Fixed**: `patches/n64modernruntime/0002-saves-replaced-by-rename.patch`
  renames the finished temp file over the save (one step on APFS and Linux).
  The same helper writes librecomp's config JSON files, which get the same fix.
  - **tested-on-Linux** (the helper alone, built with the patch): three saves
    in a row leave `s.bin` (newest) and `s.bin.bak` (the one before), no
    `.temp` left behind.
- [x] **tested-on-Linux** New game in slot 1, then Pause > Quit > Y: back to the
  save menu, and slot 1 shows its picture, play time and PLAY / ERASE;
  `saves/conker.n64.us.1.0.bin` (2048 bytes) and its `.bak` written. PLAY
  loads it and play goes on.
- [x] **tested-on-Linux** Erase: ERASE > Y/N, and the slot reads NEW GAME again.
- [x] **tested-on-Linux** How the game's menus take the stick (checked again, one
  push at a time with a screenshot after each): **each push of the stick steps
  the highlight one item, and it stays there after the stick is let go**; past
  the last item it wraps to the first. The D-pad doesn't move them. The Y/N
  prompts (Quit, Erase) start on N, so one push either way goes to Y and the
  next wraps back to N. An earlier note here said a choice only held while the
  stick was held: that was wrong. I erased slot 1 by the wrap: a push right
  from N lands on Y. A pad does the same, and a flick of the touch stick is one
  push, so there is nothing touch-specific to fix. **needs-phone**: that a
  flick of the floating stick counts once (a wobbly drag could count twice).
- [x] **tested-on-Linux** New game in slot 3, quit: slot 3 shows its picture and
  time (all three slots share the one 2 KB EEPROM file, rewritten with its
  `.bak` each time). Slot 2 not tried.
- [x] **tested-on-Linux** New game in slot 2, quit: saved. Then the game was
  started again (a new process): all three slots show their own picture and
  play time, and PLAY on slot 3 (after another relaunch) loads its game.
- [x] **tested-on-Linux** Copy: no copy choice anywhere I looked. A saved slot
  offers PLAY and ERASE, an empty one only NEW GAME, and the bar's menu has
  GAME1-3, MULTI, OPTIONS and CHAPTERS. So there is nothing to test, unless
  OPTIONS hides one (not opened).
- [ ] A save made at the Heist's checkpoints, loaded back:
- [ ] **needs-phone** Home button / app switch right after a save point, then kill
  the app from the app switcher: the save is there on relaunch.

## Chapters menu

- [x] **tested-on-Linux** The bar's menu turns (stick left/right) through
  GAME1, MULTI, OPTIONS, CHAPTERS, GAME3 (and GAME2). CHAPTERS opens the list
  of chapters; left from the first wraps round to the Heist, the last, which
  lists its four scenes, the end cutscene last. This was with a save that had
  every scene's bit set (the bitfield at *0x800D2E4C, as
  `local_achievements.cpp` reads it) and was saved by quitting.
- [x] **tested-on-Linux** A on the Heist starts its first scene: room 0x3B,
  the chapter's own cash (2210), play goes on, and the stick moves Conker.
- [x] **tested-on-Linux** Pause > Quit > Y from a replayed scene goes straight
  back to the Chapters menu, at the same chapter.
- [x] **tested-on-Linux** Picking the Heist's other scenes: on the Chapters
  menu, at the chapter, each push down steps to the next scene (A at once
  starts the first). The fourth, the end cutscene, starts in room 0x40 with
  the chapter's cash (32000).

## The Heist and the ending

- [ ] The bank (entrance, the vault, the lobby shoot-out, slow-motion leaps; the
  mouse/touch drag moves the crosshair in the leaps, `frontend.cpp` issue #85):
- [x] **tested-on-Linux** (partly) The Heist's third scene from Chapters: a tap
  skips its cutscene in room 0x40 and play starts in the fight's arena.
  Not fought: left idle, the game went back to the bar after about five
  minutes, most likely a death in a replay. After that the room read 0x1D
  while the screen still showed the arena and the stick turned its camera;
  unclear, not confirmed as a bug (no crash, inputs answered). **needs-phone**
  or a hand-driven rig run: the fight itself, and what a death in a chapter
  replay does.
- [x] **tested-on-Linux** The ending, untouched (a run with no taps, the state
  logged every 10 s): room 0x40, cutscenes 0x12 and 0x13; then the throne
  room, 0x18, cutscenes 0x10, 0x11, 0x12 and 0x13; then the credits (room
  0x3B, about 7.5 minutes at the rig's pace); then the bar's menu (0x1D).
- [x] **tested-on-Linux**, **bug, fixed** Tap-to-skip during the ending: taps on
  0x40's cutscenes skip to the throne room, as the game goes there anyway. A
  tap on the throne room's 0x11 ended the ending: the game went to room 0x40
  with Conker free to walk, no credits, and no way back to the menu but
  Pause > Quit. Fixed in `ios/app/conker_ios_game.cpp`: a tap leaves the
  throne room's cutscenes 0x0F to 0x13 alone (the game over, as before, and the
  ending's four); the story's first cutscene there (0x01) still skips. The
  ending's throne-room part now plays out, about five minutes at the phone's
  pace, where it could be skipped before.
  - **tested-on-Linux** with the fix: the end scene replayed from Chapters with
    a tap every 5 s. 0x40's cutscene skipped to the throne room; there 0x10 to
    0x13 played through with no skip, and the credits rolled.
- [x] **tested-on-Linux** Tap-to-skip on the story's first cutscene (room 0x18,
  cutscene 01, one the game marks unskippable): skipped, `[ios] cutscene
  skipped (room 18)`, and play went on in room 0x29. So the game-over exception
  (room 0x18 **and** cutscene 0x0F) does not catch the throne room's opening.
- [x] **tested-on-Linux** Skip Intro (through the iOS hooks, built into the
  Linux host by the rig): `[ios] intro skipped`, the save menu up with no
  button pressed.
- [ ] Tap-to-skip on each Heist cutscene:
- [ ] Render or audio glitches specific to these levels:

## Reaching the Heist on the rig

- [x] **tested-on-Linux** The game's scene table (D_80087430, 204 rows of 20
  bytes) gives the room of each named scene in the second byte of its third
  word: the story's start 0x18 (the throne room), the opening 0x21, the bar
  0x1D, and the Heist's scenes rooms 0x35-0x3A and 0x40 (the vault 0x3A, the
  alien fight and the credits 0x40). One late row (scene number 0x73) is room
  0x18 too: possibly the game over, in the throne room, as the skip hook
  assumes.
- [x] **tested-on-Linux** The rig's `warp` (the game's own room change,
  `func_1501C730(6, room, ...)`, as Skip Intro uses it) reaches room 0x39 (an
  outdoor path; arguments 0xD001 or 1 gave another entrance, a tunnel). A
  warp to room 0x40 with a made-up fourth argument (0xD001) crashed the game
  (`func_150054C4`): the rig's bad argument, not a port bug.

## Game over

- [x] **code-review** `conker_skip_cutscene_result` (ios/app/conker_ios_game.cpp)
  leaves the cutscene alone when the room is 0x18 (the throne room) and the
  cutscene byte at 0x800C35E8 is 0x0F; every other cutscene is skipped by a tap
  within 600 ms. Still to confirm in the game that 0x0F in 0x18 is exactly the
  game over and not also an ending scene the player might want to skip.
- [ ] **not-reached** The game over. Lives (0x800D2144) set to 0 and health
  (0x800CC49A) to 0 in play did nothing: health 0 is "already dying" to the
  game (CBFD-Recompiled's cheats mod), so the death has to come from play,
  which I couldn't stage blind. The scene table has a late scene in the
  throne room (number 0x73), which fits the hook's "room 0x18, cutscene 0x0F",
  and 0x0F is not among the ending's cutscenes (0x10-0x13), but the game
  over's cutscene number is still unconfirmed. A second try, from a tip that
  room 0x35's entrances 2 and 3 drop Conker into a deadly spot: in play from
  slot 1, lives set to 0, then the rig's warp to 0x35 with 2 and then 3 as the
  entrance (`func_1501C730`'s third argument). Both put him on a slope, alive
  (health stayed 6), and walking about didn't kill him. A third try, warping
  to the room's checkpoint (entrance 4) first as the Sloprano checklist did,
  went no better (the log didn't show the second warp taking). Left as a
  phone check. **needs-phone** (or a rig run
  that loses the last life): the game over plays, isn't skipped by a tap, and
  a press ends it to the menu.

## Skip Intro after the game returns to the title

- [x] **code-review** `skip_state` only goes Logos -> Bar -> PressingStart ->
  Done once per launch. If the game goes back through its boot rooms later
  (after the credits, or a quit to the title), the intro plays normally; a tap
  should still skip its cutscenes. To confirm in the game.

## Multiplayer

- [x] **code-review** How ports are given out (`frontend.cpp`, single-player
  mode, which CBFD-Recompiled always sets: nothing calls
  `set_single_player_mode(false)`, so recompinput's own multiplayer menus never
  take over). Port 1 is always plugged in and gets the keyboard, the touch
  controls (`patches/cbfd/0001`, port 0 only) and the first controller to press
  a button; each further controller takes the next port when it presses a
  button. Ports 2-4 report as plugged in only while that many controllers are
  connected.
  - So on iOS: **touch is player 1 only**. Multiplayer needs at least one
    controller per extra player, and **the first controller joins player 1
    alongside touch** (its input is merged with the touch controls), so touch +
    one controller is still one player; two players need two controllers (or
    touch + two, with the first pad on player 1).
  - The touch controls' skip-intro Start press goes to port 1 only.
  - The mouse (touch drags, the gyro) is player 1's only (`look_aim.cpp`); in
    multiplayer the mouse camera and aiming apply to player 1's view only.
- [x] **tested-on-Linux** MULTI (in the bar's menu) is a ring of seven modes,
  the Heist among them, and Back. Its first item, which I took for locked,
  opens a setup with a level list and then the join screen (P1 joined); that
  match did not start within my steps.
- [x] **tested-on-Linux** Heist with one port: the join screen shows P1 joined
  and P2-P4 not, as it should with only port 1 plugged in; the team screen
  takes P1 alone, and the match starts. Its intro cutscene (room 0x1A) is
  skipped by a tap (`[ios] cutscene skipped (room 1A)`); then the round timer
  runs and the stick moves the player. The pause menu (Restart / Quit /
  Continue) works; Quit > Y goes back to the mode's team screen.
- [x] **tested-on-Linux** War with one port: P1 joins, the match starts (room
  0x2D), a tap skips its intro, the timer runs.
- [ ] **not-reached** The other modes. Two scripted passes picked the wrong
  items: at the rig's few frames a second, the walk into the modes' room takes
  several seconds, and about one push in three went unread, so the ring
  stayed put. They need a hand-driven pass (or the phone).
- [ ] **needs-phone** Two or more MFi/Xbox/PlayStation controllers: each joins its
  own port by pressing a button; a controller disconnecting mid-game gives up
  its port and the ones after it move up (by design, `frontend.cpp`).

## The Linux rig used here

`ios/qa/rig/rig_driver.cpp` (code only, no game data): built into
CBFD-Recompiled's Linux host in place of `ios/app/conker_ios_game.cpp`, which it
includes, so the iOS hooks run as on the phone. It reads commands from the file
named by `$CONKER_RIG_CMD` and feeds them to the same entry points the touch
controls use (`set_touch_input`, `request_skip`), plus `state`, `peek`, `poke`,
`scenes_all` and `warp`. The build also applies `patches/cbfd-recomp/0001` and
`patches/cbfd/0001` (its input and frame-count hunks under a Linux-only define)
and calls `rig_frame` from `widescreen.cpp`'s `conker_frame_dl_begin`. It ran
in Xvfb with lavapipe (RT64 on Vulkan) at 640x480.
