/*
Constellations - Shape Fill source and filter, Tile Dissolve filter
Copyright (C) 2026 Eion Dailey <Eiondailey@live.com>

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

/* The tiling transition's lattice on a Progress setting instead of a scene
 * switch. Shape Fill grows tiles in, as color or as windows onto the filtered
 * source; Tile Dissolve shrinks the source away tile by tile. Both order their
 * tiles by a forming shape around a center point, see tiles-math.h. */

#include <obs-module.h>
#include <stdio.h>
#include <util/threading.h>
#include <math.h>

#include "common.h"
#include "tiles-math.h"

enum cfill_kind { CFILL_SOURCE, CFILL_FILTER, CFILL_DISSOLVE };

/* Saved in settings, so the numbering is fixed. */
enum cfill_form {
	CFILL_FORM_RECT,
	CFILL_FORM_CIRCLE,
	CFILL_FORM_DIAMOND,
	CFILL_FORM_POLYGON,
	CFILL_FORM_STAR,
	CFILL_FORM_ANGLE,
	CFILL_FORM_MIRROR,
	CFILL_FORM_RANDOM,
};

/* The effect's `content`. */
enum { CFILL_COLOR_OVER, CFILL_CROP, CFILL_SCALE, CFILL_COLOR_ONLY };

struct cfill_type {
	enum cfill_kind kind;
	const char *name;
};

enum {
	P_CANVAS,
	P_CONTENT,
	P_FILL_TEX,
	P_FILL_SCALE,
	P_ORIGIN,
	P_GRID_ROT,
	P_DIR_VEC,
	P_DIR_RANGE,
	P_FORM,
	P_COLOR_A,
	P_COLOR_B,
	P_PROGRESS,
	P_TILE_PX,
	P_EDGE,
	P_TILE_DUR,
	P_BAND,
	P_RANDOMNESS,
	P_VARIATION,
	P_GROUT,
	P_GROUT_COLOR,
	P_EASING,
	P_MODE,
	P_SHAPE,
	P_DIRECTION,
	P_INVERT,
	P_REVERSE_EXIT,
	P_COUNT,
};

static const char *const param_names[] = {
	"canvas",    "content", "fill_tex",   "fill_scale", "origin_px",    "grid_rot",    "dir_vec",
	"dir_range", "form",    "color_a",    "color_b",    "progress",     "tile_px",     "edge",
	"tile_dur",  "band",    "randomness", "variation",  "grout",        "grout_color", "easing",
	"mode",      "shape",   "direction",  "invert",     "reverse_exit",
};
_Static_assert(OBS_COUNTOF(param_names) == P_COUNT, "param_names must list every P_ uniform");

static const char *const shape_labels[TILES_SHAPE_COUNT] = {
	"Tiles.Shape.Square",  "Tiles.Shape.Circle",  "Tiles.Shape.Hexagon", "Tiles.Shape.Triangle",
	"Tiles.Shape.Diamond", "Tiles.Shape.Brick",   "Tiles.Shape.Octagon", "Tiles.Shape.Cairo",
	"Tiles.Shape.Mosaic",  "Tiles.Shape.Shatter",
};

static const char *const form_labels[] = {
	"Rectangle", "Circle", "Diamond", "Polygon", "Star", "Angle", "Mirror", "Random",
};

struct cfill_config {
	int shape, form, easing, content, sides;
	bool outside_in, stretch;
	float tile_px, grid_rot, angle, inner, origin_x, origin_y, progress, tile_dur, randomness, variation, grout_px;
	uint32_t width, height, color_a, color_b, grout_color;
	char tile_source[64]; /* UUID, empty for plain color tiles */
};

struct cfill {
	obs_source_t *self;
	enum cfill_kind kind;
	struct cfx_effect fx;
	pthread_mutex_t mutex;
	struct cfill_config cfg;
	struct cfx_child child; /* the Tile Source */
};

static const char *cfill_get_name(void *type_data)
{
	return obs_module_text(((const struct cfill_type *)type_data)->name);
}

