/* SPDX-License-Identifier: MIT */
/*
 * A small frontend for one puzzle with SDL2, where there is no GTK: the picture in the middle
 * of the screen, the left mouse button, and a button for a new game at the top left.
 * Usage: PUZZLE [PARAMETERS], such as "fifteen 3x3"
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "SDL.h"
#include "SDL_ttf.h"

#include "puzzles.h"

#ifndef FONT
#define FONT "/usr/share/fonts/ttf/LiberationSans-Bold.ttf"
#endif
#define BUTTON 48
#define GAP 8

struct frontend {
	SDL_Renderer *ren;	/* draws into picture */
	SDL_Surface *picture;
	SDL_Color *colours;
	TTF_Font *font;
	int fontsize;
	bool timer;
};

struct blitter {
	SDL_Surface *s;
	SDL_Rect r;
};

void fatal(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fputc('\n', stderr);
	exit(1);
}

void get_random_seed(void **seed, int *size)
{
	Uint64 *s = snewn(2, Uint64);

	s[0] = time(NULL);
	s[1] = SDL_GetPerformanceCounter();
	*seed = s;
	*size = 2 * sizeof(*s);
}

void frontend_default_colour(frontend *fe, float *output)
{
	output[0] = output[1] = output[2] = 0.85f;
}

void activate_timer(frontend *fe) { fe->timer = true; }
void deactivate_timer(frontend *fe) { fe->timer = false; }

static frontend *use(drawing *dr, int colour)
{
	frontend *fe = GET_HANDLE_AS_TYPE(dr, frontend);
	SDL_Color c = fe->colours[colour];

	SDL_SetRenderDrawColor(fe->ren, c.r, c.g, c.b, 255);
	return fe;
}

static void sdl_text(drawing *dr, int x, int y, int fonttype, int fontsize, int align, int colour, const char *text)
{
	frontend *fe = GET_HANDLE_AS_TYPE(dr, frontend);
	SDL_Surface *s;
	SDL_Rect to;

	if (!fe->font || fe->fontsize != fontsize) {
		if (fe->font)
			TTF_CloseFont(fe->font);
		fe->font = TTF_OpenFont(FONT, fontsize);
		if (!fe->font)
			fatal("%s: %s", FONT, TTF_GetError());
		fe->fontsize = fontsize;
	}
	s = TTF_RenderUTF8_Blended(fe->font, text, fe->colours[colour]);
	if (!s)
		return;
	to = (SDL_Rect){x, y - (align & ALIGN_VCENTRE ? s->h / 2 : TTF_FontAscent(fe->font)), s->w, s->h};
	if (align & ALIGN_HCENTRE)
		to.x -= s->w / 2;
	else if (align & ALIGN_HRIGHT)
		to.x -= s->w;
	SDL_BlitSurface(s, NULL, fe->picture, &to);
	SDL_FreeSurface(s);
}

static void sdl_rect(drawing *dr, int x, int y, int w, int h, int colour)
{
	SDL_RenderFillRect(use(dr, colour)->ren, &(SDL_Rect){x, y, w, h});
}

static void sdl_line(drawing *dr, int x1, int y1, int x2, int y2, int colour)
{
	SDL_RenderDrawLine(use(dr, colour)->ren, x1, y1, x2, y2);
}

static int by_value(const void *a, const void *b)
{
	return *(const int *)a - *(const int *)b;
}

static void sdl_polygon(drawing *dr, const int *p, int n, int fill, int outline)
{
	int i, y, low = p[1], high = p[1], *cross = snewn(n, int);

	for (i = 0; i < n; i++) {
		low = min(low, p[2 * i + 1]);
		high = max(high, p[2 * i + 1]);
	}
	for (y = low; fill >= 0 && y <= high; y++) {
		int found = 0;

		for (i = 0; i < n; i++) {
			const int *a = p + 2 * i, *b = p + 2 * ((i + 1) % n);

			if ((a[1] <= y) != (b[1] <= y))
				cross[found++] = a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1]);
		}
		qsort(cross, found, sizeof(int), by_value);
		for (i = 0; i + 1 < found; i += 2)
			sdl_line(dr, cross[i], y, cross[i + 1], y, fill);
	}
	for (i = 0; i < n; i++)
		sdl_line(dr, p[2 * i], p[2 * i + 1], p[2 * ((i + 1) % n)], p[2 * ((i + 1) % n) + 1], outline);
	sfree(cross);
}

