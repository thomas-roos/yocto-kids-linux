/* SPDX-License-Identifier: MIT */
/*
 * What Tux Paint uses of SDL2_Pango, Pango and Fontconfig, done with SDL2_ttf and one font.
 * Pango needs libffi, which has no port to WebAssembly on Linux. Enough for languages
 * that do not join letters.
 */
#ifndef SDL_PANGO_H
#define SDL_PANGO_H
#define __PANGO_H__

#include <stdlib.h>
#include <string.h>

#include "SDL_ttf.h"

#define SDLPANGO_FONT DATA_PREFIX "fonts/FreeSansBold.ttf"
#define UNUSED __attribute__((unused))

typedef struct { Uint8 m[4][4]; } SDLPango_Matrix;
typedef enum { SDLPANGO_DIRECTION_LTR, SDLPANGO_DIRECTION_RTL } SDLPango_Direction;
typedef enum { SDLPANGO_ALIGN_LEFT, SDLPANGO_ALIGN_CENTER, SDLPANGO_ALIGN_RIGHT } SDLPango_Alignment;
typedef struct {
	TTF_Font *font;
	char *text;
	SDL_Color color;
	int width;		/* text is wrapped here, 0 is never */
} SDLPango_Context;

UNUSED static int SDLPango_Init(void) { return 0; }

/* "Family 12": points at 96 dpi, SDL2_ttf counts 72 */
UNUSED static SDLPango_Context *SDLPango_CreateContext_GivenFontDesc(const char *desc)
{
	const char *size = strrchr(desc, ' ');
	SDLPango_Context *c = calloc(1, sizeof(*c));

	c->font = TTF_OpenFont(SDLPANGO_FONT, size ? SDL_max(atoi(size) * 96 / 72, 6) : 16);
	if (!c->font) {
		free(c);
		return NULL;
	}
	return c;
}

UNUSED static void SDLPango_FreeContext(SDLPango_Context *c)
{
	TTF_CloseFont(c->font);
	free(c->text);
	free(c);
}

UNUSED static void SDLPango_SetText_GivenAlignment(SDLPango_Context *c, const char *text, UNUSED int length,
						   SDLPango_Alignment align)
{
	free(c->text);
	c->text = strdup(text);
	TTF_SetFontWrappedAlign(c->font, align == SDLPANGO_ALIGN_LEFT ? TTF_WRAPPED_ALIGN_LEFT :
				align == SDLPANGO_ALIGN_CENTER ? TTF_WRAPPED_ALIGN_CENTER : TTF_WRAPPED_ALIGN_RIGHT);
}

UNUSED static void SDLPango_SetText(SDLPango_Context *c, const char *text, int length)
{
	SDLPango_SetText_GivenAlignment(c, text, length, SDLPANGO_ALIGN_LEFT);
}

/* Tux Paint has the color of the letters in the second column */
UNUSED static void SDLPango_SetDefaultColor(SDLPango_Context *c, const SDLPango_Matrix *m)
{
	c->color = (SDL_Color){m->m[0][1], m->m[1][1], m->m[2][1], 255};
}

UNUSED static void SDLPango_SetMinimumSize(SDLPango_Context *c, int width, UNUSED int height)
{
	c->width = SDL_max(width, 0);
}

UNUSED static void SDLPango_SetLanguage(UNUSED SDLPango_Context *c, UNUSED const char *tag) {}
UNUSED static void SDLPango_SetBaseDirection(UNUSED SDLPango_Context *c, UNUSED SDLPango_Direction d) {}

UNUSED static SDL_Surface *SDLPango_CreateSurfaceDraw(SDLPango_Context *c)
{
	SDL_Surface *s = TTF_RenderUTF8_Blended_Wrapped(c->font, c->text ? c->text : "", c->color, c->width);

	/* Never NULL for an empty text, as with Pango */
	return s ? s : SDL_CreateRGBSurfaceWithFormat(0, 1, 1, 32, SDL_PIXELFORMAT_ARGB8888);
}

/* Pango: the names of the fonts. There is one. */
typedef void PangoFontMap, PangoContext, PangoFont, PangoFontDescription, PangoFontFamily;
#define pango_ft2_font_map_new() ((void *)"")
#define pango_font_map_create_context(map) (map)
#define pango_font_description_from_string(s) ((void *)(s))
#define pango_font_map_load_font(map, context, desc) (desc)
#define pango_font_describe(font) (font)
#define pango_font_description_get_family(desc) ((const char *)(desc))
#define pango_font_description_free(desc) ((void)(desc))
#define pango_font_map_list_families(map, families, n) ((void)(map), *(families) = NULL, *(n) = 0)
#define pango_font_family_get_name(family) ((void)(family), "")
#define g_object_unref(object) ((void)(object))

/* Fontconfig: nothing to look for */
typedef int FcBool;
typedef unsigned char FcChar8;
#define FcTrue 1
#define FcFalse 0
#define FcConfigGetCurrent() NULL
#define FcConfigAppFontAddDir(config, dir) ((void)(dir), FcTrue)
#define FcDirCacheRead(dir, force, config) ((void)(dir))
#define FcDirCacheRescan(dir, config) ((void)(dir))

#endif