static void cfill_update(void *data, obs_data_t *settings)
{
	struct cfill *s = data;
	const float rad = (float)(M_PI / 180.0);
	struct cfill_config c = {
		.shape = (int)obs_data_get_int(settings, "shape"),
		.form = (int)obs_data_get_int(settings, "form"),
		.easing = (int)obs_data_get_int(settings, "easing"),
		.content = s->kind == CFILL_SOURCE ? CFILL_COLOR_ONLY : (int)obs_data_get_int(settings, "content"),
		.sides = (int)obs_data_get_int(settings, "sides"),
		.outside_in = obs_data_get_int(settings, "direction") == TILES_DIR_OUTSIDE_IN,
		.stretch = obs_data_get_bool(settings, "stretch"),
		.tile_px = fmaxf((float)obs_data_get_double(settings, "tile_size"), 4.0f),
		.grid_rot = (float)obs_data_get_double(settings, "grid_rotation") * rad,
		.angle = (float)obs_data_get_double(settings, "angle") * rad,
		.inner = (float)obs_data_get_double(settings, "inner") / 100.0f,
		.origin_x = (float)obs_data_get_double(settings, "origin_x") / 100.0f,
		.origin_y = (float)obs_data_get_double(settings, "origin_y") / 100.0f,
		.progress = (float)obs_data_get_double(settings, "progress") / 100.0f,
		.tile_dur = fmaxf((float)obs_data_get_double(settings, "tile_duration") / 100.0f, 0.01f),
		.randomness = (float)obs_data_get_double(settings, "randomness") / 100.0f,
		.variation = (float)obs_data_get_double(settings, "variation") / 100.0f,
		.grout_px = (float)obs_data_get_double(settings, "grout"),
		.grout_color = (uint32_t)obs_data_get_int(settings, "grout_color"),
		.width = (uint32_t)obs_data_get_int(settings, "width"),
		.height = (uint32_t)obs_data_get_int(settings, "height"),
		.color_a = (uint32_t)obs_data_get_int(settings, "color"),
		.color_b = (uint32_t)obs_data_get_int(settings, "color_end"),
	};
	if (c.content == CFILL_COLOR_OVER || c.content == CFILL_COLOR_ONLY)
		snprintf(c.tile_source, sizeof(c.tile_source), "%s", obs_data_get_string(settings, "tile_source"));
	pthread_mutex_lock(&s->mutex);
	s->cfg = c;
	pthread_mutex_unlock(&s->mutex);
}

static void *cfill_create(obs_data_t *settings, obs_source_t *source)
{
	struct cfill *s = bzalloc(sizeof(*s));
	s->self = source;
	s->kind = ((const struct cfill_type *)obs_source_get_type_data(source))->kind;
	if (pthread_mutex_init(&s->mutex, NULL) != 0) {
		bfree(s);
		return NULL;
	}
	cfx_effect_load(&s->fx, "tile_fill.effect", param_names, P_COUNT);
	cfill_update(s, settings);
	return s;
}

static void cfill_destroy(void *data)
{
	struct cfill *s = data;
	cfx_child_free(&s->child);
	cfx_effect_free(&s->fx);
	pthread_mutex_destroy(&s->mutex);
	bfree(s);
}

static struct cfill_config cfill_snapshot(struct cfill *s)
{
	pthread_mutex_lock(&s->mutex);
	struct cfill_config c = s->cfg;
	pthread_mutex_unlock(&s->mutex);
	return c;
}

/* A filter is shown when the source it is on is. Until it is on one there is
 * nothing to check a Tile Source against for drawing itself, so it waits. */
static void cfill_tick(void *data, float seconds)
{
	UNUSED_PARAMETER(seconds);
	struct cfill *s = data;
	struct cfill_config c = cfill_snapshot(s);
	obs_source_t *owner = s->kind == CFILL_SOURCE ? s->self : obs_filter_get_parent(s->self);
	if (owner)
		cfx_child_sync(&s->child, owner, c.tile_source, obs_source_showing(owner), obs_source_active(owner));
}

static void cfill_set_int(const struct cfx_effect *fx, size_t i, int v)
{
	if (fx->params[i])
		gs_effect_set_int(fx->params[i], v);
}

static void cfill_set_color(const struct cfx_effect *fx, size_t i, uint32_t rgba)
{
	struct vec4 v;
	cfx_color_linear(&v, rgba);
	cfx_set_vec4f(fx, i, v.x * v.w, v.y * v.w, v.z * v.w, v.w);
}

