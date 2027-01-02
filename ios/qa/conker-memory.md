# QA: memory, leaks, long sessions, the save path

The shared Linux rig (ios/qa/rig) and what it measured. Everything here is from Linux unless it
says needs-phone: CBFD-Recompiled with conker-ios's patches and the app's game hooks
(ios/app/conker_ios_game.cpp), built with clang 18. Headless runs use a null renderer; window runs
use RT64 on Mesa's lavapipe (software Vulkan) in Xvfb, where plume's Metal back end is replaced by
Vulkan. Numbers are in MB of the host heap in use (ASan's count, or glibc's `mallinfo2`), the
resident set (RSS), and the resident part of the game's RDRAM.

Marks: **tested-on-Linux**, **needs-phone**, **not-reached**.

## Rig

| Item | State | What happened |
| --- | --- | --- |
| Rig builds (ASan/LSan headless, RelWithDebInfo for lavapipe) | tested-on-Linux | `setup.sh`; all conker-ios patches stack on CBFD-Recompiled's (plume's are Metal only, not applied) |
| Boot with the app's Skip Intro to the bar (0x1D) | tested-on-Linux | under a second headless; the intro is skipped and Start pressed for the save menu |
| Tap to skip cutscenes (the app's `request_skip`) | tested-on-Linux | new game's throne room (0x18) and first level (0x29) cutscenes skipped |
| RT64 on lavapipe in Xvfb | tested-on-Linux | renders (llvmpipe device); the bar, the menu, the logos and the opening look right |
| Exit at the end of a run | tested-on-Linux | crash or hang at exit in ultramodern's detached timer thread (see Bugs); desktop only |

## Memory per load

| Load | State | Numbers |
| --- | --- | --- |
| Boot to the bar, headless | tested-on-Linux | host heap 65 MB in use; RSS 92 MB (RelWithDebInfo), 325 MB with ASan; RDRAM resident 6 MB |
| Boot to the bar, RT64 on lavapipe | tested-on-Linux | RSS 495 MB at the bar, 635 MB in the first level; heap 640 MB (lavapipe keeps GPU memory in the process heap, so this is not the phone's figure) |
| Save state save + 200 loads in the bar (ASan) | tested-on-Linux, fixed | before: the first save state took the heap from 65 to 132 MB for the rest of the session (librecomp's static 64 MB copy of the code ROM, see Bugs); no further growth over 200 loads; threads 15, fds 6 constant. After the fix: 20 loads in a row all load, heap back to 65 MB after each |
| Room changes: bar to level and back, many cycles (ASan, headless) | tested-on-Linux | 25 cycles in 20 minutes: heap 66.5 MB flat, threads and fds constant; LeakSanitizer (`leak_check` after each cycle) finds nothing |
| Room changes with RT64, bar to level and back by a save state (lavapipe) | tested-on-Linux | 8 cycles in 14 minutes: heap 683 to 688 MB at each cycle's start, RSS up 1.4 MB in all. Flat |
| Every room the Chapters menu loads (48, the chapters' starts among them), headless ASan | tested-on-Linux | warped to one after another (`rooms_tour.txt`): heap 66.5 MB flat over the whole tour, no crash |
| Every room the Chapters menu loads, with RT64 (lavapipe) | tested-on-Linux | see Long sessions: the heap rises about 20 MB per new room on the first lap |
| Each chapter's start from the Chapters menu itself | not-reached | the rooms are warped to directly (the same rooms the menu loads); the menu itself wasn't driven |
| EEPROM save/load cycles | tested-on-Linux (partly) | the game writes its 2 KB save and `.bak` as a new game starts; the writes go through librecomp's saving thread, no allocation per write |

## Overlays and the runtime

| Item | State | What happened |
| --- | --- | --- |
| FPS counter, reticle, notices (RecompFrontend contexts) | tested-on-Linux (code) | each makes its context once and only shows or hides it after; recompui's show/hide add and remove it from a vector. Bounded |
| RT64 texture cache | tested-on-Linux (code) | evicted by age (2 to 32 times the workload queue's frames since last use); replacement packs by pool size |
| RT64 shader and pipeline cache | tested-on-Linux | grows only with new shader combinations; flat at the bar and in the first level over the window run |
| Mod system (linked, unused on iOS) | tested-on-Linux (code) | on iOS the mods folder is empty: the scan at start is all it costs; no per-frame work |
| ios/app touch controls | tested-on-Linux (code) | views and layers made once; a haptic generator per hold (ARC frees it); the gyro's queue and observer once |
| iOS memory limit (jetsam), Metal's resources, the app's real footprint | needs-phone | Xcode's memory gauge over a room-change cycle and an hour of play |

## Long sessions

| Run | State | Numbers |
| --- | --- | --- |
| An hour of play in the first level (0x29): walking, jumping, attacking, the camera (`play.txt`, headless) | tested-on-Linux | host heap 66.3 to 66.6 MB over the hour, RSS 95 MB flat (second half 0.0 MB/h), RDRAM resident 6 MB, threads 15, fds 6 |
| 33 minutes of bar to level cycles (ASan, headless, 42 cycles) | tested-on-Linux | heap 66.5 MB flat (0.0 MB/h), threads 15, fds 5 to 6. ASan's own mapped heap rises from its quarantine, not the program |
| RT64 across new rooms (lavapipe, `rooms_tour.txt`) | tested-on-Linux | the heap rises with each room not seen before: 587 MB at the bar to 1068 MB after 25 rooms, about 20 MB a room. RT64 keeps every specialised shader it builds for the session (`RasterShaderCache::GPUShaders`, cleared only on a reset), and lavapipe keeps its compiled pipelines in the process |
| RT64 lap after lap through the same 12 rooms (lavapipe, `rooms_laps.txt`) | tested-on-Linux | lap 1: 549 to 888 MB; laps 2, 3 and 4: 888 to 898 MB at each room. It levels off once the rooms have been seen: a cache of what the game has drawn, not a leak. On the phone the same shaders are Metal pipelines: how much a whole playthrough holds needs-phone |
| RT64 with patches/rt64/0003 (specialized shaders unused for 1800 workloads dropped), same laps | tested-on-Linux, fixed | about 14 specialized shaders a new room (50 at boot, 200 after 12 rooms, almost none on a revisit). With the patch: heap 736, 696, 744 MB at the ends of laps 1 to 3 (130 to 160 shaders kept), against 888 to 898 MB before, and no longer climbing with new rooms. RSS didn't fall (glibc keeps freed memory). Stress: age cut to 120 under ASan, 743 drops in 4 laps: no ASan report, no crash, no rendering faults |
| What a specialized shader costs on Metal | needs-phone | each is a pipeline plus two MTLLibrary objects made from the prebuilt raster blob (pixel shader about 280 KB as SPIR-V; plume's newLibrary per shader). Guess: 0.1 to 0.7 MB each, so a whole game unpatched (over a thousand shaders) could hold hundreds of MB to over a GB; patched, what about a minute of play uses. Instruments on the phone gives the real figure |
| An hour on the phone, and a playthrough's worth of rooms | needs-phone | Xcode's memory gauge; the Linux numbers above say where to look (RT64's shader cache as new rooms come) |

## The save path

| Item | State | What happened |
| --- | --- | --- |
| EEPROM save write | tested-on-Linux, fixed | librecomp wrote a temporary file and then *copied* it onto the save, and didn't check the write: a kill part way through left a short save. patches/n64modernruntime/0002 renames it into place and drops a failed write |
| EEPROM save read after a torn write | tested-on-Linux, fixed | a 100-byte save beside a whole `.bak` loaded as an empty save (0 scenes reached) before the fix, and from the `.bak` (1 scene, as saved) after |
| Settings JSON writes (librecomp, recompinput) | tested-on-Linux (code), fixed | same helper as the save (now a rename); their readers already fall back to `.bak` on a parse failure |
| The stored ROM copy | tested-on-Linux, fixed | written in place, unchecked: a kill during the first launch's 64 MB copy left a short copy; the next launch skipped the import (the file was there), librecomp deleted it as the wrong ROM and the app said "The game couldn't start"; the launch after recovered. Now a temporary file and a rename; a failed copy fails the ROM selection |
| Save states | tested-on-Linux | already a `.new` file and a rename. A failed load doesn't poison the next: a garbage slot and a truncated one each say "isn't a state this version can load", and a good slot then loads |
| achievements.txt, a one-time settings migration (conker_config.cpp) | tested-on-Linux (code) | written in place (truncate, then write): a kill mid-write loses the achievement list, or the migrated settings file, whose `.bak` the reader then uses. Minor, not fixed |

## Bugs

1. **Torn saves (fixed).** See the save path: patches/n64modernruntime/0002.
2. **Torn stored ROM (fixed).** Same patch.
3. **Save states kept a 64 MB copy of the ROM for good (fixed).** librecomp's save states read the
   game's instructions for their stack walk from `code_rom()`, a function-local static copy of the
   whole code ROM (the decompression routine's output, 64 MB), made at the first save or load and
   never freed. patches/n64modernruntime/0003 keeps it only while a request is tried again, and
   patches/cbfd/0002 drops it as the host finishes the request (saved, loaded or given up). A first
   try that dropped it after every attempt made each retry copy 64 MB again, and loads stopped
   finding their moment: the retries matter.
4. **Exit crash or hang (desktop only, not fixed).** ultramodern's timer thread is detached; at exit
   the static `timer_context`'s destructor waits on the condition variable the thread waits on
   (seen: the main thread in `pthread_cond_destroy` from `~$_0`, timer.cpp:40, for 15 minutes), or
   the thread wakes into freed memory (signal 11 in `timer_thread`). The iOS app is never quit
   through `ultramodern::quit`, so only desktop runs see it.
