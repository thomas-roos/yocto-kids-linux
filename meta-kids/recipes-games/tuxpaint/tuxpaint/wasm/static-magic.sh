#!/bin/sh
# SPDX-License-Identifier: MIT
# The magic tools are plugins, and WebAssembly programs have no dlopen(): link them in.
# Adds a table of its functions to each tool, and writes src/static-magic.c with all tables.
# Run in the source folder. The tables are written in the file of the tool, where the
# prototypes are known: a wrong one is a trap in WebAssembly.
functions="get_tool_count get_group get_order get_name get_icon get_description requires_colors
	accepted_sizes default_size modes set_color set_size init api_version shutdown click drag
	release switchin switchout"
out=src/static-magic.c
{
	echo '#include <string.h>'
	echo '#include "static-magic.h"'
} > $out
tables=
for file in magic/src/*.c; do
	tool=$(basename "$file" .c)
	{
		echo '#include "static-magic.h"'
		# Tux Paint calls some functions with more arguments than they have. A CPU ignores
		# that, WebAssembly does not: these get one in between
		for f in $functions; do
			case "$tool $f" in
			"fretwork switch"* | "string switch"*) ;;
			*" switchin" | *" switchout")
				echo "static void static_$f(magic_api *a, int b, int c, SDL_Surface *d, SDL_Surface *e)"
				echo "{ (void)e; ${tool}_$f(a, b, c, d); }"
				echo "#define ${tool}_$f static_$f" ;;
			"snow get_description")
				echo "static char *static_$f(magic_api *a, int b, int c) { (void)c; return ${tool}_$f(a, b); }"
				echo "#define ${tool}_$f static_$f" ;;
			"mirror_f release")
				echo "static void static_$f(magic_api *a, int b, SDL_Surface *c, SDL_Surface *d, int x, int y, SDL_Rect *r)"
				echo "{ ${tool}_$f(a, b, c, d, x, y, x, y, r); }"
				echo "#define ${tool}_$f static_$f" ;;
			esac
			# Another type is an error here, not a trap later
			echo "static type_$f *const typed_$f __attribute__((unused)) = ${tool}_$f;"
		done
		echo "const struct static_magic ${tool}_static[] = {"
		for f in $functions; do echo "	{\"${tool}_$f\", (void *)${tool}_$f},"; done
		echo '	{0, 0}'
		echo '};'
	} >> "$file"
	echo "extern const struct static_magic ${tool}_static[];" >> $out
	tables="$tables ${tool}_static,"
done
cat >> $out <<EOF
static const struct static_magic *const tables[] = {$tables};

/* PATH/NAME.so: the table of NAME */
void *static_magic_open(const char *path)
{
	const char *name = strrchr(path, '/');
	size_t i, n;

	name = name ? name + 1 : path;
	n = strcspn(name, ".");
	for (i = 0; i < sizeof(tables) / sizeof(tables[0]); i++)
		if (!strncmp(tables[i][0].name, name, n) && !strcmp(tables[i][0].name + n, "_get_tool_count"))
			return (void *)tables[i];
	return NULL;
}

void *static_magic_function(void *handle, const char *name)
{
	const struct static_magic *f;

	for (f = handle; f->name; f++)
		if (!strcmp(f->name, name))
			return f->function;
	return NULL;
}
EOF