static void cfill_set_uniforms(const struct cfill *s, const struct cfill_config *c, float w, float h,
			       gs_texture_t *fill)
{
	const struct cfx_effect *fx = &s->fx;
	float ox = c->origin_x * w, oy = c->origin_y * h;
	float pad = tiles_circumradius(c->shape, c->tile_px);
	float dir[2], range[2], form[4] = {1.0f, 1.0f, 0.7853982f, 1.0f};
	int direction;

	if (c->form >= CFILL_FORM_ANGLE) {
		direction = c->form == CFILL_FORM_ANGLE    ? TILES_DIR_ANGLE
			    : c->form == CFILL_FORM_RANDOM ? TILES_DIR_INSIDE_OUT
			    : c->outside_in                ? TILES_DIR_MIRRORED_IN
							   : TILES_DIR_MIRRORED_OUT;
		tiles_sweep_extent(direction, c->angle, ox, oy, w, h, pad, dir, range);
	} else {
		direction = c->form == CFILL_FORM_RECT     ? TILES_DIR_RECT
			    : c->form == CFILL_FORM_CIRCLE ? TILES_DIR_ELLIPSE
							   : TILES_DIR_STAR;
		dir[0] = cosf(c->angle);
		dir[1] = sinf(c->angle);
		/* a rectangle always follows the canvas, so it closes on all four sides at once */
		if (c->stretch || c->form == CFILL_FORM_RECT) {
			form[0] = fminf(w, h) / w;
			form[1] = fminf(w, h) / h;
		}
		/* an inner radius of 1 is clamped to the one that makes a polygon */
		tiles_star_form(c->form == CFILL_FORM_DIAMOND ? 4.0f : (float)(c->sides < 3 ? 3 : c->sides),
				c->form == CFILL_FORM_STAR ? fmaxf(c->inner, 0.05f) : 1.0f, form);

		float extent = tiles_form_extent(direction, dir, form, ox, oy, w, h, pad);
		range[0] = c->outside_in ? extent : 0.0f;
		range[1] = c->outside_in ? -extent : extent;
	}

	cfx_set_vec2(fx, P_CANVAS, w, h);
	cfx_set_float(fx, P_CONTENT, (float)c->content);
	float fill_scale[2];
	cfx_cover_scale(fill, w, h, fill_scale);
	cfx_set_vec2(fx, P_FILL_SCALE, fill_scale[0], fill_scale[1]);
	if (fx->params[P_FILL_TEX])
		gs_effect_set_texture_srgb(fx->params[P_FILL_TEX], fill);
	cfx_set_vec2(fx, P_ORIGIN, ox, oy);
	cfx_set_vec2(fx, P_GRID_ROT, cosf(c->grid_rot), sinf(c->grid_rot));
	cfx_set_vec2(fx, P_DIR_VEC, dir[0], dir[1]);
	cfx_set_vec2(fx, P_DIR_RANGE, range[0], range[1]);
	cfx_set_vec4f(fx, P_FORM, form[0], form[1], form[2], form[3]);
	cfill_set_color(fx, P_COLOR_A, c->color_a);
	cfill_set_color(fx, P_COLOR_B, c->color_b);
	cfx_set_float(fx, P_PROGRESS, c->progress);
	cfx_set_float(fx, P_TILE_PX, c->tile_px);
	cfx_set_float(fx, P_EDGE, tiles_edge_width(c->shape, c->tile_px));
	cfx_set_float(fx, P_TILE_DUR, c->tile_dur);
	cfx_set_float(fx, P_RANDOMNESS, c->form == CFILL_FORM_RANDOM ? 1.0f : c->randomness);
	cfx_set_float(fx, P_VARIATION, c->variation);
	/* the metric runs 0..1 from a tile's centre to its edge, half a tile */
	cfx_set_float(fx, P_GROUT, c->grout_px / (c->tile_px * 0.5f));
	cfill_set_color(fx, P_GROUT_COLOR, c->grout_color);
	cfill_set_int(fx, P_EASING, c->easing);
	/* keyhole grows a tile with progress, the dissolves shrink it */
	cfill_set_int(fx, P_MODE, s->kind == CFILL_DISSOLVE ? TILES_MODE_CROP_SHRINK : TILES_MODE_KEYHOLE);
	cfill_set_int(fx, P_SHAPE, c->shape);
	cfill_set_int(fx, P_DIRECTION, direction);
	/* read only by transition modes this never uses, but OpenGL logs an
	 * error for any uniform left unset */
	cfx_set_float(fx, P_BAND, 0.0f);
	for (size_t i = P_INVERT; i <= P_REVERSE_EXIT; ++i)
		if (fx->params[i])
			gs_effect_set_bool(fx->params[i], false);
}

