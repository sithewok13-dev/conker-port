// The game side of the iOS app: the touch controls' input, and skipping the intro and
// cutscenes (the hooks patches/cbfd-recomp/0001 adds to CBFD-Recompiled's conker.toml).
//
// CBFD-Recompiled ships both skips as mods (Skip Intro, Skip Any Cutscene), but mods can't
// run on iOS, so they're built in here instead, as ConkerBFDReloaded does (MIT; its
// host/src/scene_fixes.cpp and qol.cpp, after CBFD-Recompiled's mods/skip_intro by
// Christopher Conley, MIT).

#include "conker_ios_game.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <exception>
#include <mutex>
#include <thread>

#if defined(__APPLE__)
#include <mach/mach.h>
#include <os/proc.h>
#endif

#include "recomp.h"
#include "librecomp/config.hpp"
#include "recompui/config.h"
#include "recompui/recompui.h"
#include "ultramodern/config.hpp"
#include "ultramodern/ultramodern.hpp"

extern "C" void func_1501C730(uint8_t* rdram, recomp_context* ctx);

namespace RT64 {
    // Frames presented to the screen, interpolated ones included (CBFD-Recompiled's rt64.patch).
    uint64_t presentedFrameCount();
}

// Frames the game itself made (patches/cbfd/0001, fps_counter.cpp).
uint64_t conker_ios_game_frames();

namespace {
    using clock = std::chrono::steady_clock;

    int64_t now_ms() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(clock::now().time_since_epoch()).count();
    }

    // The touch controls' state, from the main thread; read by the game's input poll.
    std::atomic<uint16_t> touch_buttons{ 0 };
    std::atomic<float> touch_x{ 0.0f };
    std::atomic<float> touch_y{ 0.0f };
    // A tap asks to skip the playing cutscene until this time.
    std::atomic<int64_t> skip_requested_until{ 0 };
    // When the game last asked whether to skip a cutscene: one is playing.
    std::atomic<int64_t> cutscene_seen{ 0 };

    constexpr uint16_t button_start = 0x1000;
    constexpr int64_t skip_request_ms = 600;

    // Skip Intro. The game boots through 0x25 (the notices and logos), 0x21 (the chainsaw
    // opening) and 0x1D (the bar, where Start brings up the save menu). Once the logos have run
    // 10 frames, the bar is asked for in place of the opening; once it has loaded, what the
    // opening's end would have left behind is set; then Start is pressed for the player.
    enum class Skip { Logos, Bar, PressingStart, Done };
    std::atomic<Skip> skip_state{ Skip::Logos };
    std::atomic<uint8_t*> game_rdram{ nullptr };
    constexpr uint32_t bar = 0x1D;
    constexpr int32_t current_room = (int32_t)0x800BE9F0;
    constexpr int32_t room_timer = (int32_t)0x800E0A90; // refreshes since the room began
    constexpr int32_t logo_frames_before_skip = 10;     // earlier, the bar never loads (the mod's measurement)
    constexpr int32_t press_start_at = 20, stop_start_at = 60; // the bar's room timer

    // Start, pressed for the player in the bar until its timer reaches stop_start_at.
    bool skip_intro_presses_start() {
        uint8_t* rdram = game_rdram.load();
        Skip state = skip_state.load();
        if (rdram == nullptr || (state != Skip::Bar && state != Skip::PressingStart) ||
            (uint32_t)MEM_W(0, current_room) != bar) {
            return false;
        }
        const int32_t timer = MEM_W(0, room_timer);
        if (state == Skip::Bar && timer >= press_start_at) {
            skip_state = Skip::PressingStart;
            state = Skip::PressingStart;
        }
        if (state == Skip::PressingStart && timer >= stop_start_at) {
            skip_state = Skip::Done;
            std::fprintf(stderr, "[ios] intro skipped\n");
            return false;
        }
        return state == Skip::PressingStart;
    }
}

void conker::ios::set_touch_input(uint16_t buttons, float x, float y) {
    touch_buttons = buttons;
    touch_x = x;
    touch_y = y;
}

