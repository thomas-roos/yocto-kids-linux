// SPDX-License-Identifier: MIT
/*
 * Full-screen start menu for kids: big pictures, one click starts a game.
 *
 * It only draws when something changes, so an old PC keeps its CPU time for the
 * game. While a game runs, a small "home" button lies on top of it for games
 * that cannot be left with the mouse.
 *
 * Programs with "timed" only run while kids-time has minutes left. A red clock shows them:
 * the full circle is one hour. When they are used up, the tile shows the program with
 * "earns", and a click starts that one. The maximum for the day is for all programs. After it
 * they show the moon, and a click does nothing: more bones only help tomorrow.
 */
#include <errno.h>
#include <math.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef KIDS_NO_X
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#endif

#include "SDL.h"
#include "SDL_image.h"
#ifndef KIDS_NO_X
#include "SDL_syswm.h"
#endif
#include "SDL_ttf.h"

#define MAX_APPS 24
#define HOME_SIZE 48
#define HOME_POLL_MS 200
#define KILL_AFTER_MS 4000
#define NO_WINDOW_MS 3000
#define DOUBLE_CLICK_MS 400

#ifndef DATADIR
#define DATADIR "/usr/share/kids-launcher"
#endif
#ifndef CONFIG
#define CONFIG "/etc/kids-launcher.conf"
#endif
#ifndef FONT
#define FONT "/usr/share/fonts/ttf/LiberationSans-Bold.ttf"
#endif
#define POWEROFF "/run/kids/poweroff"

struct app {
	char name[64];
	char icon[256];
	char command[512];
	bool home, timed, earns;
	SDL_Texture *picture, *label;
	int label_w, label_h;
	SDL_Rect tile;
};

/* The last one is the settings, which have a small gear instead of a tile */
#define SETTINGS MAX_APPS
static struct app apps[MAX_APPS + 1] = {[SETTINGS] = {.command = "kids-settings", .home = true}};
static bool has_settings;
static char **args;
static int napps;
static SDL_Window *window;
static SDL_Renderer *ren;
static SDL_Texture *background, *power, *yes, *no, *gear, *moon;
static SDL_Rect power_rect, yes_rect, no_rect, gear_rect;
static TTF_Font *font;
static int width, height;
static bool asking;		/* the "switch off?" question is shown */
static pid_t child;
static int running = -1;	/* index of the app that runs */
static long left = -1;		/* seconds for the timed programs, or for the one that runs, -1 is no limit */
static bool tomorrow;		/* the maximum for today is reached */
static Uint32 counted;		/* until here the time of the program is counted */

/* ---- configuration ---- */

static char *trim(char *s)
{
	char *end;

	while (*s == ' ' || *s == '\t')
		s++;
	end = s + strlen(s);
	while (end > s && strchr(" \t\r\n", end[-1]))
		*--end = 0;
	return s;
}

static bool in_path(const char *command)
{
	char name[256], file[1024];
	const char *path = getenv("PATH");
	size_t len = strcspn(command, " ");

	if (len == 0 || len >= sizeof(name))
		return false;
	memcpy(name, command, len);
	name[len] = 0;
	if (strchr(name, '/'))
		return access(name, X_OK) == 0;
	while (path && *path) {
		size_t n = strcspn(path, ":");

		snprintf(file, sizeof(file), "%.*s/%s", (int)n, path, name);
		if (access(file, X_OK) == 0)
			return true;
		path += n + (path[n] == ':');
	}
	return false;
}