static void cfill_source_render(void *data, gs_effect_t *effect)
{
	UNUSED_PARAMETER(effect);
	struct cfill *s = data;
	struct cfill_config c = cfill_snapshot(s);
	if (!s->fx.effect || c.width == 0 || c.height == 0 || c.progress <= 0.0f)
		return;

	cfill_set_uniforms(s, &c, (float)c.width, (float)c.height, cfx_child_render(&s->child));
	struct cfx_draw_state st;
	cfx_draw_begin(&st);
	while (gs_effect_loop(s->fx.effect, "Draw"))
		gs_draw_sprite(NULL, 0, c.width, c.height);
	cfx_draw_end(&st);
}

static void cfill_filter_render(void *data, gs_effect_t *effect)
{
	UNUSED_PARAMETER(effect);
	struct cfill *s = data;
	struct cfill_config c = cfill_snapshot(s);
	obs_source_t *target = obs_filter_get_target(s->self);
	uint32_t w = target ? obs_source_get_base_width(target) : 0;
	uint32_t h = target ? obs_source_get_base_height(target) : 0;
	/* Every tile is spent at 0 and whole at 1, which needs no shader: with
	 * no tiles, color tiles leave the source alone and source tiles show
	 * nothing of it, so it is not even rendered; whole source tiles with
	 * no grout are the source as it is. */
	float tiles = s->kind == CFILL_DISSOLVE ? 1.0f - c.progress : c.progress;
	bool untouched = c.content == CFILL_COLOR_OVER ? tiles <= 0.0f : tiles >= 1.0f && c.grout_px <= 0.0f;
	if (!s->fx.effect || w == 0 || h == 0 || untouched) {
		obs_source_skip_video_filter(s->self);
		return;
	}
	if (tiles <= 0.0f)
		return;
	gs_texture_t *fill = cfx_child_render(&s->child);
	if (!cfx_filter_begin(s->self, OBS_NO_DIRECT_RENDERING))
		return;
	cfill_set_uniforms(s, &c, (float)w, (float)h, fill);
	obs_source_process_filter_end(s->self, s->fx.effect, w, h);
}

static enum gs_color_space cfill_color_space(void *data, size_t count, const enum gs_color_space *preferred)
{
	UNUSED_PARAMETER(count);
	UNUSED_PARAMETER(preferred);
	return cfx_filter_color_space(((struct cfill *)data)->self);
}

static uint32_t cfill_width(void *data)
{
	return cfill_snapshot(data).width;
}

static uint32_t cfill_height(void *data)
{
	return cfill_snapshot(data).height;
}

static bool cfill_modified(obs_properties_t *props, obs_property_t *p, obs_data_t *settings)
{
	UNUSED_PARAMETER(p);
	int form = (int)obs_data_get_int(settings, "form");
	bool shaped = form >= CFILL_FORM_CIRCLE && form <= CFILL_FORM_STAR;
	bool colored = obs_data_get_int(settings, "content") == CFILL_COLOR_OVER;
	bool flat = colored && !*obs_data_get_string(settings, "tile_source");
	bool changed = cfx_set_visible(props, "direction", form != CFILL_FORM_ANGLE && form != CFILL_FORM_RANDOM);
	/* a circle that is not stretched looks the same at every angle */
	changed |= cfx_set_visible(props, "angle",
				   form != CFILL_FORM_RANDOM &&
					   (form != CFILL_FORM_CIRCLE || obs_data_get_bool(settings, "stretch")));
	changed |= cfx_set_visible(props, "stretch", shaped);
	changed |= cfx_set_visible(props, "sides", form == CFILL_FORM_POLYGON || form == CFILL_FORM_STAR);
	changed |= cfx_set_visible(props, "inner", form == CFILL_FORM_STAR);
	changed |= cfx_set_visible(props, "origin_x", form != CFILL_FORM_RANDOM);
	changed |= cfx_set_visible(props, "origin_y", form != CFILL_FORM_RANDOM);
	changed |= cfx_set_visible(props, "randomness", form != CFILL_FORM_RANDOM);
	changed |= cfx_set_visible(props, "tile_source", colored);
	changed |= cfx_set_visible(props, "color", flat);
	changed |= cfx_set_visible(props, "color_end", flat);
	changed |= cfx_set_visible(props, "variation", flat);
	return changed;
}

static obs_property_t *cfill_add_slider(obs_properties_t *props, const char *key, const char *label, double min,
					double max, const char *suffix)
{
	obs_property_t *p = obs_properties_add_float_slider(props, key, obs_module_text(label), min, max, 0.5);
	obs_property_float_set_suffix(p, suffix);
	return p;
}

