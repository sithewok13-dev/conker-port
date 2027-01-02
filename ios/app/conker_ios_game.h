#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace conker::ios {
    // The touch controls' N64 buttons and stick (-1 to 1, up positive), from the main thread.
    void set_touch_input(uint16_t buttons, float x, float y);
    // A tap: skip the playing cutscene, if one is playing now.
    void request_skip();
    // A cutscene is playing (the game asked whether to skip it just now).
    bool cutscene_playing();
    // The game is running and none of RecompFrontend's menus is up: the touch controls show.
    bool controls_wanted();
    // The app's memory footprint and how much more iOS allows it, in MiB (for the log).
    void memory_use(double* footprint_mb, double* available_mb);
    // Frames presented to the screen (interpolated ones included) and frames the game made, so far.
    void frame_counts(uint64_t* presented, uint64_t* game);
    // The frame rate RT64 presents at (60 or 120; it makes the in-between frames itself, the game
    // keeps its own pace): Settings > Graphics' Framerate set to Manual at that rate, and saved.
    // From the main thread, once the game runs. Returns false if the setting wasn't there yet.
    bool set_max_fps(int fps);

    // The cheat (the touch controls' CHEAT button and its menu), from the main thread. Applied by
    // the game each frame, single player only (not in multiplayer's scenes).
    enum Cheat : uint32_t {
        CheatGodMode = 1u << 0,    // Conker's chocolate kept full
        CheatLives = 1u << 1,      // the squirrel tails kept at 9
        CheatWallet = 1u << 2,     // at least $9999
    };
    void set_cheats(uint32_t cheats);
    // The game holds still (its frame waits) while a menu of the touch controls is open.
    void set_game_held(bool held);
    // A scene of the game's own table (the Chapters menu's), started as that menu starts one.
    struct Scene {
        int index;
        int room;
        std::string name;
    };
    // The story's scenes that have a name, in the table's order, read from the game (empty until
    // it runs). And the room in play, and starting one.
    std::vector<Scene> story_scenes();
    int current_room_in_play();
    void start_scene(int index);
    // True while a single-player game is in play (not the logos, the bar's menus or multiplayer).
    bool single_player_in_play();

    // Read by CBFD-Recompiled's input poll (patches/cbfd/0001, frontend.cpp) for player 1: the
    // touch controls, and Start pressed for the player as the intro is skipped.
    bool touch_input(uint16_t* buttons, float* x, float* y);
}