/* Line: name | picture | home button (yes/no), timed or earns | command. Returns the errors. */
static int read_config(const char *file, bool all)
{
	FILE *f = fopen(file, "r");
	char line[1024];
	int nr = 0, errors = 0;

	if (!f) {
		fprintf(stderr, "%s: %s\n", file, strerror(errno));
		return 1;
	}
	while (fgets(line, sizeof(line), f)) {
		char *field[4], *extra, *p = trim(line);
		int i;

		nr++;
		if (*p == 0 || *p == '#')
			continue;
		for (i = 0; i < 4 && p; i++) {
			field[i] = p;
			/* the command may contain a pipe */
			p = i < 3 ? strchr(p, '|') : NULL;
			if (p)
				*p++ = 0;
			field[i] = trim(field[i]);
		}
		extra = i < 4 ? NULL : strchr(field[2], ' ');
		if (extra) {
			*extra++ = 0;
			extra = trim(extra);
		}
		if (i < 4 || (extra && strcmp(extra, "timed") && strcmp(extra, "earns")) || !*field[0] || !*field[3] || napps == MAX_APPS ||
		    (strcmp(field[2], "yes") && strcmp(field[2], "no"))) {
			fprintf(stderr, "%s:%d: not valid\n", file, nr);
			errors++;
			continue;
		}
		/* A game that is not in this image gets no picture */
		if (!all && !in_path(field[3]))
			continue;
		snprintf(apps[napps].name, sizeof(apps[napps].name), "%s", field[0]);
		snprintf(apps[napps].icon, sizeof(apps[napps].icon), "%s", field[1]);
		apps[napps].home = field[2][0] == 'y';
		apps[napps].timed = extra && *extra == 't';
		apps[napps].earns = extra && *extra == 'e';
		snprintf(apps[napps].command, sizeof(apps[napps].command), "%s", field[3]);
		napps++;
	}
	fclose(f);
	return errors;
}

/* ---- time ---- */

/* Without kids-time there is no limit */
static void ask_time(const char *what, long seconds)
{
	char command[64], answer[32] = "";
	FILE *p;

	snprintf(command, sizeof(command), "kids-time %s %ld", what, seconds);
	p = popen(command, "r");
	if (p) {
		if (!fgets(answer, sizeof(answer), p))
			answer[0] = 0;
		pclose(p);
	}
	left = answer[0] >= '0' && answer[0] <= '9' ? atol(answer) : -1;
	tomorrow = strstr(answer, "tomorrow") != NULL;
}

/* What is left while a program runs. Written every 30 seconds and at the end. */
static long time_left(bool write)
{
	long seconds = (SDL_GetTicks() - counted) / 1000;

	if (write || seconds >= 30 || seconds >= left) {
		ask_time(apps[running].timed ? "use" : "play", seconds);
		counted += seconds * 1000;
		return left;
	}
	return left - seconds;
}

static int earner(void)
{
	int i;

	for (i = 0; i < napps; i++)
		if (apps[i].earns)
			return i;
	return -1;
}

/* ---- pictures ---- */

static SDL_Surface *load_surface(const char *file, int size)
{
	char path[512];
	const char *dot = strrchr(file, '.');
	SDL_Surface *s, *scaled;
	SDL_RWops *rw;
	SDL_Rect to;

	snprintf(path, sizeof(path), "%s%s", file[0] == '/' ? "" : DATADIR "/", file);
	if (dot && !strcmp(dot, ".svg")) {
		rw = SDL_RWFromFile(path, "rb");
		s = rw ? IMG_LoadSizedSVG_RW(rw, size, size) : NULL;
		if (rw)
			SDL_RWclose(rw);
		if (!s)
			fprintf(stderr, "%s: %s\n", path, SDL_GetError());
		return s;
	}
	s = IMG_Load(path);
	if (!s) {
		fprintf(stderr, "%s: %s\n", path, IMG_GetError());
		return NULL;
	}
	/* Scale once here instead of in every frame */
	scaled = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ARGB8888, 0);
	SDL_FreeSurface(s);
	s = SDL_CreateRGBSurfaceWithFormat(0, size, size, 32, SDL_PIXELFORMAT_ARGB8888);
	if (scaled->w > scaled->h)
		to = (SDL_Rect){0, 0, size, size * scaled->h / scaled->w};
	else
		to = (SDL_Rect){0, 0, size * scaled->w / scaled->h, size};
	to.x = (size - to.w) / 2;
	to.y = (size - to.h) / 2;
	SDL_SetSurfaceBlendMode(scaled, SDL_BLENDMODE_NONE);
	SDL_SoftStretchLinear(scaled, NULL, s, &to);
	SDL_FreeSurface(scaled);
	return s;
}

