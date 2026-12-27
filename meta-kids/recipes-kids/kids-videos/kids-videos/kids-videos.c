// SPDX-License-Identifier: MIT
/*
 * Offline videos for children who cannot read yet: a click on a picture plays the video.
 *
 * kids-videos [-t] [folder]    default: /usr/share/kids-videos
 *   Each NAME.webm in the folder has a picture NAME.png. The names give the order.
 *   -t: play the first video for a moment, jump near its end and wait for the menu
 *
 * GStreamer draws into a window of its own above the buttons, so the house to leave is
 * always there. The video sink is chosen here: GStreamer would take OpenGL, which old
 * laptops only have in software.
 */
#include <gst/gst.h>
#include <gst/video/videooverlay.h>
#include <SDL.h>
#include <SDL_image.h>
#include <SDL_syswm.h>
#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef DATADIR
#define DATADIR "/usr/share/kids-videos"
#endif
#define MAX_VIDEOS 200
#define COLUMNS 3
#define ROWS 3
#define PAGE (COLUMNS * ROWS)

static char *names[MAX_VIDEOS];
static SDL_Texture *pictures[MAX_VIDEOS];
static int nvideos, page, width, height, mouse_x, mouse_y;
static const char *folder = DATADIR "/videos";
static SDL_Window *window;
static SDL_Renderer *ren;
static Display *display;
static Window video;
static GstElement *player;
static bool playing, paused;

static int by_name(const void *a, const void *b)
{
	return strcmp(*(char *const *)a, *(char *const *)b);
}

static void find_videos(void)
{
	DIR *d = opendir(folder);
	struct dirent *e;

	while (d && nvideos < MAX_VIDEOS && (e = readdir(d))) {
		size_t len = strlen(e->d_name);

		if (len > 5 && !strcmp(e->d_name + len - 5, ".webm"))
			names[nvideos++] = strndup(e->d_name, len - 5);
	}
	if (d)
		closedir(d);
	qsort(names, nvideos, sizeof(names[0]), by_name);
}

static SDL_Texture *load(const char *dir, const char *name, const char *end)
{
	char path[1024];
	SDL_Texture *t;

	snprintf(path, sizeof(path), "%s/%s%s", dir, name, end);
	t = IMG_LoadTexture(ren, path);
	if (!t)
		fprintf(stderr, "%s: %s\n", path, SDL_GetError());
	return t;
}

/* ---- places ---- */

static int unit(float percent)
{
	return (int)(percent * height / 100);
}

/* Five places for buttons in the row at the bottom: 0 is left, 4 is right */
static SDL_Rect button(int place)
{
	int size = unit(13);

	return (SDL_Rect){unit(2) + place * (width - unit(4) - size) / 4, height - size - unit(1), size, size};
}

static SDL_Rect tile(int i)
{
	int gap = unit(3), w = (width - (COLUMNS + 1) * gap) / COLUMNS, h = (unit(84) - (ROWS + 1) * gap) / ROWS;

	return (SDL_Rect){gap + i % COLUMNS * (w + gap), gap + i / COLUMNS * (h + gap), w, h};
}

static bool inside(SDL_Rect r)
{
	return SDL_PointInRect(&(SDL_Point){mouse_x, mouse_y}, &r);
}

/* ---- playing ---- */

/*
 * With Xv the graphics chip scales. Without it the CPU has to: in the small YUV picture and
 * before the colours, this takes half the time that playbin needs for it.
 */
static GstElement *make_output(GstElement **sink)
{
	static const char *const sinks[] = {"xvimagesink", "ximagesink"};

	for (size_t i = 0; i < G_N_ELEMENTS(sinks); i++) {
		char *text = g_strdup_printf("videoscale ! videoconvert ! %s name=sink", sinks[i]);
		GstElement *bin = gst_parse_bin_from_description(text, TRUE, NULL);

		g_free(text);
		if (!bin)
			continue;
		*sink = gst_bin_get_by_name(GST_BIN(bin), "sink");
		if (gst_element_set_state(*sink, GST_STATE_READY) != GST_STATE_CHANGE_FAILURE) {
			gst_element_set_state(*sink, GST_STATE_NULL);
			return bin;
		}
		gst_element_set_state(*sink, GST_STATE_NULL);
		gst_object_unref(*sink);
		gst_object_unref(bin);
	}
	return NULL;
}