static void sdl_circle(drawing *dr, int cx, int cy, int radius, int fill, int outline)
{
	int p[2 * 48], i;

	for (i = 0; i < 48; i++) {
		p[2 * i] = cx + (int)SDL_floor(radius * SDL_cos(i * PI / 24) + 0.5);
		p[2 * i + 1] = cy + (int)SDL_floor(radius * SDL_sin(i * PI / 24) + 0.5);
	}
	sdl_polygon(dr, p, 48, fill, outline);
}

static void sdl_clip(drawing *dr, int x, int y, int w, int h)
{
	frontend *fe = GET_HANDLE_AS_TYPE(dr, frontend);
	SDL_Rect r = {x, y, w, h};

	SDL_RenderSetClipRect(fe->ren, &r);
	SDL_SetClipRect(fe->picture, &r);
}

static void sdl_unclip(drawing *dr)
{
	frontend *fe = GET_HANDLE_AS_TYPE(dr, frontend);

	SDL_RenderSetClipRect(fe->ren, NULL);
	SDL_SetClipRect(fe->picture, NULL);
}

/* The renderer collects what it draws: text and blitters go to the surface directly */
static void sdl_flush(drawing *dr) { SDL_RenderFlush(GET_HANDLE_AS_TYPE(dr, frontend)->ren); }
static void sdl_update(drawing *dr, int x, int y, int w, int h) {}

static void sdl_flushed_text(drawing *dr, int x, int y, int type, int size, int align, int colour, const char *text)
{
	sdl_flush(dr);
	sdl_text(dr, x, y, type, size, align, colour, text);
}

static blitter *sdl_blitter_new(drawing *dr, int w, int h)
{
	blitter *b = snew(blitter);

	b->s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGB888);
	b->r = (SDL_Rect){0, 0, w, h};
	return b;
}

static void sdl_blitter_free(drawing *dr, blitter *b)
{
	SDL_FreeSurface(b->s);
	sfree(b);
}

static void sdl_blitter_save(drawing *dr, blitter *b, int x, int y)
{
	sdl_flush(dr);
	b->r.x = x;
	b->r.y = y;
	SDL_BlitSurface(GET_HANDLE_AS_TYPE(dr, frontend)->picture, &b->r, b->s, NULL);
}

static void sdl_blitter_load(drawing *dr, blitter *b, int x, int y)
{
	SDL_Rect to = {x, y, b->r.w, b->r.h};

	sdl_flush(dr);
	SDL_BlitSurface(b->s, NULL, GET_HANDLE_AS_TYPE(dr, frontend)->picture, &to);
}

static const drawing_api api = {
	.version = 1,
	.draw_text = sdl_flushed_text, .draw_rect = sdl_rect, .draw_line = sdl_line,
	.draw_polygon = sdl_polygon, .draw_circle = sdl_circle, .draw_update = sdl_update,
	.clip = sdl_clip, .unclip = sdl_unclip, .start_draw = sdl_flush, .end_draw = sdl_flush,
	.blitter_new = sdl_blitter_new, .blitter_free = sdl_blitter_free,
	.blitter_save = sdl_blitter_save, .blitter_load = sdl_blitter_load,
};

/* A green button with an arrow in a circle */
static void draw_button(SDL_Surface *s)
{
	const Uint32 green = SDL_MapRGB(s->format, 48, 164, 108), white = SDL_MapRGB(s->format, 255, 255, 255);
	int x, y;

	SDL_FillRect(s, &(SDL_Rect){GAP, GAP, BUTTON, BUTTON}, white);
	SDL_FillRect(s, &(SDL_Rect){GAP + 3, GAP + 3, BUTTON - 6, BUTTON - 6}, green);
	for (y = -16; y < 16; y++) {
		for (x = -16; x < 16; x++) {
			int d = x * x + y * y;
			bool ring = d >= 81 && d < 169 && !(x > 0 && y < 0 && -y < x + 6);
			bool head = x >= 4 && y >= -11 && y < -1 && x - 4 <= y + 11;

			if (ring || head)
				SDL_FillRect(s, &(SDL_Rect){GAP + BUTTON / 2 + x, GAP + BUTTON / 2 + y, 1, 1}, white);
		}
	}
}