static SDL_Texture *to_texture(SDL_Surface *s)
{
	SDL_Texture *t = s ? SDL_CreateTextureFromSurface(ren, s) : NULL;

	SDL_FreeSurface(s);
	if (t)
		SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
	return t;
}

/* A round rectangle, row by row */
static void round_box(SDL_Rect r, int radius, SDL_Color c)
{
	int y;

	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
	for (y = 0; y < r.h; y++) {
		int d = y < radius ? radius - y : y >= r.h - radius ? y - (r.h - radius) + 1 : 0;
		int in = d ? radius - (int)SDL_sqrt(radius * radius - d * d) : 0;

		SDL_RenderDrawLine(ren, r.x + in, r.y + y, r.x + r.w - 1 - in, r.y + y);
	}
}

/* Sky, sun and hills, drawn once into a texture */
static void make_background(void)
{
	int x, y;

	background = SDL_CreateTexture(ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_TARGET, width, height);
	SDL_SetRenderTarget(ren, background);
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_NONE);
	for (y = 0; y < height; y++) {
		SDL_SetRenderDrawColor(ren, 70 + 130 * y / height, 165 + 65 * y / height, 235 + 15 * y / height, 255);
		SDL_RenderDrawLine(ren, 0, y, width, y);
	}
	round_box((SDL_Rect){width - height / 4, -height / 12, height / 4, height / 4}, height / 8,
		  (SDL_Color){255, 220, 90, 255});
	for (x = 0; x < width; x++) {
		double p = (double)x / width;
		int back = height * (0.80 - 0.06 * SDL_sin(p * 7 + 1));
		int front = height * (0.90 - 0.05 * SDL_sin(p * 5 + 3));

		SDL_SetRenderDrawColor(ren, 130, 205, 105, 255);
		SDL_RenderDrawLine(ren, x, back, x, height);
		SDL_SetRenderDrawColor(ren, 95, 180, 80, 255);
		SDL_RenderDrawLine(ren, x, front, x, height);
	}
	SDL_SetRenderTarget(ren, NULL);
}

/* Put the tiles into the grid that allows the biggest pictures */
static void layout(void)
{
	int cols, best = 1, size = 0, tile_h, gap, i;
	int bar = height / 8;

	for (cols = 1; cols <= (napps ? napps : 1); cols++) {
		int rows = (napps + cols - 1) / cols;
		int w = width * 10 / (cols * 12 + 2);
		int h = rows ? (height - bar) * 10 / (rows * 14 + 2) : 0;
		int s = w < h ? w : h;

		if (s > size) {
			size = s;
			best = cols;
		}
	}
	if (size > height / 3)
		size = height / 3;
	gap = size / 5;
	tile_h = size * 6 / 5;
	for (i = 0; i < napps; i++) {
		int rows = (napps + best - 1) / best, row = i / best;
		int in_row = row == rows - 1 ? napps - row * best : best;
		int left = (width - in_row * size - (in_row - 1) * gap) / 2;
		int top = (height - bar - rows * tile_h - (rows - 1) * gap) / 2;

		apps[i].tile = (SDL_Rect){left + (i % best) * (size + gap), top + row * (tile_h + gap), size, tile_h};
	}
	power_rect = (SDL_Rect){width - bar, height - bar, bar * 4 / 5, bar * 4 / 5};
	gear_rect = (SDL_Rect){bar / 5, height - bar * 3 / 5, bar * 2 / 5, bar * 2 / 5};
	size = height / 4;
	yes_rect = (SDL_Rect){width / 2 - size * 5 / 4, height / 2 - size / 2, size, size};
	no_rect = (SDL_Rect){width / 2 + size / 4, height / 2 - size / 2, size, size};
}

