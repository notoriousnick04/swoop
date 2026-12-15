#ifndef SWOOP_UI_H
#define SWOOP_UI_H

#include <SDL2/SDL.h>

int ui_init(SDL_Renderer *renderer);
void ui_quit(void);
void ui_draw_text(int x, int y, int size, SDL_Color color, const char *text);
void ui_draw_main(void);

#endif
