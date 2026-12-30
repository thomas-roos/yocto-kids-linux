/* SPDX-License-Identifier: MIT */
/*
 * libimagequant is written in Rust, which has no port to WebAssembly on Linux. Tux Paint
 * needs it to save an animation as a GIF file: that fails here.
 */
#define LIQ_VERSION 0
typedef struct { unsigned char r, g, b, a; } liq_color;
typedef struct { unsigned int count; liq_color entries[256]; } liq_palette;
typedef void liq_attr, liq_image, liq_result;
#define liq_attr_create() NULL
#define liq_image_create_rgba(attr, pixels, w, h, gamma) ((void)(attr), NULL)
#define liq_set_max_colors(attr, n) ((void)(attr))
#define liq_quantize_image(attr, image) ((void)(attr), (void)(image), NULL)
#define liq_set_dithering_level(result, level) ((void)(result))
#define liq_write_remapped_image(result, image, pixels, size) ((void)(result))
#define liq_get_palette(result) ((void)(result), (const liq_palette *)NULL)
#define liq_result_destroy(result) ((void)(result))
#define liq_image_destroy(image) ((void)(image))
#define liq_attr_destroy(attr) ((void)(attr))