static bool load_pictures(void)
{
	int i, size = napps ? apps[0].tile.w * 7 / 10 : 64;
	bool ok = true;

	font = TTF_OpenFont(FONT, napps ? apps[0].tile.w / 9 : 16);
	if (!font) {
		fprintf(stderr, "%s: %s\n", FONT, TTF_GetError());
		return false;
	}
	for (i = 0; i < napps; i++) {
		SDL_Surface *s = TTF_RenderUTF8_Blended(font, apps[i].name, (SDL_Color){40, 60, 90, 255});

		if (s) {
			apps[i].label_w = s->w;
			apps[i].label_h = s->h;
		}
		apps[i].label = to_texture(s);
		apps[i].picture = to_texture(load_surface(apps[i].icon, size));
		ok &= apps[i].label && apps[i].picture;
	}
	power = to_texture(load_surface("power.svg", power_rect.w));
	yes = to_texture(load_surface("yes.svg", yes_rect.w));
	no = to_texture(load_surface("no.svg", no_rect.w));
	gear = to_texture(load_surface("settings.svg", gear_rect.w));
	moon = to_texture(load_surface("moon.svg", size));
	return ok && power && yes && no && gear && moon;
}

static SDL_FPoint on_circle(int x, int y, float r, float part)
{
	float a = part * 2 * (float)M_PI;

	return (SDL_FPoint){x + r * SDL_sinf(a), y - r * SDL_cosf(a)};
}

static void pie(int x, int y, float r, float part, SDL_Color c)
{
	const int steps = 60;
	int i;

	for (i = 0; i < steps * part; i++) {
		SDL_Vertex v[3] = {
			{.position = {x, y}, .color = c},
			{.position = on_circle(x, y, r, (float)i / steps), .color = c},
			{.position = on_circle(x, y, r, SDL_min(part, (float)(i + 1) / steps)), .color = c},
		};

		SDL_RenderGeometry(ren, NULL, v, 3, NULL, 0);
	}
}

static void draw(int hover)
{
	int i, first = earner();

	SDL_RenderCopy(ren, background, NULL, NULL);
	for (i = 0; i < napps; i++) {
		SDL_Rect t = apps[i].tile, p, l;
		int size = t.w * 7 / 10;
		Uint8 alpha = i == hover || i == running ? 255 : 200;

		round_box((SDL_Rect){t.x + 4, t.y + 6, t.w, t.h}, t.w / 8, (SDL_Color){0, 40, 80, 50});
		round_box(t, t.w / 8, (SDL_Color){255, 255, i == running ? 170 : 255, alpha});
		p = (SDL_Rect){t.x + (t.w - size) / 2, t.y + t.w / 10, size, size};
		SDL_SetTextureAlphaMod(apps[i].picture, tomorrow || (apps[i].timed && left == 0) ? 60 : 255);
		SDL_RenderCopy(ren, apps[i].picture, NULL, &p);
		if (tomorrow || (apps[i].timed && left == 0 && first >= 0)) {
			SDL_Rect small = {p.x + size / 5, p.y + size / 5, size * 3 / 5, size * 3 / 5};

			SDL_RenderCopy(ren, tomorrow ? moon : apps[first].picture, NULL, &small);
		} else if (apps[i].timed && left > 0) {
			int r = t.w / 9, x = t.x + t.w - r * 4 / 3, y = t.y + r * 4 / 3;

			pie(x, y, r, 1, (SDL_Color){40, 60, 90, 255});
			pie(x, y, r * 0.9f, 1, (SDL_Color){255, 255, 255, 255});
			pie(x, y, r * 0.8f, SDL_min(1.0f, left / 3600.0f), (SDL_Color){229, 72, 77, 255});
		}
		l = (SDL_Rect){0, 0, apps[i].label_w, apps[i].label_h};
		if (l.w > t.w * 9 / 10) {
			l.h = l.h * (t.w * 9 / 10) / l.w;
			l.w = t.w * 9 / 10;
		}
		l.x = t.x + (t.w - l.w) / 2;
		l.y = t.y + t.h - t.h / 8 - l.h / 2;
		SDL_RenderCopy(ren, apps[i].label, NULL, &l);
	}
	SDL_RenderCopy(ren, power, NULL, &power_rect);
	if (has_settings)
		SDL_RenderCopy(ren, gear, NULL, &gear_rect);
	if (asking) {
		SDL_Rect box = {yes_rect.x - height / 12, yes_rect.y - height / 12,
				no_rect.x + no_rect.w - yes_rect.x + height / 6, yes_rect.h + height / 6};

		SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
		SDL_SetRenderDrawColor(ren, 0, 30, 60, 150);
		SDL_RenderFillRect(ren, NULL);
		round_box(box, height / 20, (SDL_Color){255, 255, 255, 255});
		SDL_RenderCopy(ren, yes, NULL, &yes_rect);
		SDL_RenderCopy(ren, no, NULL, &no_rect);
	}
	SDL_RenderPresent(ren);
}

