# QA checklist: the iOS app layer (team/ios-layer)

Reviewed Jan 1, 2027, by reading the code of main (f12f2ca), with SDL 2.32.10, CBFD-Recompiled,
N64ModernRuntime, RecompFrontend and plume as pinned. No Linux run covers this layer: all of it
is UIKit, Metal or CoreMotion code. Nothing here was built or run: there is no Mac or iOS SDK in
this session, and no iOS CI build was asked for. The sote-ios comparison was not done (that
repository couldn't be attached to this session).

Marks: **reviewed** (read, nothing wrong found), **fixed** (a commit on this branch),
**needs-phone** (only a device can show it), **noted** (a risk, left as it is).

## Startup (ios/app/ConkerGame.mm)

- reviewed: the log goes to Documents/conker-log.txt, unbuffered, new on each launch.
- reviewed: APP_FOLDER_PATH is Documents; recompui reads it (recompui/src/util/file.cpp), so
  graphics.json, mouse_gyro.json and saves/ sit at Documents' top, where the migrations look.
- reviewed: the two one-time settings migrations (graphics: 480p at 60; mouse: sensitivity 100).
  Each sets its flag before it reads the file, so a fresh install (no file yet) is marked done
  and keeps the new defaults, and a file that doesn't parse is left alone for good. Both write
  atomically (NSData writeToFile:atomically:). needs-phone: an install over 0.3.0 (the log
  line "graphics: 480p ... once").
- reviewed: SDL hints: landscape only, home indicator auto-hidden, audio plays on silent, the
  accelerometer not a joystick.
- noted: SDL_HINT_IOS_HIDE_HOME_INDICATOR is "1" (hidden), not "2" (hidden, and system edge
  swipes deferred). START sits close to the bottom edge (12 pt on an iPhone SE), so a thumb sliding off it downwards
  can send the app home. needs-phone: whether that happens in play. "2" makes the first swipe
  up from the bottom only show the indicator.
- noted: the game's Info.plist has no UIApplicationSceneManifest (SDL 2 uses the old app
  lifecycle). Fine with the macos-15 runner's SDK; Apple has said apps built with an SDK after
  iOS 26 must use scenes, so moving CI to a newer Xcode needs a look first.

## ROM import (ios/app/rom_import.cpp)

- reviewed: a stored ROM in Documents wins; otherwise the first .z64/.v64/.n64 in Documents,
  or the first ROM inside a .zip (extracted to tmp), goes to the game as --rom. Directory
  errors end the loop quietly and give the "copy your ROM" message.
- noted: a wrong ROM (another region) is found and passed on; the game refuses it and the app
  says "make sure it's the USA version". needs-phone: that message shows once, not twice.
- noted: the .zip's extracted copy in tmp is left there after the game stores the ROM (up to
  32 MiB of tmp, which iOS clears itself).

## Events and the background (ConkerGame.mm's SDL event filter, patches/plume/0007)

- reviewed: SDL sends SDL_APP_WILLENTERBACKGROUND from applicationWillResignActive and
  SDL_APP_DIDENTERFOREGROUND from applicationDidBecomeActive (SDL_video.c), through the filter,
  on the main thread. So GPU work also pauses for Control Center, Notification Center, an
  incoming call banner and Siri, not only for app switches.
- reviewed: plume waits (10 ms sleeps) before acquiring a drawable, presenting and submitting,
  on RT64's thread, never on the main thread.
- noted: nothing on the main thread may wait for RT64's thread while it's paused, or the app
  can't hear that it's active again. I found no such wait, but this can only be proven on the
  phone. needs-phone: during play, pull down Control Center and close it; pull down
  Notification Center; switch apps and back; lock and unlock; take a call or set a timer to go
  off. Each time the game must carry on, and the log must show "paused" then "resumed".
- fixed: memory warnings. Nothing reacted to them (no SDL_APP_LOWMEMORY handler anywhere in
  the app, CBFD-Recompiled, N64ModernRuntime or RecompFrontend). The game can't let go of
  memory on demand, but the log now says how close the app is to iOS's limit
  (`[ios] memory warning: N MiB in use, M MiB more allowed`), and `[ios] iOS is ending the app`
  when it's told it will end. The 5-second frames line now carries the same two numbers, so
  growth per level shows in any log. needs-phone: play through a few level changes and read
  the log's memory column.

## Saves across app kills

- reviewed: librecomp's saving thread (pi.cpp) writes the EEPROM to saves/<game>.bin within
  about 10 ms of the game writing it (up to 128 writes coalesced), through a temp file
  (files.cpp: write .temp, copy the old file to .bak, copy .temp over the file).
