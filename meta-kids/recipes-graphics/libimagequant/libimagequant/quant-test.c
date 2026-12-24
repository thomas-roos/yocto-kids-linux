/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include "libimagequant.h"

#define SIZE 64

static int failed;

static void check(const char *name, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
	failed |= !ok;
}

int main(void)
{
	static unsigned char rgba[SIZE * SIZE * 4], out[SIZE * SIZE];
	liq_attr *attr = liq_attr_create();
	liq_result *res = NULL;
	const liq_palette *pal;
	liq_image *img;
	int i, worst = 0;

	for (i = 0; i < SIZE * SIZE; i++) {
		rgba[i * 4] = (i % SIZE) * 4;
		rgba[i * 4 + 1] = (i / SIZE) * 4;
		rgba[i * 4 + 3] = 255;
	}
	liq_set_max_colors(attr, 64);
	img = liq_image_create_rgba(attr, rgba, SIZE, SIZE, 0);
	check("liq_image_quantize", liq_image_quantize(img, attr, &res) == LIQ_OK);
	if (!res)
		return 1;
	liq_set_dithering_level(res, 0);
	check("liq_write_remapped_image", liq_write_remapped_image(res, img, out, sizeof(out)) == LIQ_OK);
	pal = liq_get_palette(res);
	check("palette size", pal->count > 16 && pal->count <= 64);
	for (i = 0; i < SIZE * SIZE; i++) {
		int d = abs(pal->entries[out[i]].r - rgba[i * 4]) + abs(pal->entries[out[i]].g - rgba[i * 4 + 1]);

		worst = d > worst ? d : worst;
	}
	check("colours are close to the original", worst < 96);
	return failed;
}