/* ---- running a game ---- */

static void start(int i)
{
	char size[32];
	sigset_t none;

	snprintf(size, sizeof(size), "%dx%d", width, height);
#ifdef KIDS_NO_X
	/* Only one program can have /dev/fb0 open. check_size() gets it back. */
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
#endif
	child = fork();
	if (child == 0) {
		sigemptyset(&none);
		sigprocmask(SIG_SETMASK, &none, NULL);
		/* A process group of its own, to end the game with all it started */
		setsid();
		setenv("KIDS_SCREEN", size, 1);
#ifdef KIDS_NO_X
		/* Our patch of SDL2 shows the button */
		if (apps[i].home)
			setenv("SDL_FB_HOME", "1", 1);
#endif
		execl("/bin/sh", "sh", "-c", apps[i].command, (char *)NULL);
		_exit(127);
	}
	if (child < 0) {
		perror("fork");
		child = 0;
#ifdef KIDS_NO_X
		exit(1);	/* no screen any more: the session starts the menu again */
#endif
		return;
	}
	running = i;
	counted = SDL_GetTicks();
}

#ifdef KIDS_NO_X
/* unkernel-wasm32: SDL2 draws on the framebuffer, and the program that runs has it alone */
static bool window_visible(void) { return true; }
static void open_clock(void) {}
static void open_home(void) {}
static void close_home(void) {}
/* Without a screen SDL does not wait for events */
static bool home_clicked(void) { SDL_Delay(HOME_POLL_MS); return false; }
#else
/*
 * The home button is a plain X window with a connection of its own: SDL does not
 * deliver clicks on a window above the program of somebody else. The window
 * manager does not see it (override_redirect), so it can stay above the game.
 */
static Display *home_dpy;
static Window home, clock_win;
static int clock_size;

/* A window can be gone before the question about it arrives. Xlib would exit. */
static int ignore_error(Display *dpy, XErrorEvent *e)
{
	(void)dpy;
	(void)e;
	return 0;
}

/* Is a window of a program on the screen? The window manager keeps the list. */
static bool window_visible(void)
{
	SDL_SysWMinfo menu;
	Atom type;
	int format;
	unsigned long n = 0, rest, i;
	unsigned char *data = NULL;
	bool visible = false;

	home_dpy = home_dpy ? home_dpy : XOpenDisplay(NULL);
	SDL_VERSION(&menu.version);
	if (!home_dpy || !SDL_GetWindowWMInfo(window, &menu))
		return true;
	if (XGetWindowProperty(home_dpy, DefaultRootWindow(home_dpy),
			       XInternAtom(home_dpy, "_NET_CLIENT_LIST", False), 0, 256, False,
			       XA_WINDOW, &type, &format, &n, &rest, &data) != Success ||
	    type != XA_WINDOW || format != 32) {
		if (data)
			XFree(data);
		return true;
	}
	for (i = 0; i < n && !visible; i++) {
		Window w = ((Window *)data)[i];
		XWindowAttributes a;

		/* A minimized window is not viewable */
		visible = w != menu.info.x11.window && XGetWindowAttributes(home_dpy, w, &a) &&
			  a.map_state == IsViewable;
	}
	XFree(data);
	return visible;
}

