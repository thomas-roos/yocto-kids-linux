// SPDX-License-Identifier: MIT
/*
 * Settings for the parents: Wi-Fi, sound, keyboard, help and time. A sum at the start keeps
 * small children out. What needs root is done by kids-admin behind a socket.
 */
#include <gio/gunixsocketaddress.h>
#include <gtk/gtk.h>
#include <gdk/gdkx.h>
#include <stdlib.h>
#include <string.h>
#include <X11/Xlib.h>

#define SOCKET "/run/kids-settings.sock"

static GtkWidget *window, *stack;
static GtkWidget *sum_text, *wifi_text, *wifi_list, *wifi_button, *key_text, *help_text;
static char typed[4];
static int sum;

/* ---- questions to kids-admin ---- */

typedef void (*answer_fn)(gboolean ok, char *text);

static void ask_thread(GTask *task, gpointer source, gpointer request, GCancellable *cancel)
{
	GSocketClient *client = g_socket_client_new();
	GSocketAddress *address = g_unix_socket_address_new(SOCKET);
	GSocketConnection *c = g_socket_client_connect(client, G_SOCKET_CONNECTABLE(address), NULL, NULL);
	GString *answer = g_string_new(NULL);
	char part[4096];
	gssize n;

	(void)source;
	(void)cancel;
	if (c) {
		g_output_stream_write_all(g_io_stream_get_output_stream(G_IO_STREAM(c)), request,
					  strlen(request), NULL, NULL, NULL);
		g_socket_shutdown(g_socket_connection_get_socket(c), FALSE, TRUE, NULL);
		while ((n = g_input_stream_read(g_io_stream_get_input_stream(G_IO_STREAM(c)), part,
						sizeof(part), NULL, NULL)) > 0)
			g_string_append_len(answer, part, n);
		g_object_unref(c);
	}
	g_object_unref(address);
	g_object_unref(client);
	g_task_return_pointer(task, g_string_free(answer, FALSE), g_free);
}

static void ask_done(GObject *source, GAsyncResult *result, gpointer fn)
{
	char *answer = g_task_propagate_pointer(G_TASK(result), NULL);
	char *text = answer ? strchr(answer, '\n') : NULL;

	(void)source;
	if (text)
		*text++ = 0;
	if (fn)
		((answer_fn)fn)(text && !strcmp(answer, "ok"), text ? text : "This does not work right now.");
	g_free(answer);
}

/* The window stays usable while kids-admin works */
static void ask(char *request, answer_fn fn)
{
	GTask *task = g_task_new(NULL, NULL, ask_done, fn);

	g_task_set_task_data(task, request, g_free);
	g_task_run_in_thread(task, ask_thread);
	g_object_unref(task);
}

/* ---- parts of the window ---- */

static GtkWidget *label(const char *text, const char *style)
{
	GtkWidget *w = gtk_label_new(text);

	gtk_label_set_line_wrap(GTK_LABEL(w), TRUE);
	gtk_label_set_xalign(GTK_LABEL(w), 0);
	if (style)
		gtk_style_context_add_class(gtk_widget_get_style_context(w), style);
	return w;
}

static GtkWidget *button(const char *text, GCallback clicked, gpointer data)
{
	GtkWidget *w = gtk_button_new_with_label(text);

	g_signal_connect(w, "clicked", clicked, data);
	return w;
}

static GtkWidget *page(const char *name, const char *title)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);

	gtk_container_set_border_width(GTK_CONTAINER(box), 24);
	gtk_box_pack_start(GTK_BOX(box), label(title, "title"), FALSE, FALSE, 0);
	gtk_stack_add_titled(GTK_STACK(stack), box, name, title);
	return box;
}

static void add(GtkWidget *box, GtkWidget *w)
{
	gtk_box_pack_start(GTK_BOX(box), w, FALSE, FALSE, 0);
}

static void set_text(GtkWidget *w, char *text)
{
	gtk_label_set_text(GTK_LABEL(w), g_strchomp(text));
}

/* ---- Wi-Fi ---- */

static void wifi_status_answer(gboolean ok, char *text)
{
	(void)ok;
	set_text(wifi_text, text);
}

static gboolean wifi_status(gpointer data)
{
	(void)data;
	if (!g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(stack)), "wifi"))
		ask(g_strdup("wifi-status\n"), wifi_status_answer);
	return G_SOURCE_CONTINUE;
}

static void wifi_set_answer(gboolean ok, char *text)
{
	(void)ok;
	set_text(wifi_text, text);
}

