/* SPDX-License-Identifier: MIT */
#ifndef STATIC_MAGIC_H
#define STATIC_MAGIC_H
#include "tp_magic_api.h"

/* As in magic_funcs_t of tuxpaint.c */
typedef int type_get_tool_count(magic_api *);
typedef int type_get_group(magic_api *, int);
typedef int type_get_order(int);
typedef char *type_get_name(magic_api *, int);
typedef SDL_Surface *type_get_icon(magic_api *, int);
typedef char *type_get_description(magic_api *, int, int);
typedef int type_requires_colors(magic_api *, int);
typedef Uint8 type_accepted_sizes(magic_api *, int, int);
typedef Uint8 type_default_size(magic_api *, int, int);
typedef int type_modes(magic_api *, int);
typedef void type_set_color(magic_api *, int, SDL_Surface *, SDL_Surface *, Uint8, Uint8, Uint8, SDL_Rect *);
typedef void type_set_size(magic_api *, int, int, SDL_Surface *, SDL_Surface *, Uint8, SDL_Rect *);
typedef int type_init(magic_api *, Uint8, Uint8);
typedef Uint32 type_api_version(void);
typedef void type_shutdown(magic_api *);
typedef void type_click(magic_api *, int, int, SDL_Surface *, SDL_Surface *, int, int, SDL_Rect *);
typedef void type_drag(magic_api *, int, SDL_Surface *, SDL_Surface *, int, int, int, int, SDL_Rect *);
typedef void type_release(magic_api *, int, SDL_Surface *, SDL_Surface *, int, int, SDL_Rect *);
typedef void type_switchin(magic_api *, int, int, SDL_Surface *, SDL_Surface *);
typedef void type_switchout(magic_api *, int, int, SDL_Surface *, SDL_Surface *);

struct static_magic {
	const char *name;
	void *function;
};
void *static_magic_open(const char *path);
void *static_magic_function(void *handle, const char *name);
#endif
