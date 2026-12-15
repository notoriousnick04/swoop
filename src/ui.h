#ifndef SWOOP_UI_H
#define SWOOP_UI_H

#include <SDL2/SDL.h>

typedef enum { SCREEN_MAIN, SCREEN_SETTINGS } Screen;

int ui_init(SDL_Renderer *renderer);
void ui_quit(void);
void ui_draw_text(int x, int y, int size, SDL_Color color, const char *text);

Screen ui_screen(void);
void ui_set_screen(Screen screen);
void ui_settings_move(int delta);
int ui_settings_selected_row(void);
void ui_set_update_status(const char *text);

void ui_draw_main(void);
void ui_draw_settings(void);

#endif
