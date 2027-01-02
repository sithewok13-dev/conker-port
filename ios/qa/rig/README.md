# The QA rig (Linux)

CBFD-Recompiled built for Linux the way the iOS app has it: conker-ios's patches on top of
Conker's own (patches/cbfd-recomp's hooks in the game code, patches/cbfd, patches/n64modernruntime,
patches/rt64, patches/recompfrontend), and the app's own game hooks (ios/app/conker_ios_game.cpp:
Skip Intro, tap to skip cutscenes). plume's patches are Metal only and aren't applied: RT64 renders
with Vulkan here. On top of that, `cbfd-rig.patch` and `rig.cpp` add the rig's hooks: an input script,
room warps, save state requests and a memory log. None of it is in the iOS app.

This folder holds no game data. The rig puts the decrypted ROM, the generated game code and the
builds in `$RIG_DIR` (default `~/conker-rig`), outside the repository. Never copy anything from
there into the repository.

## Setting it up

```sh
ios/qa/rig/setup.sh --passphrase-file /path/outside/the/repo/passphrase
```

It installs the packages it needs (apt), decrypts `rom/conker.z64.gpg` into `$RIG_DIR/rom`, clones
CBFD-Recompiled at conker-ios's pinned commit with its submodules, applies the patches, generates
the game code, and builds two hosts (about 25 minutes on 4 cores):

- `host/build-asan`: RelWithDebInfo with AddressSanitizer and LeakSanitizer (the host, runtime,
  RT64 and RecompFrontend; not the recompiled game code, whose memory is the mapped RDRAM).
- `host/build-vk`: RelWithDebInfo, no sanitizer, for lavapipe and long runs at full speed.

`--asan` or `--vulkan` builds only one. Both take `--headless` at run time (a null renderer).

## Running it

```sh
ios/qa/rig/run.sh [--asan|--vk] [--window] [--script FILE] [--seconds N] [--out DIR] [--screenshot-every N]
```

- Headless (the default): no renderer, window, sound or menus; the game runs at its own pace.
  For memory, leaks and long runs.
- `--window`: RT64 on Mesa's lavapipe (software Vulkan) in Xvfb at 1280x720, with
  RecompFrontend's menus. A few frames a second. `--screenshot-every N` saves the screen to the
  out folder every N seconds (ImageMagick's `import`). Screenshots show the game's art: keep them
  in the rig's folder and put only what a bug report needs into a report.
- `--out DIR` (default `$RIG_DIR/out`) gets `game.log`, `memlog.csv` and ASan's `asan.*` reports.

`python3 -I ios/qa/rig/memreport.py OUT/memlog.csv --marks` summarises a memory log: start, peak
and end of each column, the growth per hour over the run's second half, and the memory at each
room change and mark.

The memory log (a row a second; `--interval-ms` to change) has the resident set (`rss_kb`), its
anonymous part (`rss_anon_kb`: the heap and mapped memory, not the executable's pages), the heap in
use and mapped (ASan's own counts in build-asan, glibc's `mallinfo2` in build-vk), threads and open
files, the game frame, the room in play (D_800BE9F0) and what the script marked since the last row.

## Input scripts

`--script FILE` runs a script, one step after another, on the game's thread as each frame starts
(`conker_frame_dl_begin`). Frames are the game's own (it runs at about 30 a second in play). `#`
starts a comment.

| Step | What it does |
| --- | --- |
| `wait N` | N game frames |
| `sleep S` | S seconds of wall time |
| `press BUTTONS N` | hold buttons for N frames, then let go. `A+B`, names: A B Z START L R DU DD DL DR CU CD CL CR |
| `stick X Y N` | the stick (-1 to 1, up positive) for N frames |
| `hold BUTTONS N X Y` | buttons and the stick together |
| `wait_room SCENE [N]` | until that scene (hex, e.g. `0x1D`) is in play, at most N frames (default 3600) |
| `warp SCENE` | ask the game for a scene, as Skip Intro asks for the bar: `func_1501C730(6, scene, 0, 0, 1)`. Only scenes the game itself loads: an arbitrary number (0x0D) crashes the game code |
| `skip` | a tap: the app's tap to skip the playing cutscene (`conker::ios::request_skip`) |
| `unlock_chapters` | set every scene's bit in the loaded save, so the Chapters menu lists them all |
| `dump_scenes` | print the scene table (index, its words, name) to the log |
| `save_state N`, `load_state N` | ask for a save state save or load of slot N, as F5 / F7 would |
| `poke8 ADDR V`, `poke32 ADDR V` | write the game's memory (N64 addresses, e.g. `0x800D2144`) |
| `poke8ptr PTR OFF V` | a byte at OFF from the address stored at PTR (skipped while PTR holds 0) |
| `leak_check` | LeakSanitizer's check now (build-asan): memory nothing points to any more, reported to `asan.*` in the out folder. Use it in place of the report at exit, which the exit bug below stops |
| `mark TEXT` | a line in the log and the memory log |
| `repeat N` ... `end` | loops (nestable) |
| `quit` | end the run |

The input goes through the iOS app's own path (`conker::ios::set_touch_input`, read by the input
poll as the touch controls are), so Skip Intro's Start press and the touch state are the app's.
`scripts/` has: `boot.txt` (boot to the bar's menu and dump the scene table), `states.txt` (a save
state, then 200 loads of it), `cycle.txt` (Game 1 from the bar's menu into the first level and back to
the menu by a save state, in a loop), `rooms_tour.txt` (every room the Chapters menu loads, in the
menu's order, in a loop: the chapters' starts among them), `rooms_laps.txt` (12 of them, lap after
lap, each lap from a save state: whether RT64's memory levels off), `play.txt` (an hour of walking, jumping and
attacking in the first level, with `--seconds 3600`) and `idle.txt` (the bar's menu, idle).

## What comes from Linux and what needs the phone

The rig runs the same game code, runtime, RT64 front end and RecompFrontend as the phone, but
RT64's Vulkan back end instead of plume's Metal one, no touch UI (ios/app/touch_controls.mm,
ConkerGame.mm) and no iOS memory limits. Memory measured here is the portable part; Metal's
resources, the app's UIKit side and jetsam limits need the phone (Xcode's memory gauge or
Instruments).

## Known rig quirks

- The program doesn't always exit cleanly at the end of a run (`quit` or `--seconds`): ultramodern's
  timer thread is detached, and at exit the static timer context's destructor waits on the condition
  variable the thread is still waiting on (a hang), or the thread wakes into freed state (signal 11 in
  `timer_thread`). Desktop exit only; the iOS app is never quit this way. The logs are complete by then.
- Warp only to scenes the game loads itself (see `warp` above). Even then a warp skips the game's
  own way out of a room: 0x36 crashes at once, and a chain of 25 to 40 warps wears the game's heap
  down until its allocator crashes. Start long warp runs from a save state now and then.
