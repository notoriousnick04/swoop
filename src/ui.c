#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include <proto-include.h>

#include "ui.h"
#include "config.h"

#define FONT_PATH "/app0/assets/font.ttf"
#define GLYPH_CACHE_MAX 256

typedef struct {
    int in_use;
    int size;
    unsigned char ch;
    unsigned char *bitmap;
    int w;
    int h;
    int advance;
    int bearing_x;
    int bearing_y;
} GlyphCacheEntry;

static SDL_Surface *s_target;
static FT_Library s_library;
static FT_Face s_face;
static int s_ready;
static GlyphCacheEntry s_cache[GLYPH_CACHE_MAX];

int ui_init(SDL_Surface *target)
{
    int err;

    s_target = target;

    err = FT_Init_FreeType(&s_library);
    if (err != 0) {
        printf("ui: FT_Init_FreeType failed (%d)\n", err);
        return -1;
    }

    err = FT_New_Face(s_library, FONT_PATH, 0, &s_face);
    if (err != 0) {
        printf("ui: cannot load font %s (%d)\n", FONT_PATH, err);
        s_face = NULL;
        return -1;
    }

    s_ready = 1;
    return 0;
}

void ui_quit(void)
{
    int i;

    for (i = 0; i < GLYPH_CACHE_MAX; i++) {
        free(s_cache[i].bitmap);
        memset(&s_cache[i], 0, sizeof(s_cache[i]));
    }

    s_face = NULL;
    s_library = NULL;
    s_ready = 0;
}

static GlyphCacheEntry *glyph_get(int size, unsigned char ch)
{
    int i;
    int free_slot = -1;
    FT_GlyphSlot slot;

    for (i = 0; i < GLYPH_CACHE_MAX; i++) {
        if (s_cache[i].in_use && s_cache[i].size == size && s_cache[i].ch == ch)
            return &s_cache[i];
        if (!s_cache[i].in_use && free_slot < 0)
            free_slot = i;
    }

    if (free_slot < 0 || !s_ready)
        return NULL;

    if (FT_Set_Pixel_Sizes(s_face, 0, size) != 0)
        return NULL;
    if (FT_Load_Glyph(s_face, FT_Get_Char_Index(s_face, ch), FT_LOAD_DEFAULT) != 0)
        return NULL;
    if (FT_Render_Glyph(s_face->glyph, FT_RENDER_MODE_NORMAL) != 0)
        return NULL;

    slot = s_face->glyph;
    s_cache[free_slot].in_use = 1;
    s_cache[free_slot].size = size;
    s_cache[free_slot].ch = ch;
    s_cache[free_slot].w = slot->bitmap.width;
    s_cache[free_slot].h = slot->bitmap.rows;
    s_cache[free_slot].advance = slot->advance.x >> 6;
    s_cache[free_slot].bearing_x = slot->bitmap_left;
    s_cache[free_slot].bearing_y = slot->bitmap_top;

    if (slot->bitmap.width > 0 && slot->bitmap.rows > 0) {
        size_t bytes = (size_t)slot->bitmap.width * slot->bitmap.rows;
        s_cache[free_slot].bitmap = malloc(bytes);
        if (!s_cache[free_slot].bitmap) {
            memset(&s_cache[free_slot], 0, sizeof(s_cache[free_slot]));
            return NULL;
        }
        memcpy(s_cache[free_slot].bitmap, slot->bitmap.buffer, bytes);
    }

    return &s_cache[free_slot];
}

static int text_width(const char *text, int size)
{
    int width = 0;

    while (*text) {
        GlyphCacheEntry *g = glyph_get(size, (unsigned char)*text);
        if (g)
            width += g->advance;
        text++;
    }
    return width;
}

static void fill_rect(int x, int y, int w, int h, SDL_Color color)
{
    Uint32 *pixels = (Uint32 *)s_target->pixels;
    int pitch = s_target->pitch / 4;
    Uint32 value = SDL_MapRGBA(s_target->format, color.r, color.g, color.b,
                               color.a);
    int px;
    int py;

    for (py = y; py < y + h; py++) {
        if (py < 0 || py >= s_target->h)
            continue;
        for (px = x; px < x + w; px++) {
            if (px < 0 || px >= s_target->w)
                continue;
            pixels[py * pitch + px] = value;
        }
    }
}

