#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <SDL2/SDL.h>
#include <orbis/Sysmodule.h>

#include "bgft.h"
#include "config.h"
#include "net.h"
#include "ui.h"
#include "update.h"

static UpdateState s_update;
static Uint32 s_quit_at;

enum PadButton {
    PAD_BUTTON_CROSS = 0,
    PAD_BUTTON_CIRCLE = 1,
    PAD_BUTTON_OPTIONS = 9,
    PAD_BUTTON_UP = 13,
    PAD_BUTTON_DOWN = 14
};

static void handle_button(int button)
{
    switch (button) {
    case PAD_BUTTON_OPTIONS:
        if (ui_screen() == SCREEN_MAIN)
            ui_set_screen(SCREEN_SETTINGS);
        break;
    case PAD_BUTTON_CIRCLE:
        if (ui_screen() == SCREEN_SETTINGS)
            ui_set_screen(SCREEN_MAIN);
        break;
    case PAD_BUTTON_UP:
        if (ui_screen() == SCREEN_SETTINGS)
            ui_settings_move(-1);
        break;
    case PAD_BUTTON_DOWN:
        if (ui_screen() == SCREEN_SETTINGS)
            ui_settings_move(1);
        break;
    case PAD_BUTTON_CROSS:
        if (ui_screen() != SCREEN_SETTINGS)
            break;
        if (s_update.status == UPDATE_AVAILABLE) {
            ui_set_update_status("Registering update...");
            if (bgft_register(s_update.pkg_url, s_update.pkg_size) >= 0) {
                update_state_save(s_update.latest_version);
                ui_set_update_status("Update registered. Swoop will close.");
                s_quit_at = SDL_GetTicks() + 3000;
            } else {
                ui_set_update_status("Error registering update");
            }
        } else {
            update_check(&s_update);
            ui_set_update_status(update_status_text(&s_update));
        }
        break;
    default:
        break;
    }
}

int main(int argc, char **argv)
{
    SDL_Window *window;
    SDL_Surface *surface;
    SDL_Renderer *renderer;
    int running = 1;

    (void)argc;
    (void)argv;

    /* Keep diagnostics on the console's disk so they can be pulled over FTP. */
    mkdir(DATA_DIR, 0777);
    {
        int log_fd = open(DATA_DIR "/swoop.log",
                          O_WRONLY | O_CREAT | O_APPEND, 0777);
        if (log_fd >= 0) {
            dup2(log_fd, 1);
            close(log_fd);
            setvbuf(stdout, NULL, _IONBF, 0);
        }
    }

    /* Force-load freetype or linked NIDs crash at startup. */
    if (sceSysmoduleLoadModule(ORBIS_SYSMODULE_FREETYPE_OL) < 0) {
        printf("warning: failed to load the freetype module\n");
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) != 0) {
        printf("SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    if (!SDL_JoystickOpen(0))
        printf("warning: no controller detected\n");

    window = SDL_CreateWindow(APP_TITLE, SDL_WINDOWPOS_UNDEFINED,
                              SDL_WINDOWPOS_UNDEFINED,
                              SCREEN_WIDTH, SCREEN_HEIGHT, 0);
    if (!window) {
        printf("SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    surface = SDL_GetWindowSurface(window);
    renderer = SDL_CreateSoftwareRenderer(surface);
    if (!renderer) {
        printf("SDL_CreateSoftwareRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    if (ui_init(surface) != 0)
        printf("warning: text rendering unavailable\n");

    update_state_init(&s_update);

    {
        char pending[32];
        if (update_state_load(pending, sizeof(pending))) {
            if (strcmp(pending, APP_VERSION) == 0)
                update_state_clear();
            else
                ui_set_update_status("Last update didn't apply. Reinstall from USB.");
        }
    }

    while (running) {
        SDL_Event event;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT)
                running = 0;
            if (event.type == SDL_JOYBUTTONDOWN)
                handle_button(event.jbutton.button);
        }

        SDL_SetRenderDrawColor(renderer, 16, 24, 48, 255);
        SDL_RenderClear(renderer);
        if (ui_screen() == SCREEN_MAIN)
            ui_draw_main();
        else
            ui_draw_settings();
        SDL_UpdateWindowSurface(window);
        SDL_Delay(16);

        if (s_quit_at && SDL_TICKS_PASSED(SDL_GetTicks(), s_quit_at))
            running = 0;
    }

    bgft_shutdown();
    net_shutdown();
    ui_quit();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