static void show_password(GtkToggleButton *b, gpointer entry)
{
	gtk_entry_set_visibility(GTK_ENTRY(entry), gtk_toggle_button_get_active(b));
}

static void wifi_chosen(GtkListBox *list, GtkListBoxRow *row, gpointer data)
{
	const char *name = g_object_get_data(G_OBJECT(row), "name");
	const char *kind = g_object_get_data(G_OBJECT(row), "kind");
	char *title = g_strdup_printf("Password for %s", (char *)g_object_get_data(G_OBJECT(row), "shown"));
	GtkWidget *dialog, *box, *entry, *show;

	(void)list;
	(void)data;
	if (!strcmp(kind, "open")) {
		ask(g_strdup_printf("wifi-set\n%s\nopen\n\n", name), wifi_set_answer);
		g_free(title);
		return;
	}
	if (!strcmp(kind, "other")) {
		gtk_label_set_text(GTK_LABEL(wifi_text), "This kind of network is not supported.");
		g_free(title);
		return;
	}
	dialog = gtk_dialog_new_with_buttons("Wi-Fi", GTK_WINDOW(window), GTK_DIALOG_MODAL,
					     "Cancel", GTK_RESPONSE_CANCEL, "Connect", GTK_RESPONSE_OK, NULL);
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);
	box = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
	gtk_container_set_border_width(GTK_CONTAINER(box), 24);
	gtk_box_set_spacing(GTK_BOX(box), 14);
	entry = gtk_entry_new();
	gtk_entry_set_max_length(GTK_ENTRY(entry), 63);
	gtk_entry_set_width_chars(GTK_ENTRY(entry), 30);
	gtk_entry_set_activates_default(GTK_ENTRY(entry), TRUE);
	show = gtk_check_button_new_with_label("Show the password");
	g_signal_connect(show, "toggled", G_CALLBACK(show_password), entry);
	gtk_entry_set_visibility(GTK_ENTRY(entry), FALSE);
	add(box, label(title, NULL));
	add(box, entry);
	add(box, show);
	gtk_widget_show_all(box);
	gtk_widget_grab_focus(entry);
	if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK)
		ask(g_strdup_printf("wifi-set\n%s\n%s\n%s\n", name, kind, gtk_entry_get_text(GTK_ENTRY(entry))),
		    wifi_set_answer);
	gtk_widget_destroy(dialog);
	g_free(title);
}

static void wifi_scan(void);

static gboolean wifi_scan_again(gpointer data)
{
	(void)data;
	if (gtk_widget_get_sensitive(wifi_button) &&
	    !g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(stack)), "wifi"))
		wifi_scan();
	return G_SOURCE_REMOVE;
}

static void wifi_scan_answer(gboolean ok, char *text)
{
	char **lines = g_strsplit(ok ? text : "", "\n", -1);
	int i, found = 0;

	gtk_container_foreach(GTK_CONTAINER(wifi_list), (GtkCallback)gtk_widget_destroy, NULL);
	for (i = 0; lines[i]; i++) {
		char **f = g_strsplit(lines[i], "\t", 3);	/* signal, security, name */

		if (g_strv_length(f) == 3) {
			GString *shown = g_string_new(NULL);
			const char *p;
			char *valid, *line;
			GtkWidget *w, *row = gtk_list_box_row_new();
			int signal = atoi(f[0]);

			for (p = f[2]; *p; p++) {
				if (p[0] == '\\' && p[1] == 'x' && g_ascii_isxdigit(p[2]) && g_ascii_isxdigit(p[3])) {
					g_string_append_c(shown, g_ascii_xdigit_value(p[2]) * 16 +
								 g_ascii_xdigit_value(p[3]));
					p += 3;
				} else if (p[0] == '\\' && p[1]) {
					g_string_append_c(shown, *++p);
				} else {
					g_string_append_c(shown, *p);
				}
			}
			valid = g_utf8_make_valid(shown->str, -1);
			line = g_strdup_printf("%s  %s%s", signal > -60 ? "●●●" : signal > -75 ? "●●○" : "●○○",
					       valid, strcmp(f[1], "open") ? "" : "  (no password)");
			w = label(line, NULL);
			gtk_label_set_line_wrap(GTK_LABEL(w), FALSE);
			g_object_set(w, "margin", 10, NULL);
			gtk_container_add(GTK_CONTAINER(row), w);
			g_object_set_data_full(G_OBJECT(row), "name", g_strdup(f[2]), g_free);
			g_object_set_data_full(G_OBJECT(row), "kind", g_strdup(f[1]), g_free);
			g_object_set_data_full(G_OBJECT(row), "shown", valid, g_free);
			gtk_container_add(GTK_CONTAINER(wifi_list), row);
			g_string_free(shown, TRUE);
			g_free(line);
			found++;
		}
		g_strfreev(f);
	}
	g_strfreev(lines);
	gtk_widget_show_all(wifi_list);
	gtk_widget_set_sensitive(wifi_button, TRUE);
	gtk_button_set_label(GTK_BUTTON(wifi_button), "Search again");
	if (!ok)
		set_text(wifi_text, text);
	else if (!found)
		g_timeout_add_seconds(2, wifi_scan_again, NULL);
}

