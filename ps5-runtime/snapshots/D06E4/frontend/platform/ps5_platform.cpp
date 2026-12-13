#include "ps5_platform.hpp"

extern "C" int sceSystemServiceHideSplashScreen(void);

extern "C" int sceSystemServiceLoadExec(
    const char* path, const char** argv);

extern "C" int sceKernelUsleep(unsigned int);

namespace
{
    bool splash_hidden = false;
    bool sdl_started = false;
    bool input_started = false;
    bool frame_presented = false;
}

namespace ps5
{
    bool initialize()
    {
        return initialize("PS5 SDL2 Starter");
    }

    bool initialized()
    {
        return sdl_started;
    }

    bool input_initialized()
    {
        return input_started;
    }

    bool first_frame_presented()
    {
        return frame_presented;
    }

    bool initialize(const char* window_title)
    {
        if (initialized())
            return true;

        if (!window_title || !*window_title) { SDL_SetError("Invalid native window title"); return false; }
        // Vulkan owns the only display; timer, controller and audio use SDL without video.
        if (SDL_Init(SDL_INIT_TIMER) != 0) {
            char error[512]{};
            SDL_strlcpy(error, SDL_GetError(), sizeof(error));
            SDL_Quit();
            SDL_SetError("%s", error);
            return false;
        }
        sdl_started = true;
        return true;
    }

    bool initialize_input()
    {
        if (input_started)
            return true;

        if (!initialized() || !frame_presented)
        {
            SDL_SetError(
                "Input requires a successfully presented first frame");
            return false;
        }

        if (SDL_InitSubSystem(
                SDL_INIT_JOYSTICK |
                SDL_INIT_GAMECONTROLLER) != 0)
            return false;

        SDL_JoystickEventState(SDL_ENABLE);
        SDL_GameControllerEventState(SDL_ENABLE);

        input_started = true;
        return true;
    }

    void update_input()
    {
        // Critical native PS5 workaround:
        // never use the normal SDL event pump.
        if (input_started)
            SDL_JoystickUpdate();
    }

    bool next_event(SDL_Event& event)
    {
        if (!input_started)
            return false;

        return SDL_PeepEvents(
            &event,
            1,
            SDL_GETEVENT,
            SDL_FIRSTEVENT,
            SDL_LASTEVENT
        ) > 0;
    }

    SDL_Surface* screen() { return nullptr; }
    bool present() { SDL_SetError("SDL presentation disabled in Vulkan diagnostic"); return false; }

    bool mark_vulkan_frame_presented() {
        if (!initialized() || frame_presented) return false;
        // Called only after successful synchronous submission of a genuine game frame.
        if (!splash_hidden) { sceSystemServiceHideSplashScreen(); splash_hidden = true; }
        frame_presented = true;
        return true;
    }

    void shutdown()
    {
        if (sdl_started)
            SDL_Quit();

        sdl_started = false;
        input_started = false;
        frame_presented = false;
        splash_hidden = false;
    }

    [[noreturn]] void exit_to_dashboard()
    {
        sceSystemServiceLoadExec("exit", nullptr);

        for (;;)
            sceKernelUsleep(100000);
    }
}