void conker::ios::request_skip() {
    // Only while a cutscene plays. A tap in play, or the second tap of a double tap (after its
    // cutscene was skipped, before the next one begins), would otherwise skip the next cutscene
    // before it was seen, such as the hangover scene right after the throne room's.
    if (!cutscene_playing()) {
        return;
    }
    skip_requested_until = now_ms() + skip_request_ms;
}

bool conker::ios::cutscene_playing() {
    return now_ms() - cutscene_seen.load() < 250;
}

bool conker::ios::controls_wanted() {
    // RecompFrontend's menus capture the mouse; the game's overlays (the aiming reticle,
    // notices) are contexts too, but don't.
    return ultramodern::is_game_started() && !recompui::is_context_capturing_mouse();
}

void conker::ios::memory_use(double* footprint_mb, double* available_mb) {
    // The footprint is what iOS counts against the app's limit; available is how far it is from it.
    // The Linux QA rig builds this file too (ios/qa/rig), where there's neither.
#if defined(__APPLE__)
    task_vm_info_data_t info{};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    const bool ok = task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &count) == KERN_SUCCESS;
    *footprint_mb = ok ? double(info.phys_footprint) / (1024.0 * 1024.0) : 0.0;
    *available_mb = double(os_proc_available_memory()) / (1024.0 * 1024.0);
#else
    *footprint_mb = 0.0;
    *available_mb = 0.0;
#endif
}

void conker::ios::frame_counts(uint64_t* presented, uint64_t* game) {
    *presented = RT64::presentedFrameCount();
    *game = conker_ios_game_frames();
}

bool conker::ios::set_max_fps(int fps) {
    // RT64 interpolates up to the rate asked, capped at what the screen reports (60 on a phone
    // without ProMotion). The game's logic never reads it.
    namespace options = recompui::config::graphics::options;
    try {
        recomp::config::Config& config = recompui::config::get_graphics_config();
        config.set_option_value(options::rr_option, (uint32_t)ultramodern::renderer::RefreshRate::Manual);
        config.apply_option_value(options::rr_option);
        config.set_option_value(options::rr_manual_value, (double)fps);
        config.apply_option_value(options::rr_manual_value);
        config.save_config();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[ios] frame rate: settings not ready (%s)\n", e.what());
        return false;
    }

    ultramodern::renderer::GraphicsConfig graphics = ultramodern::renderer::get_graphics_config();
    graphics.rr_option = ultramodern::renderer::RefreshRate::Manual;
    graphics.rr_manual_value = fps;
    ultramodern::renderer::set_graphics_config(graphics);
    std::fprintf(stderr, "[ios] frame rate: RT64 presents up to %d a second\n", fps);
    return true;
}

bool conker::ios::touch_input(uint16_t* buttons, float* x, float* y) {
    *buttons = touch_buttons.load();
    *x = touch_x.load();
    *y = touch_y.load();
    if (skip_intro_presses_start()) {
        *buttons |= button_start;
    }
    return true;
}

// func_151DE6D4 (the logos' frame) at its return: after 10 frames, ask for the bar in place of
// the opening, as the logos' own end asks for the opening.
extern "C" void conker_skip_intro_logos(uint8_t* rdram, recomp_context* ctx) {
    game_rdram = rdram;
    if (skip_state != Skip::Logos || MEM_W(0, room_timer) < logo_frames_before_skip) {
        return;
    }
    skip_state = Skip::Bar;
    MEM_B(0, (int32_t)0x8008FE28) = 2;
    MEM_B(0, (int32_t)0x800E0B94) = 1; // boot phase
    MEM_B(0, (int32_t)0x800D2E40) = 0;
    // func_1501C730(6, bar, 0, 0, 1), from a hook: registers saved and put back, the fifth
    // argument in this function's outgoing argument space.
    recomp_context saved = *ctx;
    const int32_t saved_arg = MEM_W(0x10, ctx->r29);
    ctx->r4 = 6;
    ctx->r5 = (int32_t)bar;
    ctx->r6 = 0;
    ctx->r7 = 0;
    MEM_W(0x10, ctx->r29) = 1;
    func_1501C730(rdram, ctx);
    MEM_W(0x10, saved.r29) = saved_arg;
    *ctx = saved;
    MEM_B(0, (int32_t)0x800E0B96) = 0xFF;
}