static void wifi_scan(void)
{
	gtk_widget_set_sensitive(wifi_button, FALSE);
	gtk_button_set_label(GTK_BUTTON(wifi_button), "Searching...");
	ask(g_strdup("wifi-scan\n"), wifi_scan_answer);
}

static void wifi_page(void)
{
	GtkWidget *box = page("wifi", "Wi-Fi"), *scroll = gtk_scrolled_window_new(NULL, NULL);

	wifi_text = label("...", "status");
	add(box, wifi_text);
	wifi_list = gtk_list_box_new();
	gtk_list_box_set_selection_mode(GTK_LIST_BOX(wifi_list), GTK_SELECTION_NONE);
	g_signal_connect(wifi_list, "row-activated", G_CALLBACK(wifi_chosen), NULL);
	gtk_container_add(GTK_CONTAINER(scroll), wifi_list);
	gtk_scrolled_window_set_overlay_scrolling(GTK_SCROLLED_WINDOW(scroll), FALSE);
	gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);
	wifi_button = button("Search again", G_CALLBACK(wifi_scan), NULL);
	add(box, wifi_button);
}

/* ---- sound ---- */

static void run(const char *const *argv)
{
	g_spawn_async(NULL, (char **)argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL);
}

static void test_tone(void)
{
	run((const char *const[]){"kids-sound", "test", NULL});
}

static gboolean volume_set(gpointer range)
{
	char value[8];

	g_snprintf(value, sizeof(value), "%d", (int)gtk_range_get_value(GTK_RANGE(range)));
	run((const char *const[]){"kids-sound", "volume", value, NULL});
	g_object_set_data(G_OBJECT(range), "timer", NULL);
	return G_SOURCE_REMOVE;
}

/* Once after the last movement, not for every step */
static void volume_moved(GtkRange *range)
{
	guint timer = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(range), "timer"));

	if (timer)
		g_source_remove(timer);
	timer = g_timeout_add(150, volume_set, range);
	g_object_set_data(G_OBJECT(range), "timer", GUINT_TO_POINTER(timer));
}

static void sound_page(void)
{
	GtkWidget *box = page("sound", "Sound");
	GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 5);
	char *out = NULL;

	if (g_spawn_command_line_sync("kids-sound volume", &out, NULL, NULL, NULL))
		gtk_range_set_value(GTK_RANGE(scale), atoi(out));
	g_free(out);
	g_signal_connect(scale, "value-changed", G_CALLBACK(volume_moved), NULL);
	add(box, label("Volume of all games and videos", NULL));
	add(box, scale);
	add(box, button("Play a sound", G_CALLBACK(test_tone), NULL));
}

/* ---- keyboard ---- */

static const char *const layouts[][2] = {
	{"de", "Deutsch"}, {"at", "Österreich"}, {"ch", "Schweiz"}, {"us", "English (US)"}, {"gb", "English (UK)"},
	{"fr", "Français"}, {"it", "Italiano"}, {"es", "Español"}, {"pl", "Polski"}, {"tr", "Türkçe"},
	{"nl", "Nederlands"}, {"dk", "Dansk"}, {"se", "Svenska"}, {"no", "Norsk"}, {"cz", "Čeština"},
	{"pt", "Português"},
};

static void key_answer(gboolean ok, char *text)
{
	(void)ok;
	set_text(key_text, text);
}

static void key_chosen(GtkWidget *w, gpointer layout)
{
	(void)w;
	ask(g_strdup_printf("keyboard\n%s\n", (const char *)layout), key_answer);
}

