#pragma once

#include <SDL.h>

namespace ps5
{
    constexpr int display_width = 1920;
    constexpr int display_height = 1080;

    // Native lifecycle: application thread only.
    bool initialize();
    bool initialize(const char* window_title);

    bool initialized();
    bool input_initialized();
    bool first_frame_presented();

    bool initialize_input();

    void update_input();

    bool next_event(SDL_Event& event);

    SDL_Surface* screen();

    bool present();

    // Diagnostic Vulkan build only; call after a successful game-frame submit.
    bool mark_vulkan_frame_presented();

    void shutdown();

    [[noreturn]] void exit_to_dashboard();
}
