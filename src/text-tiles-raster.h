/*
Constellations - Text Tiles glyph rasterizer
Copyright (C) 2026 Eion Dailey <Eiondailey@live.com>

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How far, in canvas px, the distance fields reach either side of an edge.
 * Half the widest outline plus a pixel for its anti-aliasing must fit. */
#define CTT_SDF_SPREAD 12.0f

#if defined(_WIN32)
#define CTT_DEFAULT_FACE "Arial"
#elif defined(__APPLE__)
#define CTT_DEFAULT_FACE "Helvetica"
#else
#define CTT_DEFAULT_FACE "Sans Serif"
#endif

/* Lays out and rasterizes one line of text with Qt, which finds the font the
 * OBS font picker names on every platform and shapes the text (kerning,
 * complex scripts, fallback fonts for missing characters). The result is a
 * signed distance field (see ctt_sdf_build) of the line.
 *
 * Safe to call from any thread once the application exists: it only paints
 * into an image. */

struct ctt_font {
	const char *face;     /* family, as the OBS font picker saves it */
	const char *style;    /* style name ("Black", "Bold Italic"), may be empty */
	int size;             /* px */
	uint32_t flags;       /* OBS_FONT_* */
	float letter_spacing; /* px added after each character */
};

/* Layout box: x from 0 to box_w along the baseline's advance, y from 0 (the
 * font's ascent above the baseline) to box_h (its descent below). The field
 * covers tex_x..tex_x + tex_wpx by tex_y..tex_y + tex_hpx of that box, in
 * canvas px, at tex_w x tex_h texels; it reaches past the box wherever the
 * ink does, plus the spread. */
struct ctt_glyphs {
	float box_w, box_h;
	float tex_x, tex_y, tex_wpx, tex_hpx;
	uint32_t tex_w, tex_h;
	uint16_t *sdf; /* bfree() */
};

/* Rasterizes `text`, in capitals when `upper` is set (Unicode-aware). False
 * when there is nothing to draw (empty text, no application, out of memory);
 * `out` is then zeroed. */
bool ctt_raster_text(const struct ctt_font *font, const char *text, bool upper, float spread, struct ctt_glyphs *out);

void ctt_glyphs_free(struct ctt_glyphs *g);

/* A phrase and its separator as fields; either is empty when it has no ink. */
struct ctt_raster {
	struct ctt_glyphs text, sep;
};

void ctt_raster_free(void *raster);

struct cfx_loader;
struct obs_data;

/* Rasterizes the text, separator and font in `settings` into slot 0 of
 * `loader` (see common.h), unless they are what `*key` remembers from the
 * last request: every settings change comes through here, and only a change
 * to the text or font is worth the work. */
void ctt_raster_request(struct cfx_loader *loader, char **key, struct obs_data *settings, bool sync);

#ifdef __cplusplus
}
#endif