static void stop(void)
{
	if (!player)
		return;
	gst_element_set_state(player, GST_STATE_NULL);
	gst_object_unref(player);
	player = NULL;
	playing = false;
	XDestroyWindow(display, video);
	XSync(display, False);
}

static void play(int i)
{
	SDL_SysWMinfo info;
	GstElement *sink, *output = make_output(&sink);
	char path[1024];
	char *uri;

	SDL_VERSION(&info.version);
	player = gst_element_factory_make("playbin", NULL);
	if (!output || !player || !SDL_GetWindowWMInfo(window, &info)) {
		fprintf(stderr, "Cannot play: GStreamer or X11 is missing\n");
		exit(1);
	}
	display = info.info.x11.display;
	video = XCreateSimpleWindow(display, info.info.x11.window, 0, 0, width, unit(85), 0, 0, 0);
	XMapWindow(display, video);
	XSync(display, False);
	snprintf(path, sizeof(path), "%s/%s.webm", folder, names[i]);
	uri = gst_filename_to_uri(path, NULL);
	/* Video, sound, volume, and no conversion before our output */
	g_object_set(player, "uri", uri, "video-sink", output, "flags", 0x1 | 0x2 | 0x10 | 0x40, NULL);
	g_free(uri);
	gst_video_overlay_set_window_handle(GST_VIDEO_OVERLAY(sink), video);
	gst_video_overlay_handle_events(GST_VIDEO_OVERLAY(sink), FALSE);
	gst_object_unref(sink);
	gst_element_set_state(player, GST_STATE_PLAYING);
	playing = true;
	paused = false;
}

/* 0 to 1 */
static float progress(void)
{
	gint64 at = 0, all = 0;

	if (!gst_element_query_position(player, GST_FORMAT_TIME, &at) ||
	    !gst_element_query_duration(player, GST_FORMAT_TIME, &all) || all <= 0)
		return 0;
	return SDL_min(1.0f, (float)at / all);
}

/* False when the video has ended or is broken: back to the menu */
static bool still_playing(void)
{
	GstBus *bus = gst_element_get_bus(player);
	GstMessage *m = gst_bus_pop_filtered(bus, GST_MESSAGE_EOS | GST_MESSAGE_ERROR);

	gst_object_unref(bus);
	if (!m)
		return true;
	if (GST_MESSAGE_TYPE(m) == GST_MESSAGE_ERROR) {
		GError *e = NULL;

		gst_message_parse_error(m, &e, NULL);
		fprintf(stderr, "%s\n", e->message);
		g_error_free(e);
	}
	gst_message_unref(m);
	return false;
}

/* ---- drawing ---- */

static void draw(void)
{
	static SDL_Texture *home, *quit, *pause_, *play_, *back, *next;

	if (!home) {
		home = load(DATADIR, "home", ".svg");
		quit = load(DATADIR, "quit", ".svg");
		pause_ = load(DATADIR, "pause", ".svg");
		play_ = load(DATADIR, "play", ".svg");
		back = load(DATADIR, "back", ".svg");
		next = load(DATADIR, "next", ".svg");
	}
	SDL_SetRenderDrawColor(ren, 38, 50, 84, 255);
	SDL_RenderClear(ren);
	if (playing) {
		SDL_Rect left = button(0), middle = button(2), bar = {0, unit(85), (int)(width * progress()), unit(1)};

		SDL_SetRenderDrawColor(ren, 255, 200, 40, 255);
		SDL_RenderFillRect(ren, &bar);
		SDL_RenderCopy(ren, home, NULL, &left);
		SDL_RenderCopy(ren, paused ? play_ : pause_, NULL, &middle);
		SDL_RenderPresent(ren);
		return;
	}
	for (int i = page * PAGE; i < nvideos && i < (page + 1) * PAGE; i++) {
		SDL_Rect r = tile(i % PAGE), frame = {r.x - unit(1), r.y - unit(1), r.w + unit(2), r.h + unit(2)};

		if (!pictures[i])
			pictures[i] = load(folder, names[i], ".png");
		SDL_SetRenderDrawColor(ren, 255, inside(r) ? 200 : 255, inside(r) ? 40 : 255, 255);
		SDL_RenderFillRect(ren, &frame);
		SDL_RenderCopy(ren, pictures[i] ? pictures[i] : play_, NULL, &r);
	}
	SDL_RenderCopy(ren, quit, NULL, &(SDL_Rect){button(0).x, button(0).y, button(0).w, button(0).h});
	if (page > 0)
		SDL_RenderCopy(ren, back, NULL, &(SDL_Rect){button(3).x, button(3).y, button(3).w, button(3).h});
	if ((page + 1) * PAGE < nvideos)
		SDL_RenderCopy(ren, next, NULL, &(SDL_Rect){button(4).x, button(4).y, button(4).w, button(4).h});
	SDL_RenderPresent(ren);
}

