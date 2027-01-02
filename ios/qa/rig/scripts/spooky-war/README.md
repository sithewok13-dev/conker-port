# Spooky and It's War scripts for the QA rig (team/rig's ios/qa/rig)

Run with team/rig's `run.sh --script FILE`. Each starts a scene as the game's Chapters menu does
(func_151E30C4's chapter path, from the bar's menu): D_8008FDB4 set, the scene's index in the
halfword D_8008FDAC, then the deferred call D_800E0A88 with D_800E0B94 = 7 and D_8008FD74 = 3, as
the menu's own code sets them. No save with the chapters unlocked is needed.

- `zombies_long.txt`: Spooky's zombies (scene 0xAB), walking, aiming, firing and taps, for a long
  run with the memory log (`--seconds 1800`).
- `batula_window.txt`: Count Batula (scene 0xA9), for a window run (`--window`).
- `chapter_tour.txt`: every Spooky and It's War scene in turn, from the bar each time, over and over,
  for memory across level changes (`--seconds 3600`).

Scenes by index: It's War 0x8A to 0xA4 (the beach 0x8A, the tank 0x9A to 0x9C, the War Boss 0xA2),
Spooky 0xA6 to 0xAD (Count Batula 0xA9, the zombies 0xAB).