static void draw_home(void)
{
	/* A house, in 1/24 of the button */
	static const char shape[][2] = {{12, 4}, {21, 12}, {18, 12}, {18, 20}, {6, 20}, {6, 12}, {3, 12}};
	const int n = sizeof(shape) / sizeof(shape[0]), u = HOME_SIZE / 24;
	const unsigned long red = 0xe5484d, white = 0xffffff;
	GC gc = DefaultGC(home_dpy, DefaultScreen(home_dpy));
	XPoint pt[sizeof(shape) / sizeof(shape[0])];
	int i;

	for (i = 0; i < n; i++)
		pt[i] = (XPoint){shape[i][0] * u, shape[i][1] * u};
	XSetForeground(home_dpy, gc, white);
	XFillRectangle(home_dpy, home, gc, 0, 0, HOME_SIZE, HOME_SIZE);
	XSetForeground(home_dpy, gc, red);
	XSetLineAttributes(home_dpy, gc, 3, LineSolid, CapButt, JoinMiter);
	XDrawRectangle(home_dpy, home, gc, 1, 1, HOME_SIZE - 3, HOME_SIZE - 3);
	XFillPolygon(home_dpy, home, gc, pt, n, Nonconvex, CoordModeOrigin);
	XSetForeground(home_dpy, gc, white);
	XFillRectangle(home_dpy, home, gc, 10 * u, 14 * u, 4 * u, 6 * u);
}

/* Like a kitchen timer: the red part gets smaller */
static void draw_clock(void)
{
	GC gc = DefaultGC(home_dpy, DefaultScreen(home_dpy));
	int s = clock_size, angle = SDL_min(time_left(false), 3600) / 10;

	XSetForeground(home_dpy, gc, 0xffffff);
	XFillRectangle(home_dpy, clock_win, gc, 0, 0, s, s);
	XSetForeground(home_dpy, gc, 0x283c5a);
	XSetLineAttributes(home_dpy, gc, 3, LineSolid, CapButt, JoinMiter);
	XDrawArc(home_dpy, clock_win, gc, 3, 3, s - 7, s - 7, 0, 360 * 64);
	XSetForeground(home_dpy, gc, 0xe5484d);
	XFillArc(home_dpy, clock_win, gc, 6, 6, s - 12, s - 12, 90 * 64, -angle * 64);
}

/* In the row of buttons of kids-videos this place is free */
static void open_clock(void)
{
	XSetWindowAttributes a = {.override_redirect = True, .event_mask = ExposureMask};

	home_dpy = home_dpy ? home_dpy : XOpenDisplay(NULL);
	if (!home_dpy)
		return;
	clock_size = height / 12;
	clock_win = XCreateWindow(home_dpy, DefaultRootWindow(home_dpy), width * 27 / 100 - clock_size / 2,
				  height - clock_size - height / 28, clock_size, clock_size, 0, CopyFromParent,
				  InputOutput, CopyFromParent, CWOverrideRedirect | CWEventMask, &a);
	XMapRaised(home_dpy, clock_win);
	XFlush(home_dpy);
}

static void open_home(void)
{
	XSetWindowAttributes a = {.override_redirect = True, .event_mask = ButtonPressMask | ExposureMask};

	home_dpy = home_dpy ? home_dpy : XOpenDisplay(NULL);
	if (!home_dpy)
		return;
	home = XCreateWindow(home_dpy, DefaultRootWindow(home_dpy), width - HOME_SIZE - 8, 8, HOME_SIZE, HOME_SIZE,
			     0, CopyFromParent, InputOutput, CopyFromParent, CWOverrideRedirect | CWEventMask, &a);
	XMapRaised(home_dpy, home);
	XFlush(home_dpy);
}

