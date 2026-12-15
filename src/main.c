#include <stdio.h>

#include <SDL2/SDL.h>
#include <orbis/Sysmodule.h>

#include "config.h"
#include "ui.h"

int main(int argc, char **argv)
{
    SDL_Window *window;
    SDL_Surface *surface;
    SDL_Renderer *renderer;
    int running = 1;

    (void)argc;
    (void)argv;

    /* Force-load freetype or linked NIDs crash at startup. */
    if (sceSysmoduleLoadModule(ORBIS_SYSMODULE_FREETYPE_OL) < 0) {
        printf("warning: failed to load the freetype module\n");
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) != 0) {
        printf("SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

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

    if (ui_init(renderer) != 0)
        printf("warning: text rendering unavailable\n");

    while (running) {
        SDL_Event event;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT)
                running = 0;
        }

        SDL_SetRenderDrawColor(renderer, 16, 24, 48, 255);
        SDL_RenderClear(renderer);
        ui_draw_main();
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    ui_quit();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