static void keyboard_page(void)
{
	GtkWidget *box = page("keyboard", "Keyboard"), *grid = gtk_grid_new();
	guint i;

	key_text = label("Choose the language of your keyboard.", "status");
	add(box, key_text);
	gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
	gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
	gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
	for (i = 0; i < G_N_ELEMENTS(layouts); i++)
		gtk_grid_attach(GTK_GRID(grid), button(layouts[i][1], G_CALLBACK(key_chosen), (gpointer)layouts[i][0]),
				i % 4, i / 4, 1, 1);
	add(box, grid);
}

/* ---- screen ---- */

static GtkWidget *screen_list;
static void screen_fill(void);

static void screen_run(const char *action, const char *size)
{
	const char *argv[] = {"kids-screen", action, size, NULL};

	g_spawn_sync(NULL, (char **)argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL, NULL, NULL);
}

static gboolean screen_too_late(gpointer dialog)
{
	int left = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(dialog), "left")) - 1;
	char *text = g_strdup_printf("Keep this size? Back to the old one in %d seconds.", left);

	gtk_message_dialog_set_markup(GTK_MESSAGE_DIALOG(dialog), text);
	g_free(text);
	g_object_set_data(G_OBJECT(dialog), "left", GINT_TO_POINTER(left));
	if (left == 0)
		gtk_dialog_response(GTK_DIALOG(dialog), GTK_RESPONSE_NO);
	return G_SOURCE_CONTINUE;
}

/* Without an answer the old size comes back: maybe nothing can be seen any more */
static void screen_chosen(GtkListBox *list, GtkListBoxRow *row, gpointer data)
{
	char *old = g_strdup(g_object_get_data(G_OBJECT(list), "now"));
	GtkWidget *dialog;
	guint timer;

	(void)data;
	screen_run("set", g_object_get_data(G_OBJECT(row), "size"));
	dialog = gtk_message_dialog_new(GTK_WINDOW(window), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
					GTK_BUTTONS_YES_NO, "Keep this size? Back to the old one in 15 seconds.");
	gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_NO);
	gtk_widget_grab_focus(gtk_dialog_get_widget_for_response(GTK_DIALOG(dialog), GTK_RESPONSE_NO));
	g_object_set_data(G_OBJECT(dialog), "left", GINT_TO_POINTER(15));
	timer = g_timeout_add_seconds(1, screen_too_late, dialog);
	if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_YES)
		screen_run("save", NULL);
	else if (old)
		screen_run("set", old);
	g_source_remove(timer);
	gtk_widget_destroy(dialog);
	g_free(old);
	screen_fill();
}

static void screen_fill(void)
{
	char *out = NULL, **lines;
	int i;

	gtk_container_foreach(GTK_CONTAINER(screen_list), (GtkCallback)gtk_widget_destroy, NULL);
	g_spawn_command_line_sync("kids-screen list", &out, NULL, NULL, NULL);
	lines = g_strsplit(out ? out : "", "\n", -1);
	for (i = 0; lines[i] && *lines[i]; i++) {
		char *marks = strchr(lines[i], ' '), *text;
		GtkWidget *w, *row = gtk_list_box_row_new();

		if (marks)
			*marks++ = 0;
		if (marks && strchr(marks, '*'))
			g_object_set_data_full(G_OBJECT(screen_list), "now", g_strdup(lines[i]), g_free);
		text = g_strdup_printf("%s  %s%s", marks && strchr(marks, '*') ? "●" : "○", lines[i],
				       marks && strchr(marks, '+') ? "  (sharpest)" : "");
		w = label(text, NULL);
		g_object_set(w, "margin", 10, NULL);
		gtk_container_add(GTK_CONTAINER(row), w);
		g_object_set_data_full(G_OBJECT(row), "size", g_strdup(lines[i]), g_free);
		gtk_container_add(GTK_CONTAINER(screen_list), row);
		g_free(text);
	}
	g_strfreev(lines);
	g_free(out);
	gtk_widget_show_all(screen_list);
}

static void screen_page(void)
{
	GtkWidget *box = page("screen", "Screen"), *scroll = gtk_scrolled_window_new(NULL, NULL);

	add(box, label("A smaller size has larger letters and is faster on an old PC.", NULL));
	screen_list = gtk_list_box_new();
	gtk_list_box_set_selection_mode(GTK_LIST_BOX(screen_list), GTK_SELECTION_NONE);
	g_signal_connect(screen_list, "row-activated", G_CALLBACK(screen_chosen), NULL);
	gtk_container_add(GTK_CONTAINER(scroll), screen_list);
	gtk_scrolled_window_set_overlay_scrolling(GTK_SCROLLED_WINDOW(scroll), FALSE);
	gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);
	screen_fill();
}

/* ---- help ---- */