static void close_home(void)
{
	if (home)
		XDestroyWindow(home_dpy, home);
	if (clock_win)
		XDestroyWindow(home_dpy, clock_win);
	if (home || clock_win)
		XSync(home_dpy, True);
	home = clock_win = 0;
}

/* Keep the button and the clock on top of the game. Returns true if it was clicked. */
static bool home_clicked(void)
{
	bool clicked = false;
	XEvent e;

	if (!home && !clock_win)
		return false;
	while (XPending(home_dpy)) {
		XNextEvent(home_dpy, &e);
		if (e.type == Expose && e.xexpose.window == home)
			draw_home();
		if (e.type == Expose && e.xexpose.window == clock_win)
			draw_clock();
		clicked |= e.type == ButtonPress;
	}
	if (home)
		XRaiseWindow(home_dpy, home);
	if (clock_win) {
		static long shown;
		long now = time_left(false) / 10;

		if (now != shown)
			draw_clock();
		shown = now;
		XRaiseWindow(home_dpy, clock_win);
	}
	XFlush(home_dpy);
	return clicked;
}
#endif

static void switch_off(void)
{
	/* kids-poweroff.path waits for this file, no root rights are needed */
	FILE *f = fopen(POWEROFF, "w");

	if (f)
		fclose(f);
	else
		perror(POWEROFF);
}

static int app_at(SDL_Point p)
{
	int i;

	for (i = 0; i < napps; i++)
		if (SDL_PointInRect(&p, &apps[i].tile))
			return i;
	return -1;
}

#ifdef KIDS_NO_X
/* The program had the screen: start again. Not /proc/self/exe, that can be unkernel's helper. */
static void check_size(void)
{
	SDL_Quit();
	execvp(args[0], args);
	exit(1);
}
#else
/* The settings can change the size of the screen. All pictures depend on it: start again. */
static void check_size(void)
{
	XWindowAttributes a;

	home_dpy = home_dpy ? home_dpy : XOpenDisplay(NULL);
	if (!home_dpy || !XGetWindowAttributes(home_dpy, DefaultRootWindow(home_dpy), &a) ||
	    (a.width == width && a.height == height))
		return;
	SDL_Quit();
	execv("/proc/self/exe", args);
	exit(1);
}
#endif