static obs_properties_t *cfill_properties(void *data, void *type_data)
{
	struct cfill *s = data;
	enum cfill_kind kind = ((const struct cfill_type *)type_data)->kind;
	obs_properties_t *props = obs_properties_create();
	obs_property_t *p;
	char key[64];
#define T(k) obs_module_text("Constellations.Fill." k)
#define LIST(key, label) obs_properties_add_list(props, key, label, OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT)

	if (kind == CFILL_SOURCE) {
		obs_properties_add_int(props, "width", obs_module_text("Constellations.Canvas.Width"), 1, 8192, 1);
		obs_properties_add_int(props, "height", obs_module_text("Constellations.Canvas.Height"), 1, 8192, 1);
	}

	p = cfill_add_slider(props, "progress", "Constellations.Fill.Progress", 0.0, 100.0, " %");
	obs_property_set_long_description(p, kind == CFILL_DISSOLVE ? T("Progress.Dissolve") : T("Progress.Fill"));

	if (kind != CFILL_SOURCE) {
		p = LIST("content", kind == CFILL_DISSOLVE ? T("Shrink") : T("Content"));
		if (kind == CFILL_FILTER)
			obs_property_list_add_int(p, T("Content.Color"), CFILL_COLOR_OVER);
		obs_property_list_add_int(p, T("Content.Crop"), CFILL_CROP);
		obs_property_list_add_int(p, T("Content.Scale"), CFILL_SCALE);
		obs_property_set_modified_callback(p, cfill_modified);
	}

	p = LIST("shape", obs_module_text("Tiles.Shape"));
	for (int i = 0; i < TILES_SHAPE_COUNT; ++i)
		obs_property_list_add_int(p, obs_module_text(shape_labels[i]), i);
	cfill_add_slider(props, "tile_size", "Tiles.TileSize", 8.0, 1024.0, " px");
	cfill_add_slider(props, "grid_rotation", "Tiles.GridRotation", -180.0, 180.0, "°");

	p = LIST("form", T("Form"));
	for (int i = 0; i < (int)OBS_COUNTOF(form_labels); ++i) {
		snprintf(key, sizeof(key), "Constellations.Fill.Form.%s", form_labels[i]);
		obs_property_list_add_int(p, obs_module_text(key), i);
	}
	obs_property_set_long_description(p, T("Form.Tooltip"));
	obs_property_set_modified_callback(p, cfill_modified);
	p = LIST("direction", obs_module_text("Tiles.Direction"));
	obs_property_list_add_int(p, obs_module_text("Tiles.Direction.InsideOut"), TILES_DIR_INSIDE_OUT);
	obs_property_list_add_int(p, obs_module_text("Tiles.Direction.OutsideIn"), TILES_DIR_OUTSIDE_IN);
	p = cfill_add_slider(props, "angle", "Tiles.Angle", 0.0, 360.0, "°");
	obs_property_set_long_description(p, T("Angle.Tooltip"));
	obs_properties_add_int_slider(props, "sides", T("Sides"), 3, 24, 1);
	cfill_add_slider(props, "inner", "Constellations.Fill.Inner", 5.0, 95.0, " %");
	p = obs_properties_add_bool(props, "stretch", T("Stretch"));
	obs_property_set_long_description(p, T("Stretch.Tooltip"));
	obs_property_set_modified_callback(p, cfill_modified);
	cfill_add_slider(props, "origin_x", "Constellations.Fill.CenterX", -50.0, 150.0, " %");
	cfill_add_slider(props, "origin_y", "Constellations.Fill.CenterY", -50.0, 150.0, " %");

	if (kind != CFILL_DISSOLVE) {
		p = obs_properties_add_list(props, "tile_source", T("TileSource"), OBS_COMBO_TYPE_LIST,
					    OBS_COMBO_FORMAT_STRING);
		cfx_fill_source_list(p, s ? s->self : NULL, s ? obs_filter_get_parent(s->self) : NULL);
		obs_property_set_long_description(p, T("TileSource.Tooltip"));
		obs_property_set_modified_callback(p, cfill_modified);
		obs_properties_add_color_alpha(props, "color", T("Color"));
		obs_properties_add_color_alpha(props, "color_end", T("ColorEnd"));
		cfill_add_slider(props, "variation", "Tiles.Variation", 0.0, 100.0, " %");
	}

	p = obs_properties_add_float_slider(props, "grout", T("Grout"), 0.0, 40.0, 0.25);
	obs_property_float_set_suffix(p, " px");
	obs_property_set_long_description(p, T("Grout.Tooltip"));
	obs_properties_add_color_alpha(props, "grout_color", obs_module_text("Constellations.Mosaic.GroutColor"));

	p = cfill_add_slider(props, "tile_duration", "Tiles.TileDuration", 1.0, 100.0, " %");
	obs_property_set_long_description(p, T("TileDuration.Tooltip"));
	cfill_add_slider(props, "randomness", "Tiles.Randomness", 0.0, 100.0, " %");
	p = LIST("easing", obs_module_text("Tiles.Easing"));
	obs_property_list_add_int(p, obs_module_text("Tiles.Easing.Linear"), TILES_EASE_LINEAR);
	obs_property_list_add_int(p, obs_module_text("Tiles.Easing.InOut"), TILES_EASE_IN_OUT);
	obs_property_list_add_int(p, obs_module_text("Tiles.Easing.Out"), TILES_EASE_OUT);
#undef LIST
#undef T
	return props;
}