/* False: the program ends */
static bool clicked(void)
{
	if (playing) {
		if (inside(button(0))) {
			stop();
		} else if (inside(button(2))) {
			paused = !paused;
			gst_element_set_state(player, paused ? GST_STATE_PAUSED : GST_STATE_PLAYING);
		}
		return true;
	}
	if (inside(button(0)))
		return false;
	if (page > 0 && inside(button(3)))
		page--;
	else if ((page + 1) * PAGE < nvideos && inside(button(4)))
		page++;
	else
		for (int i = page * PAGE; i < nvideos && i < (page + 1) * PAGE; i++)
			if (inside(tile(i % PAGE))) {
				play(i);
				break;
			}
	return true;
}

/* ---- test ---- */

static void click_at(SDL_Rect r)
{
	mouse_x = r.x + r.w / 2;
	mouse_y = r.y + r.h / 2;
	clicked();
	draw();
}

static gint64 position(void)
{
	gint64 at = 0;

	gst_element_query_position(player, GST_FORMAT_TIME, &at);
	return at;
}

static int check(bool ok, const char *name)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
	return !ok;
}

static int self_test(void)
{
	int bad = check(nvideos > 0, "there are videos");
	gint64 at;

	if (!nvideos)
		return 1;
	draw();
	bad += check(pictures[0] != NULL, "the first video has a picture");
	click_at(tile(0));
	SDL_Delay(4000);
	bad += check(playing && still_playing() && position() > GST_SECOND / 2, "a click plays the video");
	click_at(button(2));
	SDL_Delay(500);
	at = position();
	SDL_Delay(500);
	bad += check(paused && position() == at, "pause");
	click_at(button(2));
	SDL_Delay(1500);
	bad += check(!paused && position() > at, "play again");
	click_at(button(0));
	bad += check(!playing, "the house leads back to the menu");
	click_at(tile(0));
	SDL_Delay(1000);
	at = 0;
	gst_element_query_duration(player, GST_FORMAT_TIME, &at);
	gst_element_seek_simple(player, GST_FORMAT_TIME, GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_KEY_UNIT, at - GST_SECOND / 2);
	for (int i = 0; i < 200 && playing; i++) {
		if (!still_playing())
			stop();
		SDL_Delay(100);
	}
	bad += check(!playing, "the end of the video leads back to the menu");
	return bad;
}

int main(int argc, char **argv)
{
	bool test = false, run = true;
	int bad = 0;

	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "-t"))
			test = true;
		else
			folder = argv[i];
	}
	gst_init(NULL, NULL);
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
	if (SDL_Init(SDL_INIT_VIDEO) != 0 ||
	    !(window = SDL_CreateWindow("kids-videos", 0, 0, 1024, 768, SDL_WINDOW_FULLSCREEN_DESKTOP)) ||
	    !(ren = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE))) {
		fprintf(stderr, "%s\n", SDL_GetError());
		return 1;
	}
	SDL_GetRendererOutputSize(ren, &width, &height);
	find_videos();
	if (test)
		bad = self_test();
	while (run && !test) {
		SDL_Event e;

		draw();
		/* Only the progress moves by itself */
		if (SDL_WaitEventTimeout(&e, playing ? 500 : 5000)) {
			do {
				if (e.type == SDL_QUIT) {
					run = false;
				} else if (e.type == SDL_MOUSEMOTION) {
					mouse_x = e.motion.x;
					mouse_y = e.motion.y;
				} else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
					/* The event has the old place when the pointer jumped off the video.
					   The window fills the screen, so both count from the same corner. */
					SDL_GetGlobalMouseState(&mouse_x, &mouse_y);
					run = run && clicked();
				}
			} while (SDL_PollEvent(&e));
		}
		if (playing && !still_playing())
			stop();
	}
	if (playing)
		stop();
	SDL_Quit();
	return bad != 0;
}