/* y is the top of the text box; the baseline sits `size` below it. */
void ui_draw_text(int x, int y, int size, SDL_Color color, const char *text){
    int pen_x = x;
    Uint32 *pixels = (Uint32 *)s_target->pixels;
    int pitch = s_target->pitch / 4;

    while (*text) {
        GlyphCacheEntry *g = glyph_get(size, (unsigned char)*text);
        int gx;
        int gy;

        if (!g) {
            text++;
            continue;
        }

        for (gy = 0; gy < g->h; gy++) {
            for (gx = 0; gx < g->w; gx++) {
                int alpha = g->bitmap[gy * g->w + gx];
                int px = pen_x + g->bearing_x + gx;
                int py = y + size - g->bearing_y + gy;
                Uint8 dr, dg, db, da;
                Uint32 dst;

                if (alpha == 0)
                    continue;
                if (px < 0 || py < 0 || px >= s_target->w || py >= s_target->h)
                    continue;

                dst = pixels[py * pitch + px];
                SDL_GetRGBA(dst, s_target->format, &dr, &dg, &db, &da);
                dr = (Uint8)((color.r * alpha + dr * (255 - alpha)) / 255);
                dg = (Uint8)((color.g * alpha + dg * (255 - alpha)) / 255);
                db = (Uint8)((color.b * alpha + db * (255 - alpha)) / 255);

                pixels[py * pitch + px] =
                    SDL_MapRGBA(s_target->format, dr, dg, db, 255);
            }
        }

        pen_x += g->advance;
        text++;
    }
}

void ui_draw_main(void)
{
    static const SDL_Color white = {255, 255, 255, 255};
    static const SDL_Color grey = {170, 180, 200, 255};
    int title_size = 96;
    int sub_size = 32;
    int title_w = text_width(APP_TITLE, title_size);
    int sub_w = text_width("Coming soon", sub_size);

    ui_draw_text((SCREEN_WIDTH - title_w) / 2, SCREEN_HEIGHT / 2 - 170,
                 title_size, white, APP_TITLE);
    ui_draw_text((SCREEN_WIDTH - sub_w) / 2, SCREEN_HEIGHT / 2 - 30,
                 sub_size, grey, "Coming soon");
}

#define SETTINGS_ROW_COUNT 1

static Screen s_screen = SCREEN_MAIN;
static int s_selected_row;
static char s_update_status[160] = "Press X to check for updates";

void ui_set_update_status(const char *text)
{
    snprintf(s_update_status, sizeof(s_update_status), "%s", text);
}

Screen ui_screen(void)
{
    return s_screen;
}

void ui_set_screen(Screen screen)
{
    s_screen = screen;
    if (screen == SCREEN_SETTINGS)
        s_selected_row = 0;
}

void ui_settings_move(int delta)
{
    s_selected_row += delta;
    if (s_selected_row < 0)
        s_selected_row = SETTINGS_ROW_COUNT - 1;
    if (s_selected_row >= SETTINGS_ROW_COUNT)
        s_selected_row = 0;
}

int ui_settings_selected_row(void)
{
    return s_selected_row;
}

void ui_draw_settings(void)
{
    static const SDL_Color white = {255, 255, 255, 255};
    static const SDL_Color grey = {170, 180, 200, 255};
    static const SDL_Color accent = {90, 170, 255, 255};
    static const SDL_Color highlight = {40, 70, 120, 255};
    char version_line[64];
    int title_size = 64;
    int item_size = 36;
    int title_w = text_width("Settings", title_size);
    int row_y = 360;

    snprintf(version_line, sizeof(version_line), "%s %s", APP_TITLE, APP_VERSION);

    ui_draw_text((SCREEN_WIDTH - title_w) / 2, 120, title_size, white, "Settings");
    ui_draw_text(160, 260, 24, grey, version_line);

    if (s_selected_row == 0)
        fill_rect(150, row_y - 10,
                  text_width("Update", item_size) + 40, item_size + 20,
                  highlight);

    ui_draw_text(170, row_y, item_size,
                 s_selected_row == 0 ? accent : white, "Update");
    ui_draw_text(170, row_y + 70, 24, grey, s_update_status);
}