- noted: that last step is a copy, not a rename, so a kill in the middle of it leaves a short
  file, which is then read as it is (the .bak is used only when the file can't be opened). The
  EEPROM is 2 KiB, so the window is tiny; the memory/saves member may want a rename there
  (patches/n64modernruntime), which needs the game run to prove.
- needs-phone: save at a checkpoint, then at once swipe the app away; open it again and check
  the save is there. Same after the app is killed while in the background.

## Touch controls (ios/app/touch_controls.mm)

- fixed: installing. The controls went into the first window with a root view controller.
  SDL shows a launch screen window of its own until the first frames and keeps it (hidden)
  while it fades; the search could find it first, and then the controls would never show.
  Now only SDL's own window (SDL_uikitviewcontroller) takes them.
- fixed: the gyro. CoreMotion ran at 100 updates a second from launch to exit, gyro off or
  not, in menus too; every update was then dropped. It now runs only while the gyro is on and
  the controls show. needs-phone: GYRO OFF / TOUCH / ON still turn the camera as before, and
  again after opening and closing a RecompFrontend menu.
- fixed: the gyro's up and down could be the wrong way round until the phone was next turned:
  the side was taken from UIDevice's orientation, which is unknown just after launch and stays
  so while the phone lies flat. It now falls back to the side the screen is shown on.
  needs-phone: launch with the phone held landscape right (camera on the right), gyro on: tilting
  the top away looks down.
- fixed: a tap during play skipped the next cutscene if it began within 0.6 s (say, a tap to
  look just as Conker walked onto a trigger), even a first-time story cutscene. A tap now asks
  for a skip only while a cutscene plays (the game asks about skipping every frame, as
  CBFD-Recompiled's skip_cutscenes mod says). needs-phone: a tap skips a cutscene, with the
  "Skipping" note, and a tap just before one starts doesn't.
- reviewed: the left stick (floating, dead zone 0.15, radius 60), the right stick (the band
  between 42% and 74% of the width), looking by drag, buttons following the finger, START's
  tap and 0.45 s hold, the tray's holds (OPACITY resets to 100%, FPS switches 60/120), the
  opacity slider's own hit testing, touches cancelled (no taps fire).
- reviewed: when the controls hide (RecompFrontend's menus capture the mouse: a locked call
  into recompui), every touch is dropped and the game gets no input; when hidden, hitTest
  passes every touch to SDL's view.
- reviewed: the iPhone SE (667 x 375 pt, no insets) layout, by working out the positions: the
  tray's five buttons end at x 467, clear of B's left edge (485); the tray (y 271-303) is clear
  of START (y 327-362); C-up (y 110-148) clear of R (y 26-62). needs-phone: the same by eye,
  and the opacity row above the open tray.
- reviewed: notched and Dynamic Island screens: every position starts from safeAreaInsets.
  needs-phone: L, Z and the D-pad clear of the island on either side; START clear of the home
  indicator.
- noted: the controls stay up with a controller connected (both feed player 1: buttons are
  combined, the touch stick wins only while pushed). needs-phone: a controller connected and
  disconnected mid-game keeps working (frontend.cpp opens and closes it from SDL's events);
  whether to hide the controls while one is connected is the owner's call.
- needs-phone: FPS readout (FPS | Game) and 60/120 switching on a ProMotion phone, and in Low
  Power Mode (stays 60).

## The game side (ios/app/conker_ios_game.cpp, patches/cbfd-recomp/0001)

- reviewed: Skip Intro's states (logos, bar, pressing Start from the bar's timer 20 to 60).
  The hook addresses and RAM addresses match CBFD-Recompiled's mods/skip_intro. needs-phone
  (or a Linux run): Start Game goes to the save menu.
- reviewed: the cutscene hook leaves the game over (room 0x18, cutscene 0x0F) to the game.
- reviewed: touch input is read on the game's input poll through atomics, OR'd into player 1.

## Frame pace

- reviewed: the main loop waits its millisecond in the run loop (patches/n64modernruntime);
  the display link (common modes) keeps firing. RT64 presents from its own thread; plume's
  nextDrawable blocks there, not on the main thread.
- reviewed: set_max_fps sets the Manual rate through recompui's config, on the main thread,
  retried once a second until the config is up.
- needs-phone: smooth 60 with no hitches when touching (UIKit delivering touches while the
  loop runs), and 120 on ProMotion.

## HUD and widescreen on notched screens

- noted: RT64 draws the whole screen, under the notch and the rounded corners. The game's HUD
  stays in its 4:3 middle; CBFD-Recompiled's widescreen fixes move some sprites (bubbles, bees)
  into the widened sides, 8 px from the edge. needs-phone: on a notched phone, whether any HUD
  or notice sits under the notch or a corner, with widescreen on.

## Info.plist (ios/InfoGame.plist.in)

- reviewed: landscape only on iPhone and iPad, full screen, status bar hidden, Files sharing
  on, CADisableMinimumFrameDurationOnPhone (for 120 Hz), indirect input events (iPad
  pointer). CoreMotion's device motion needs no usage string; no background modes are wanted.

## Phone checks, in short

1. Switch apps, Control Center, Notification Center, lock, a call: the game carries on.
2. Save, swipe the app away at once, reopen: the save is there.
3. Taps skip cutscenes; a tap just before one doesn't.
4. Gyro (each mode) after a menu; launched in landscape right: up and down the right way.
5. iPhone SE and a Dynamic Island phone: every control reachable, nothing under the island.
6. A controller connected and disconnected mid-game.
7. The log's memory column across several level changes; any memory warnings.
8. START near the bottom edge: no accidental trips home.
9. HUD under the notch, widescreen on.