// func_15007A70 (a room change) at its return, the room loaded: in the bar, what the opening's
// end (func_151DE85C) would have left behind. Without it the bar is empty and Start does nothing.
extern "C" void conker_skip_intro_room_loaded(uint8_t* rdram, recomp_context* ctx) {
    (void)ctx;
    game_rdram = rdram;
    if (skip_state != Skip::Bar || (uint32_t)MEM_W(0, current_room) != bar || MEM_W(0, room_timer) > 5) {
        return;
    }
    MEM_B(0, (int32_t)0x800D2E40) = 0;
    MEM_B(0, (int32_t)0x800E0B94) = 3; // boot phase
    MEM_B(0, (int32_t)0x8008FD80) = 1;
    MEM_B(0, (int32_t)0x8008FE28) = 2;
    MEM_B(0, (int32_t)0x8008FDA4) = 0;
    const int32_t game_state = MEM_W(0, (int32_t)0x8008FDD4);
    if (game_state != 0) {
        MEM_B(0x3E, game_state) = 0;
        MEM_B(0x2B, game_state) = 5;
        MEM_B(0x2C, game_state) = 5;
    }
}

// func_1501E05C, the game's "skip the playing cutscene?" check, where its paths meet before
// returning ($v0 the answer): a tap says yes, for any cutscene, even unwatched or ones the game
// never lets you skip (as CBFD-Recompiled's Skip Any Cutscene mod allows). Not the game over (the
// throne room, 0x18, its cutscene 0x0F): forced to end, it ends in the throne room as if it were a
// level; the game skips it itself, to the menu, on a press. Nor the ending's cutscenes in the throne
// room (0x10 to 0x13, after the vault's): skipping 0x11 left Conker free in the vault's room (0x40),
// with no credits and no way back to the menu but Quit, where the game plays on into the credits
// and the menu. The throne room's other cutscenes (the story's first, 0x01) still skip.
extern "C" void conker_skip_cutscene_result(uint8_t* rdram, recomp_context* ctx) {
    cutscene_seen = now_ms();
    const uint8_t cutscene = (uint8_t)MEM_BU(0, (int32_t)0x800C35E8);
    const bool game_over_or_ending = (uint32_t)MEM_W(0, current_room) == 0x18 &&
        cutscene >= 0x0F && cutscene <= 0x13;
    if (game_over_or_ending) {
        // A tap here is dropped, not kept for whatever follows (the credits, the menu).
        skip_requested_until = 0;
        return;
    }
    if (now_ms() > skip_requested_until.load()) {
        return;
    }
    skip_requested_until = 0;
    // Skipped: no cutscene plays until the game asks again, for the next one.
    cutscene_seen = 0;
    ctx->r2 = 1;
    std::fprintf(stderr, "[ios] cutscene skipped (room %02X)\n", (uint32_t)MEM_W(0, current_room));
}

// The cheat, the held game and the level list (the touch controls' CHEAT and LEVEL).
//
// Each game frame (func_1501BBB8, which reads the controllers once a frame, at its return: the hook
// patches/cbfd-recomp/0001 adds; CBFD-Recompiled's mods/cheats hooks the same function), the chosen
// cheats rewrite player 1's counters, as that mod and the well-known GameShark codes for the US
// version do: health is gObjects[0]'s chocolate count, lives and cash are fields of the per-player
// stats at D_800D2138. Health 0 means Conker is already dying (a fall, drowning): he isn't revived
// halfway through that. A scene is started the way the Chapters menu starts one (func_151E30C4's
// chapter path, from the bar's menu or from play): D_8008FDB4 set, the scene's index in the halfword
// D_8008FDAC, then the deferred call D_800E0A88 with D_800E0B94 = 7 and D_8008FD74 = 3.
namespace {
    std::atomic<uint32_t> cheats{ 0 };
    std::atomic<bool> game_held{ false };
    std::atomic<int> scene_wanted{ -1 };