static void help_answer(gboolean ok, char *text)
{
	if (!ok || *text)
		set_text(help_text, text);
}

static void help_report(void)
{
	gtk_label_set_text(GTK_LABEL(help_text), "Please wait...");
	ask(g_strdup("report\n"), help_answer);
}

static void help_console(void)
{
	static const char user[] = "localuser", root[] = "root";
	XServerInterpretedAddress who = {sizeof(user) - 1, sizeof(root) - 1, (char *)user, (char *)root};
	XHostAddress host = {FamilyServerInterpreted, 0, (char *)&who};
	Display *dpy = GDK_DISPLAY_XDISPLAY(gdk_display_get_default());

	/* The console runs as root, and the X server only lets its own user in */
	XAddHost(dpy, &host);
	XSync(dpy, False);
	ask(g_strdup("console\n"), help_answer);
}

static void help_page(void)
{
	GtkWidget *box = page("help", "Help");

	help_text = label("", "status");
	add(box, label("If something does not work, save a report on the USB stick. Any PC can read it. It has the "
		       "names of the Wi-Fi networks nearby, but no passwords.", NULL));
	add(box, button("Save a report", G_CALLBACK(help_report), NULL));
	add(box, help_text);
	add(box, label("The console can change and delete everything, also on the disk of this PC. "
		       "Leave it with: exit", NULL));
	add(box, button("Open the console", G_CALLBACK(help_console), NULL));
}

/* ---- time ---- */

static GtkWidget *time_text;

static void time_run(const char *action, const char *minutes)
{
	const char *set[] = {"kids-time", action, minutes, NULL};
	char *daily = NULL, *max = NULL, *left = NULL, *text;

	g_spawn_sync(NULL, (char **)set, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL, NULL, NULL);
	g_spawn_command_line_sync("kids-time daily", &daily, NULL, NULL, NULL);
	g_spawn_command_line_sync("kids-time max", &max, NULL, NULL, NULL);
	g_spawn_command_line_sync("kids-time left", &left, NULL, NULL, NULL);
	if (!daily || !max || !left)
		text = g_strdup("This does not work right now.");
	else if (g_str_has_prefix(left, "no limit"))
		text = g_strdup("No limit.");
	else if (!atoi(max))
		text = g_strdup_printf("%d minutes a day, no maximum. Left now: %d minutes.", atoi(daily),
				       (atoi(left) + 59) / 60);
	else if (!atoi(daily))
		text = g_strdup_printf("At most %d minutes a day. Left now: %d minutes.", atoi(max),
				       (atoi(left) + 59) / 60);
	else
		text = g_strdup_printf("%d minutes a day, at most %d with bones and games. Left now: %d minutes.", atoi(daily),
				       atoi(max), (atoi(left) + 59) / 60);
	set_text(time_text, text);
	g_free(text);
	g_free(daily);
	g_free(max);
	g_free(left);
}

static void time_daily(GtkWidget *w, gpointer minutes)
{
	(void)w;
	time_run("daily", minutes);
}

static void time_max(GtkWidget *w, gpointer minutes)
{
	(void)w;
	time_run("max", minutes);
}

static void time_give(void)
{
	time_run("give", "10");
}

static void time_page(void)
{
	static const char *const choices[][2] = {
		{"0", "No limit"}, {"15", "15 minutes"}, {"30", "30 minutes"}, {"45", "45 minutes"},
		{"60", "1 hour"}, {"90", "1½ hours"}, {"120", "2 hours"},
	};
	/* One row, so that the page fits on a screen with 800x600 */
	static const char *const most[][2] = {
		{"0", "No limit"}, {"30", "30"}, {"45", "45"}, {"60", "60"}, {"90", "90"}, {"120", "120"},
	};
	GtkWidget *box = page("time", "Time"), *grid = gtk_grid_new(), *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	guint i;

	add(box, label("Time for Videos and Internet on each day. Each bone in Preschool gives one more minute. "
		       "The games only count for the maximum.", NULL));
	time_text = label("", "status");
	add(box, time_text);
	gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
	gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
	gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
	for (i = 0; i < G_N_ELEMENTS(choices); i++)
		gtk_grid_attach(GTK_GRID(grid), button(choices[i][1], G_CALLBACK(time_daily), (gpointer)choices[i][0]),
				i % 4, i / 4, 1, 1);
	add(box, grid);
	add(box, label("Maximum minutes for one day, for everything together:", NULL));
	for (i = 0; i < G_N_ELEMENTS(most); i++)
		gtk_box_pack_start(GTK_BOX(row), button(most[i][1], G_CALLBACK(time_max), (gpointer)most[i][0]),
				   TRUE, TRUE, 0);
	add(box, row);
	add(box, button("10 minutes more now", G_CALLBACK(time_give), NULL));
	time_run("left", NULL);
}