static void loop(void)
{
	Uint32 closing = 0, last_click = 0, seen = 0;	/* seen: last time with a window */
	int hover = -1;
	bool dirty = true, quit = false;

	while (!quit) {
		SDL_Event e;
		int got;

		if (dirty)
			draw(hover);
		dirty = false;
		got = child ? SDL_WaitEventTimeout(&e, HOME_POLL_MS) : SDL_WaitEvent(&e);
		for (; got; got = SDL_PollEvent(&e)) {
			if (e.type == SDL_QUIT) {
				quit = true;
			} else if (e.type == SDL_WINDOWEVENT) {
				dirty |= e.window.event == SDL_WINDOWEVENT_EXPOSED;
			} else if (child) {
				/* the menu waits until the game ends */
			} else if (e.type == SDL_MOUSEMOTION) {
				int now = asking ? -1 : app_at((SDL_Point){e.motion.x, e.motion.y});

				dirty |= now != hover;
				hover = now;
			} else if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
				/* Kids double-click: the second click must not answer a question */
				if (last_click && SDL_GetTicks() - last_click < DOUBLE_CLICK_MS)
					continue;
				last_click = SDL_GetTicks() | 1;
				SDL_Point p = {e.button.x, e.button.y};
				int i = has_settings && SDL_PointInRect(&p, &gear_rect) ? SETTINGS : app_at(p);

				dirty = true;
				if (asking) {
					if (SDL_PointInRect(&p, &yes_rect))
						switch_off();
					asking = false;
				} else if (SDL_PointInRect(&p, &power_rect)) {
					asking = true;
				} else if (i >= 0) {
					/* It can be another day by now */
					ask_time("left", 0);
					if (i != SETTINGS && tomorrow)
						i = -1;
					else if (i != SETTINGS && apps[i].timed && left == 0)
						i = earner();
					if (i >= 0 && i != SETTINGS && !apps[i].timed)
						ask_time("play", 0);
					if (i >= 0)
						start(i);
					if (child && apps[i].home)
						open_home();
					if (child && apps[i].timed && left > 0)
						open_clock();
				}
			}
		}
		if (!child)
			continue;
		if (home_clicked() && !closing) {
			kill(-child, SIGTERM);
			closing = SDL_GetTicks() | 1;
		}
		if (running != SETTINGS && left >= 0 && !closing && time_left(false) == 0) {
			/* Tux Paint saves the picture then, without a question. It ends the others. */
			kill(-child, SIGUSR1);
			closing = SDL_GetTicks() | 1;
		}
		/*
		 * Minimized, or closed but still at work: the menu is on the screen, so it
		 * has to work. A program that has not opened its window yet may take its time.
		 */
		if (!closing) {
			if (window_visible()) {
				seen = SDL_GetTicks() | 1;
			} else if (seen && SDL_GetTicks() - seen > NO_WINDOW_MS) {
				kill(-child, SIGTERM);
				closing = SDL_GetTicks() | 1;
			}
		}
		if (closing && SDL_GetTicks() - closing > KILL_AFTER_MS)
			kill(-child, SIGKILL);
		if (waitpid(child, NULL, WNOHANG) == child) {
			close_home();
			if (running != SETTINGS && left >= 0)
				time_left(true);
			ask_time("left", 0);
			child = 0;
			check_size();
			closing = 0;
			seen = 0;
			running = -1;
			hover = -1;
			dirty = true;
			/* Clicks that were meant for the game */
			SDL_FlushEvents(SDL_MOUSEMOTION, SDL_MOUSEWHEEL);
			SDL_RaiseWindow(window);
		}
	}
}

int main(int argc, char **argv)
{
	const char *config = CONFIG, *shot = NULL;
	bool check = false;
	int opt, ret = 0;

	args = argv;
	while ((opt = getopt(argc, argv, "c:ns:")) != -1) {
		if (opt == 'c') {
			config = optarg;
		} else if (opt == 'n') {
			check = true;
		} else if (opt == 's') {
			shot = optarg;
		} else {
			fprintf(stderr, "Usage: %s [-c CONFIG] [-n | -s PICTURE.bmp]\n"
				"  -n  check the configuration only\n"
				"  -s  save a picture of the menu and exit\n", argv[0]);
			return 2;
		}
	}
	if (read_config(config, check || shot)) {
		if (check || napps == 0)
			return 1;
	}
	if (check) {
		printf("%d programs\n", napps);
		return 0;
	}

	/* Without this, the first click after a game is lost: it only sets the focus */
	SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
	if (SDL_Init(SDL_INIT_VIDEO) || TTF_Init()) {
		fprintf(stderr, "SDL: %s\n", SDL_GetError());
		return 1;
	}
#ifndef KIDS_NO_X
	XSetErrorHandler(ignore_error);
#endif
	window = SDL_CreateWindow("kids-launcher", 0, 0, 1024, 768,
				  shot ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
	ren = window ? SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE) : NULL;
	if (!ren) {
		fprintf(stderr, "SDL: %s\n", SDL_GetError());
		return 1;
	}
	SDL_GetRendererOutputSize(ren, &width, &height);
	has_settings = in_path(apps[SETTINGS].command);
	ask_time("left", 0);
	layout();
	make_background();
	if (!load_pictures())
		ret = 1;
	if (shot) {
		SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);

		draw(0);
		draw(0);
		if (SDL_RenderReadPixels(ren, NULL, s->format->format, s->pixels, s->pitch) || SDL_SaveBMP(s, shot))
			ret = 1;
	} else if (font) {
		loop();
		ret = 0;
	}
	SDL_Quit();
	return ret;
}