int main(int argc, char **argv)
{
	frontend fe = {0};
	SDL_Window *window;
	SDL_Surface *screen;
	SDL_Rect at;
	const char *error;
	midend *me;
	float *colours;
	int i, n, w, h;
	Uint32 last;
	bool quit = false, dragging = false;

	if (SDL_Init(SDL_INIT_VIDEO) || TTF_Init())
		fatal("%s", SDL_GetError());
	window = SDL_CreateWindow(thegame.name, 0, 0, 1024, 768, SDL_WINDOW_FULLSCREEN_DESKTOP);
	screen = window ? SDL_GetWindowSurface(window) : NULL;
	if (!screen)
		fatal("%s", SDL_GetError());

	me = midend_new(&fe, &thegame, &api, &fe);
	if (argc > 1 && (error = midend_game_id(me, argv[1])))
		fatal("%s: %s", argv[1], error);
	midend_new_game(me);
	colours = midend_colours(me, &n);
	fe.colours = snewn(n, SDL_Color);
	for (i = 0; i < n; i++)
		fe.colours[i] = (SDL_Color){colours[3 * i] * 255, colours[3 * i + 1] * 255, colours[3 * i + 2] * 255, 255};
	sfree(colours);
	/* Room for the buttons on both sides */
	w = screen->w - 2 * (BUTTON + 2 * GAP);
	h = screen->h - 2 * GAP;
	midend_size(me, &w, &h, true, 1.0);
	fe.picture = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGB888);
	fe.ren = fe.picture ? SDL_CreateSoftwareRenderer(fe.picture) : NULL;
	if (!fe.ren)
		fatal("%s", SDL_GetError());
	at = (SDL_Rect){(screen->w - w) / 2, (screen->h - h) / 2, w, h};
	midend_force_redraw(me);

	last = SDL_GetTicks();
	while (!quit) {
		SDL_Event e;
		Uint32 now;

		SDL_FillRect(screen, NULL, SDL_MapRGB(screen->format, fe.colours[0].r, fe.colours[0].g, fe.colours[0].b));
		SDL_BlitSurface(fe.picture, NULL, screen, &(SDL_Rect){at.x, at.y, at.w, at.h});
		draw_button(screen);
		SDL_UpdateWindowSurface(window);

		if (!SDL_WaitEventTimeout(&e, fe.timer ? 20 : 60000))
			e.type = 0;
		for (; e.type; e.type = SDL_PollEvent(&e) ? e.type : 0) {
			if (e.type == SDL_QUIT) {
				quit = true;
			} else if (e.type == SDL_MOUSEBUTTONDOWN) {
				int x = e.button.x, y = e.button.y;

				if (x < BUTTON + 2 * GAP && y < BUTTON + 2 * GAP) {
					midend_new_game(me);
					midend_force_redraw(me);
				} else if (midend_status(me)) {
					/* It is solved: any click goes on */
					midend_new_game(me);
					midend_force_redraw(me);
				} else {
					midend_process_key(me, x - at.x, y - at.y, LEFT_BUTTON);
					dragging = true;
				}
			} else if (e.type == SDL_MOUSEMOTION && dragging) {
				midend_process_key(me, e.motion.x - at.x, e.motion.y - at.y, LEFT_DRAG);
			} else if (e.type == SDL_MOUSEBUTTONUP && dragging) {
				midend_process_key(me, e.button.x - at.x, e.button.y - at.y, LEFT_RELEASE);
				dragging = false;
			}
		}
		now = SDL_GetTicks();
		if (fe.timer)
			midend_timer(me, (now - last) / 1000.0f);
		last = now;
	}
	midend_free(me);
	SDL_Quit();
	return 0;
}