static void cfill_defaults(void *type_data, obs_data_t *settings)
{
	enum cfill_kind kind = ((const struct cfill_type *)type_data)->kind;
	obs_data_set_default_int(settings, "width", 1920);
	obs_data_set_default_int(settings, "height", 1080);
	obs_data_set_default_double(settings, "progress", 50.0);
	obs_data_set_default_int(settings, "content", kind == CFILL_DISSOLVE ? CFILL_CROP : CFILL_COLOR_OVER);
	obs_data_set_default_int(settings, "shape", TILES_SHAPE_HEXAGON);
	obs_data_set_default_double(settings, "tile_size", 64.0);
	obs_data_set_default_int(settings, "form", CFILL_FORM_RECT);
	obs_data_set_default_int(settings, "direction", TILES_DIR_INSIDE_OUT);
	obs_data_set_default_int(settings, "sides", 5);
	obs_data_set_default_double(settings, "inner", 45.0);
	obs_data_set_default_double(settings, "origin_x", 50.0);
	obs_data_set_default_double(settings, "origin_y", 50.0);
	obs_data_set_default_int(settings, "color", 0xFFFFFFFF);
	obs_data_set_default_int(settings, "color_end", 0xFFFFFFFF);
	obs_data_set_default_int(settings, "grout_color", 0x00000000);
	obs_data_set_default_double(settings, "tile_duration", 35.0);
	obs_data_set_default_int(settings, "easing", TILES_EASE_LINEAR);
}

static struct cfill_type cfill_types[] = {
	{CFILL_SOURCE, "Constellations.ShapeFillSource.Name"},
	{CFILL_FILTER, "Constellations.ShapeFillFilter.Name"},
	{CFILL_DISSOLVE, "Constellations.DissolveFilter.Name"},
};

#define CFILL_COMMON(k) \
	.type_data = &cfill_types[k], .get_name = cfill_get_name, .create = cfill_create, .destroy = cfill_destroy, \
	.update = cfill_update, .video_tick = cfill_tick, .get_properties2 = cfill_properties, \
	.get_defaults2 = cfill_defaults

#define CFILL_FILTER_INFO(k, name) \
	{.id = name, \
	 .type = OBS_SOURCE_TYPE_FILTER, \
	 .output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_SRGB, \
	 .video_render = cfill_filter_render, \
	 .video_get_color_space = cfill_color_space, \
	 CFILL_COMMON(k)}

static struct obs_source_info cfill_infos[] = {
	{.id = "constellations_shape_fill_source",
	 .type = OBS_SOURCE_TYPE_INPUT,
	 .output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW | OBS_SOURCE_SRGB,
	 .icon_type = OBS_ICON_TYPE_COLOR,
	 .video_render = cfill_source_render,
	 .get_width = cfill_width,
	 .get_height = cfill_height,
	 CFILL_COMMON(CFILL_SOURCE)},
	CFILL_FILTER_INFO(CFILL_FILTER, "constellations_shape_fill_filter"),
	CFILL_FILTER_INFO(CFILL_DISSOLVE, "constellations_dissolve_filter"),
};

void constellations_register_tile_fill(void)
{
	for (size_t i = 0; i < OBS_COUNTOF(cfill_infos); ++i)
		obs_register_source(&cfill_infos[i]);
}
