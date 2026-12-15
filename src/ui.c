#include <stdio.h>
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
    SDL_Texture *texture;
    int w;
    int h;
    int advance;
    int bearing_x;
    int bearing_y;
} GlyphCacheEntry;

static SDL_Renderer *s_renderer;
static FT_Library s_library;
static FT_Face s_face;
static int s_ready;
static GlyphCacheEntry s_cache[GLYPH_CACHE_MAX];

int ui_init(SDL_Renderer *renderer)
{
    s_renderer = renderer;

    if (FT_Init_FreeType(&s_library) != 0) {
        printf("ui: FT_Init_FreeType failed\n");
        return -1;
    }

    if (FT_New_Face(s_library, FONT_PATH, 0, &s_face) != 0) {
        printf("ui: cannot load font %s\n", FONT_PATH);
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
        if (s_cache[i].in_use && s_cache[i].texture)
            SDL_DestroyTexture(s_cache[i].texture);
        memset(&s_cache[i], 0, sizeof(s_cache[i]));
    }

    /* Freetype teardown is left to process exit: the PS4 freetype exports
     * only the functions the toolchain sample uses. */
    s_face = NULL;
    s_library = NULL;
    s_ready = 0;
}

static GlyphCacheEntry *glyph_get(int size, unsigned char ch)
{
    int i;
    int free_slot = -1;
    FT_GlyphSlot slot;
    SDL_Surface *surface;
    SDL_Texture *texture;
    Uint32 *pixels;
    int x, y;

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
    texture = NULL;

    if (slot->bitmap.width > 0 && slot->bitmap.rows > 0) {
        surface = SDL_CreateRGBSurfaceWithFormat(0, slot->bitmap.width,
                                                slot->bitmap.rows, 32,
                                                SDL_PIXELFORMAT_ARGB8888);
        if (!surface)
            return NULL;

        pixels = (Uint32 *)surface->pixels;
        for (y = 0; y < (int)slot->bitmap.rows; y++) {
            for (x = 0; x < (int)slot->bitmap.width; x++) {
                unsigned char alpha = slot->bitmap.buffer[y * slot->bitmap.width + x];
                pixels[y * surface->pitch / 4 + x] =
                    ((Uint32)alpha << 24) | 0x00FFFFFF;
            }
        }

        texture = SDL_CreateTextureFromSurface(s_renderer, surface);
        SDL_FreeSurface(surface);
        if (!texture)
            return NULL;
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    }

    s_cache[free_slot].in_use = 1;
    s_cache[free_slot].size = size;
    s_cache[free_slot].ch = ch;
    s_cache[free_slot].texture = texture;
    s_cache[free_slot].w = slot->bitmap.width;
    s_cache[free_slot].h = slot->bitmap.rows;
    s_cache[free_slot].advance = slot->advance.x >> 6;
    s_cache[free_slot].bearing_x = slot->bitmap_left;
    s_cache[free_slot].bearing_y = slot->bitmap_top;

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

void ui_draw_text(int x, int y, int size, SDL_Color color, const char *text)
{
    int pen_x = x;

    while (*text) {
        GlyphCacheEntry *g = glyph_get(size, (unsigned char)*text);

        if (g && g->texture) {
            SDL_Rect dst;
            dst.x = pen_x + g->bearing_x;
            dst.y = y + (size - g->bearing_y);
            dst.w = g->w;
            dst.h = g->h;
            SDL_SetTextureColorMod(g->texture, color.r, color.g, color.b);
            SDL_SetTextureAlphaMod(g->texture, color.a);
            SDL_RenderCopy(s_renderer, g->texture, NULL, &dst);
        }
        if (g)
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

    ui_draw_text((SCREEN_WIDTH - title_w) / 2, SCREEN_HEIGHT / 2 - 120,
                 title_size, white, APP_TITLE);
    ui_draw_text((SCREEN_WIDTH - sub_w) / 2, SCREEN_HEIGHT / 2,
                 sub_size, grey, "Coming soon");
}
