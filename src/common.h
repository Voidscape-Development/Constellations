/*
Constellations - Shared helpers
Copyright (C) 2026 Eion Dailey <Eiondailey@live.com>

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#pragma once

#include <obs-module.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Effects ------------------------------------------------------------------
 *
 * libobs caches effects by file path, so every instance of a source shares
 * one gs_effect_t; its parameter handles are looked up once here instead of
 * by name on every draw. Callers list the uniform names they use; a name the
 * effect lacks (installed data files older than the binary) is logged once
 * and its handle stays NULL, which the setters below skip. */

struct cfx_effect {
	gs_effect_t *effect;
	gs_eparam_t **params;
	size_t count;
};

/* Compiles data/effects/<file>, logging why if it cannot. Enters graphics itself. */
gs_effect_t *cfx_effect_open(const char *file);
/* Opens data/effects/<file> and resolves `names`. */
bool cfx_effect_load(struct cfx_effect *fx, const char *file, const char *const *names, size_t count);
void cfx_effect_free(struct cfx_effect *fx);

static inline void cfx_set_float(const struct cfx_effect *fx, size_t i, float v)
{
	if (fx->params[i])
		gs_effect_set_float(fx->params[i], v);
}

static inline void cfx_set_vec2(const struct cfx_effect *fx, size_t i, float x, float y)
{
	if (fx->params[i]) {
		struct vec2 v = {{{x, y}}};
		gs_effect_set_vec2(fx->params[i], &v);
	}
}

static inline void cfx_set_vec4(const struct cfx_effect *fx, size_t i, const struct vec4 *v)
{
	if (fx->params[i])
		gs_effect_set_vec4(fx->params[i], v);
}

static inline void cfx_set_vec4f(const struct cfx_effect *fx, size_t i, float x, float y, float z, float w)
{
	struct vec4 v;
	vec4_set(&v, x, y, z, w);
	cfx_set_vec4(fx, i, &v);
}

/* Background work ------------------------------------------------------------
 *
 * Decoding an image or rasterizing text takes long enough to drop frames, and
 * settings changes reach a video source on the graphics thread, so that work
 * runs on one module-wide worker thread. A loader has a number of slots; each
 * holds the result of its latest request until the graphics thread takes it,
 * and a request overtaken by a newer one for the same slot is skipped or
 * thrown away. */

struct cfx_loader;
typedef void *(*cfx_build_t)(void *arg);
typedef void (*cfx_free_t)(void *ptr);

void cfx_loader_init(void);
void cfx_loader_shutdown(void);

struct cfx_loader *cfx_loader_create(size_t slots, cfx_free_t free_result);
/* Waits for any work still running for this loader, then frees what is left. */
void cfx_loader_destroy(struct cfx_loader *l);
/* Runs build(arg) on the worker, or here and now when `sync` is set (inside
 * create, so a source never first appears without its artwork). `arg` is
 * released with free_arg either way. */
void cfx_loader_request(struct cfx_loader *l, size_t slot, cfx_build_t build, cfx_free_t free_arg, void *arg,
			bool sync);
/* Drops the slot's result and whatever is still being built for it. */
void cfx_loader_cancel(struct cfx_loader *l, size_t slot);
/* The slot's finished result, now the caller's to free, or NULL. */
void *cfx_loader_take(struct cfx_loader *l, size_t slot);

/* Drawing ------------------------------------------------------------------
 *
 * Everything the plugin draws is linear-light, premultiplied color. Begin
 * switches the framebuffer to sRGB encoding (a no-op on float targets) and
 * the blend to premultiplied over, the same convention OBS's own sources use,
 * so alpha stays correct inside texrenders and colors match OBS's linear
 * compositing. End restores the caller's state. */

struct cfx_draw_state {
	bool prev_srgb;
};

void cfx_draw_begin(struct cfx_draw_state *st);
void cfx_draw_end(const struct cfx_draw_state *st);

/* A color picker value as linear-light RGB with its alpha (not premultiplied). */
void cfx_color_linear(struct vec4 *out, uint32_t rgba);

/* Filters ------------------------------------------------------------------
 *
 * Overlay filters keep the target's color space (SDR, 16-bit SDR or HDR
 * extended) instead of letting OBS tonemap HDR sources to SDR around them.
 * The plugin only ever draws linear values, which are valid in all three. */

enum gs_color_space cfx_filter_color_space(obs_source_t *filter);
bool cfx_filter_begin(obs_source_t *filter, enum obs_allow_direct_render allow_direct);

/* Child sources -------------------------------------------------------------
 *
 * Another source drawn into a texture each frame, for a tile or a transition
 * to show. It is named by UUID and looked up again every sync until it exists
 * (a scene collection may load it later), and holds showing/active refs on it
 * while asked to, so media plays and browser sources render. Sync and render
 * run on the graphics thread. */

struct cfx_child {
	char uuid[64];
	obs_weak_source_t *source;
	gs_texrender_t *texrender;
	bool shown, active, rendering;
};

/* Points the child at `uuid` (empty for none), refusing a source that is or
 * contains `owner`, and takes or drops its refs to match `show` and `active`. */
void cfx_child_sync(struct cfx_child *c, obs_source_t *owner, const char *uuid, bool show, bool active);
/* The source's frame as nonlinear premultiplied RGBA at its own size, or NULL. */
gs_texture_t *cfx_child_render(struct cfx_child *c);
/* x and y scale about the centre that makes a texture cover a w x h canvas
 * without distortion, cropping whichever side overhangs. */
void cfx_cover_scale(gs_texture_t *tex, float w, float h, float scale[2]);
void cfx_child_free(struct cfx_child *c);

/* Properties ---------------------------------------------------------------*/

/* Sets visibility and reports whether it changed. Modified callbacks return
 * the accumulated result, so OBS only rebuilds the dialog when something
 * actually appeared or disappeared. */
bool cfx_set_visible(obs_properties_t *props, const char *name, bool visible);

/* Fills a string list with every video source except `exclude_a` and
 * `exclude_b` (either may be NULL), sorted by name. Values are UUIDs, so a
 * renamed source stays linked. */
void cfx_fill_source_list(obs_property_t *list, obs_source_t *exclude_a, obs_source_t *exclude_b);

/* True when `ancestor` is `source` or somewhere in its tree, i.e. using
 * `source` inside `ancestor` would make it draw itself. */
bool cfx_source_contains(obs_source_t *source, obs_source_t *ancestor);