    constexpr int32_t health = (int32_t)0x800CC49A;
    constexpr int32_t lives = (int32_t)0x800D2144;
    constexpr int32_t cash = (int32_t)0x800D2148;
    constexpr int max_health = 6, max_lives = 9;
    constexpr int32_t full_cash = 9999;
    constexpr int32_t scene_table = (int32_t)0x80087430; // D_80087430: 204 entries of 20 bytes
    constexpr int scene_count = 0xCC;
    constexpr int first_multiplayer_scene = 0xB7;         // "MP Heist" and on
    constexpr uint32_t room_logos = 0x25, room_opening = 0x21;

    bool story_room(uint8_t* rdram) {
        const uint32_t room = (uint32_t)MEM_W(0, current_room);
        return room != room_logos && room != room_opening && room != bar;
    }
}

void conker::ios::set_cheats(uint32_t value) {
    cheats = value;
}

void conker::ios::set_game_held(bool held) {
    game_held = held;
}

void conker::ios::start_scene(int index) {
    if (index >= 0 && index < first_multiplayer_scene) {
        scene_wanted = index;
        game_held = false;
    }
}

int conker::ios::current_room_in_play() {
    uint8_t* rdram = game_rdram.load();
    return rdram != nullptr ? (int)(uint32_t)MEM_W(0, current_room) : -1;
}

bool conker::ios::single_player_in_play() {
    uint8_t* rdram = game_rdram.load();
    return rdram != nullptr && skip_state.load() == Skip::Done && story_room(rdram);
}

std::vector<conker::ios::Scene> conker::ios::story_scenes() {
    std::vector<Scene> scenes;
    uint8_t* rdram = game_rdram.load();
    if (rdram == nullptr) {
        return scenes;
    }
    for (int i = 0; i < first_multiplayer_scene && i < scene_count; i++) {
        const int32_t entry = scene_table + i * 20;
        const int32_t name = MEM_W(0, entry);
        if (name == 0) {
            continue;
        }
        std::string text;
        for (int32_t c = 0; c < 48; c++) {
            const char ch = (char)MEM_BU(c, name);
            if (ch == '\0') {
                break;
            }
            text += ch;
        }
        if (!text.empty()) {
            scenes.push_back({ i, (int)(((uint32_t)MEM_W(8, entry) >> 16) & 0xFF), text });
        }
    }
    return scenes;
}

extern "C" void conker_cheat_frame(uint8_t* rdram, recomp_context* ctx) {
    game_rdram = rdram;
    const int wanted = scene_wanted.exchange(-1);
    if (wanted >= 0) {
        MEM_B(0, (int32_t)0x8008FDB4) = 1;
        MEM_H(0, (int32_t)0x8008FDAC) = (int16_t)wanted;
        MEM_B(0, (int32_t)0x800E0B94) = 7;
        MEM_B(0, (int32_t)0x8008FD74) = 3;
        MEM_W(0, (int32_t)0x800E0A88) = (int32_t)0x151E30C4;
        std::fprintf(stderr, "[ios] level: scene %02X started\n", wanted);
    }
    const uint32_t on = cheats.load();
    if (on != 0 && story_room(rdram)) {
        if ((on & conker::ios::CheatGodMode) && MEM_BU(0, health) != 0 && MEM_BU(0, health) < max_health) {
            MEM_B(0, health) = max_health;
        }
        if ((on & conker::ios::CheatLives) && MEM_BU(0, lives) < max_lives) {
            MEM_B(0, lives) = max_lives;
        }
        if ((on & conker::ios::CheatWallet) && MEM_W(0, cash) < full_cash) {
            MEM_W(0, cash) = full_cash;
        }
    }
    // A menu of the touch controls is open: the game's frame waits (the screen keeps its last one).
    while (game_held.load() && scene_wanted.load() < 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
}