/* ---- the sum at the start ---- */

static void open_settings(void)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), *line = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	GtkWidget *side = gtk_stack_sidebar_new(), *old = gtk_bin_get_child(GTK_BIN(window));

	stack = gtk_stack_new();
	wifi_page();
	sound_page();
	keyboard_page();
	screen_page();
	help_page();
	time_page();
	gtk_stack_sidebar_set_stack(GTK_STACK_SIDEBAR(side), GTK_STACK(stack));
	gtk_box_pack_start(GTK_BOX(line), side, FALSE, FALSE, 0);
	gtk_box_pack_start(GTK_BOX(line), stack, TRUE, TRUE, 0);
	gtk_box_pack_start(GTK_BOX(box), line, TRUE, TRUE, 0);
	line = button("Back to the games", G_CALLBACK(gtk_main_quit), NULL);
	g_object_set(line, "margin", 14, NULL);
	add(box, line);
	gtk_container_remove(GTK_CONTAINER(window), old);
	gtk_container_add(GTK_CONTAINER(window), box);
	gtk_widget_show_all(window);
	wifi_scan();
	wifi_status(NULL);
	g_timeout_add_seconds(3, wifi_status, NULL);
}

static void digit(GtkWidget *w, gpointer data)
{
	size_t n = strlen(typed);
	char *text;

	(void)w;
	typed[n] = '0' + GPOINTER_TO_INT(data);
	typed[n + 1] = 0;
	text = g_strdup_printf("%s", typed);
	gtk_label_set_text(GTK_LABEL(sum_text), text);
	g_free(text);
	if (n + 1 < 2)
		return;
	/* All results have two digits. A wrong one goes back to the games. */
	if (atoi(typed) == sum)
		open_settings();
	else
		gtk_main_quit();
}

static gboolean digit_key(GtkWidget *w, GdkEventKey *e)
{
	guint32 c = gdk_keyval_to_unicode(e->keyval);

	if (stack || c < '0' || c > '9')
		return FALSE;
	digit(w, GINT_TO_POINTER(c - '0'));
	return TRUE;
}

static void open_sum(void)
{
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 20), *grid = gtk_grid_new(), *w;
	int a = g_random_int_range(3, 10), b = g_random_int_range(4, 10), i;
	char *text = g_strdup_printf("%d × %d = ?", a, b);

	sum = a * b;
	g_message("%s", text);	/* for the test */
	gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
	w = label(text, "sum");
	gtk_label_set_xalign(GTK_LABEL(w), 0.5);
	add(box, w);
	sum_text = label(" ", "sum");
	gtk_label_set_xalign(GTK_LABEL(sum_text), 0.5);
	add(box, sum_text);
	gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
	for (i = 1; i <= 10; i++) {
		char name[2] = {'0' + i % 10, 0};

		w = button(name, G_CALLBACK(digit), GINT_TO_POINTER(i % 10));
		gtk_widget_set_size_request(w, 90, 70);
		gtk_grid_attach(GTK_GRID(grid), w, i == 10 ? 1 : (i - 1) % 3, (i - 1) / 3, 1, 1);
	}
	add(box, grid);
	add(box, button("Back to the games", G_CALLBACK(gtk_main_quit), NULL));
	gtk_container_add(GTK_CONTAINER(window), box);
	g_free(text);
}

int main(int argc, char **argv)
{
	static const char css[] =
		"* { font-size: 18px; }"
		".title { font-size: 28px; font-weight: bold; }"
		".status { font-weight: bold; color: #1a5fb4; }"
		".sum { font-size: 48px; font-weight: bold; }"
		"button { padding: 8px 16px; }";
	GtkCssProvider *style = gtk_css_provider_new();

	gtk_init(&argc, &argv);
	gtk_css_provider_load_from_data(style, css, -1, NULL);
	gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(style),
						  GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
	gtk_window_set_title(GTK_WINDOW(window), "Settings");
	gtk_window_set_default_size(GTK_WINDOW(window), 800, 600);
	g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
	g_signal_connect(window, "key-press-event", G_CALLBACK(digit_key), NULL);
	open_sum();
	gtk_widget_show_all(window);
	gtk_main();
	return 0;
}
