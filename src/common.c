/*
Constellations - Shared helpers
Copyright (C) 2026 Eion Dailey <Eiondailey@live.com>

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#include "common.h"

#include <plugin-support.h>
#include <util/darray.h>
#include <util/dstr.h>
#include <util/task.h>
#include <util/threading.h>
#include <stdlib.h>

gs_effect_t *cfx_effect_open(const char *file)
{
	struct dstr rel = {0};
	dstr_printf(&rel, "effects/%s", file);
	char *path = obs_module_file(rel.array);
	dstr_free(&rel);
	if (!path) {
		obs_log(LOG_ERROR, "%s not found", file);
		return NULL;
	}

	char *errors = NULL;
	obs_enter_graphics();
	gs_effect_t *effect = gs_effect_create_from_file(path, &errors);
	obs_leave_graphics();
	if (!effect)
		obs_log(LOG_ERROR, "failed to compile %s: %s", file, errors ? errors : "(no detail)");
	bfree(errors);
	bfree(path);
	return effect;
}

bool cfx_effect_load(struct cfx_effect *fx, const char *file, const char *const *names, size_t count)
{
	memset(fx, 0, sizeof(*fx));
	fx->count = count;
	fx->params = bzalloc(sizeof(gs_eparam_t *) * (count ? count : 1));
	fx->effect = cfx_effect_open(file);
	for (size_t i = 0; fx->effect && i < count; ++i) {
		fx->params[i] = gs_effect_get_param_by_name(fx->effect, names[i]);
		if (!fx->params[i])
			obs_log(LOG_WARNING,
				"%s has no uniform '%s'; the installed data files are older than the "
				"plugin binary. Reinstall the plugin to update them.",
				file, names[i]);
	}
	return fx->effect != NULL;
}

void cfx_effect_free(struct cfx_effect *fx)
{
	if (fx->effect) {
		obs_enter_graphics();
		gs_effect_destroy(fx->effect);
		obs_leave_graphics();
	}
	bfree(fx->params);
	memset(fx, 0, sizeof(*fx));
}

/* One worker for the whole module, so any number of sources cost one thread. */
static os_task_queue_t *loader_queue;

struct cfx_slot {
	long generation;
	void *ready;
};

struct cfx_loader {
	pthread_mutex_t mutex;
	cfx_free_t free_result;
	size_t count;
	struct cfx_slot slots[];
};

struct cfx_job {
	struct cfx_loader *l;
	size_t slot;
	long generation;
	cfx_build_t build;
	cfx_free_t free_arg;
	void *arg;
};

void cfx_loader_init(void)
{
	loader_queue = os_task_queue_create();
}

void cfx_loader_shutdown(void)
{
	os_task_queue_destroy(loader_queue);
	loader_queue = NULL;
}

struct cfx_loader *cfx_loader_create(size_t slots, cfx_free_t free_result)
{
	struct cfx_loader *l = bzalloc(sizeof(*l) + sizeof(struct cfx_slot) * slots);
	l->count = slots;
	l->free_result = free_result;
	pthread_mutex_init(&l->mutex, NULL);
	return l;
}

/* Swaps the slot's result for `result` if `generation` is still the latest
 * (0 bumps it instead, which is how a request is withdrawn), and frees
 * whichever of the two is left over. */
static void loader_put(struct cfx_loader *l, size_t slot, long generation, void *result)
{
	struct cfx_slot *s = &l->slots[slot];
	void *stale = result;
	pthread_mutex_lock(&l->mutex);
	if (!generation)
		generation = ++s->generation;
	if (s->generation == generation) {
		stale = s->ready;
		s->ready = result;
	}
	pthread_mutex_unlock(&l->mutex);
	if (stale)
		l->free_result(stale);
}

static void loader_run(void *param)
{
	struct cfx_job *job = param;
	struct cfx_loader *l = job->l;
	pthread_mutex_lock(&l->mutex);
	bool current = l->slots[job->slot].generation == job->generation;
	pthread_mutex_unlock(&l->mutex);
	if (current)
		loader_put(l, job->slot, job->generation, job->build(job->arg));
	if (job->free_arg)
		job->free_arg(job->arg);
	bfree(job);
}

void cfx_loader_request(struct cfx_loader *l, size_t slot, cfx_build_t build, cfx_free_t free_arg, void *arg, bool sync)
{
	struct cfx_job *job = bzalloc(sizeof(*job));
	job->l = l;
	job->slot = slot;
	job->build = build;
	job->free_arg = free_arg;
	job->arg = arg;
	pthread_mutex_lock(&l->mutex);
	job->generation = ++l->slots[slot].generation;
	pthread_mutex_unlock(&l->mutex);
	if (sync || !loader_queue || !os_task_queue_queue_task(loader_queue, loader_run, job))
		loader_run(job);
}

void cfx_loader_cancel(struct cfx_loader *l, size_t slot)
{
	loader_put(l, slot, 0, NULL);
}

void *cfx_loader_take(struct cfx_loader *l, size_t slot)
{
	pthread_mutex_lock(&l->mutex);
	void *result = l->slots[slot].ready;
	l->slots[slot].ready = NULL;
	pthread_mutex_unlock(&l->mutex);
	return result;
}

void cfx_loader_destroy(struct cfx_loader *l)
{
	if (!l)
		return;
	/* Nothing queued for this loader builds or lands after this. */
	for (size_t i = 0; i < l->count; ++i)
		cfx_loader_cancel(l, i);
	if (loader_queue)
		os_task_queue_wait(loader_queue);
	pthread_mutex_destroy(&l->mutex);
	bfree(l);
}

void cfx_draw_begin(struct cfx_draw_state *st)
{
	st->prev_srgb = gs_framebuffer_srgb_enabled();
	gs_enable_framebuffer_srgb(true);
	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
}

void cfx_draw_end(const struct cfx_draw_state *st)
{
	gs_blend_state_pop();
	gs_enable_framebuffer_srgb(st->prev_srgb);
}

void cfx_color_linear(struct vec4 *out, uint32_t rgba)
{
	vec4_from_rgba_srgb(out, rgba);
}

enum gs_color_space cfx_filter_color_space(obs_source_t *filter)
{
	static const enum gs_color_space spaces[] = {GS_CS_SRGB, GS_CS_SRGB_16F, GS_CS_709_EXTENDED};
	obs_source_t *target = obs_filter_get_target(filter);
	if (!target)
		return GS_CS_SRGB;
	return obs_source_get_color_space(target, OBS_COUNTOF(spaces), spaces);
}

bool cfx_filter_begin(obs_source_t *filter, enum obs_allow_direct_render allow_direct)
{
	const enum gs_color_space space = cfx_filter_color_space(filter);
	return obs_source_process_filter_begin_with_color_space(filter, gs_get_format_from_space(space), space,
								allow_direct);
}

static void child_release(struct cfx_child *c)
{
	obs_source_t *src = c->source ? obs_weak_source_get_source(c->source) : NULL;
	if (src && c->shown)
		obs_source_dec_showing(src);
	if (src && c->active)
		obs_source_dec_active(src);
	obs_source_release(src);
	obs_weak_source_release(c->source);
	c->source = NULL;
	c->shown = c->active = false;
}

void cfx_child_sync(struct cfx_child *c, obs_source_t *owner, const char *uuid, bool show, bool active)
{
	/* a deleted source is let go, and picked up again if it is restored */
	if (strcmp(c->uuid, uuid) != 0 || (c->source && obs_weak_source_expired(c->source))) {
		child_release(c);
		snprintf(c->uuid, sizeof(c->uuid), "%s", uuid);
	}
	if (!*c->uuid || (c->source && show == c->shown && active == c->active))
		return;

	obs_source_t *src = c->source ? obs_weak_source_get_source(c->source) : obs_get_source_by_uuid(c->uuid);
	if (!c->source && src && !cfx_source_contains(src, owner))
		c->source = obs_source_get_weak_source(src);
	if (src && c->source) {
		if (show != c->shown)
			(show ? obs_source_inc_showing : obs_source_dec_showing)(src);
		if (active != c->active)
			(active ? obs_source_inc_active : obs_source_dec_active)(src);
		c->shown = show;
		c->active = active;
	}
	obs_source_release(src);
}

gs_texture_t *cfx_child_render(struct cfx_child *c)
{
	/* `rendering` stops a source that draws this one from recursing */
	obs_source_t *src = c->source && !c->rendering ? obs_weak_source_get_source(c->source) : NULL;
	uint32_t w = obs_source_get_width(src), h = obs_source_get_height(src);
	gs_texture_t *tex = NULL;

	if (src && w && h && !c->texrender)
		c->texrender = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	if (src && w && h)
		gs_texrender_reset(c->texrender);
	c->rendering = true;
	if (src && w && h && gs_texrender_begin(c->texrender, w, h)) {
		struct vec4 clear;
		vec4_zero(&clear);
		gs_clear(GS_CLEAR_COLOR, &clear, 0.0f, 0);
		gs_ortho(0.0f, (float)w, 0.0f, (float)h, -100.0f, 100.0f);
		gs_blend_state_push();
		gs_enable_blending(true);
		gs_blend_function_separate(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA, GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
		obs_source_video_render(src);
		gs_blend_state_pop();
		gs_texrender_end(c->texrender);
		tex = gs_texrender_get_texture(c->texrender);
	}
	c->rendering = false;
	obs_source_release(src);
	return tex;
}

void cfx_cover_scale(gs_texture_t *tex, float w, float h, float scale[2])
{
	float ratio = tex ? (w * (float)gs_texture_get_height(tex)) / (h * (float)gs_texture_get_width(tex)) : 0.0f;
	scale[0] = tex ? fminf(ratio, 1.0f) : 0.0f;
	scale[1] = tex ? fminf(1.0f / ratio, 1.0f) : 0.0f;
}

void cfx_child_free(struct cfx_child *c)
{
	child_release(c);
	if (c->texrender) {
		obs_enter_graphics();
		gs_texrender_destroy(c->texrender);
		obs_leave_graphics();
		c->texrender = NULL;
	}
}

bool cfx_set_visible(obs_properties_t *props, const char *name, bool visible)
{
	obs_property_t *p = obs_properties_get(props, name);
	if (!p || obs_property_visible(p) == visible)
		return false;
	obs_property_set_visible(p, visible);
	return true;
}

struct source_entry {
	const char *name;
	const char *uuid;
};

struct enum_ctx {
	DARRAY(struct source_entry) entries;
	obs_source_t *exclude_a;
	obs_source_t *exclude_b;
};

static bool collect_source(void *data, obs_source_t *src)
{
	struct enum_ctx *ctx = data;
	if (src == ctx->exclude_a || src == ctx->exclude_b)
		return true;
	if ((obs_source_get_output_flags(src) & OBS_SOURCE_VIDEO) == 0)
		return true;
	if (obs_source_get_type(src) == OBS_SOURCE_TYPE_TRANSITION)
		return true;
	struct source_entry e = {obs_source_get_name(src), obs_source_get_uuid(src)};
	if (e.name && e.uuid)
		da_push_back(ctx->entries, &e);
	return true;
}

static int compare_entries(const void *a, const void *b)
{
	const struct source_entry *ea = a;
	const struct source_entry *eb = b;
	return astrcmpi(ea->name, eb->name);
}

void cfx_fill_source_list(obs_property_t *list, obs_source_t *exclude_a, obs_source_t *exclude_b)
{
	obs_property_list_clear(list);
	obs_property_list_add_string(list, obs_module_text("Constellations.Source.None"), "");
	struct enum_ctx ctx = {0};
	ctx.exclude_a = exclude_a;
	ctx.exclude_b = exclude_b;
	da_init(ctx.entries);
	obs_enum_sources(collect_source, &ctx);
	if (ctx.entries.num)
		qsort(ctx.entries.array, ctx.entries.num, sizeof(struct source_entry), compare_entries);
	for (size_t i = 0; i < ctx.entries.num; ++i)
		obs_property_list_add_string(list, ctx.entries.array[i].name, ctx.entries.array[i].uuid);
	da_free(ctx.entries);
}

struct contains_ctx {
	obs_source_t *needle;
	bool found;
};

static void contains_cb(obs_source_t *parent, obs_source_t *child, void *param)
{
	UNUSED_PARAMETER(parent);
	struct contains_ctx *ctx = param;
	if (child == ctx->needle)
		ctx->found = true;
}

bool cfx_source_contains(obs_source_t *source, obs_source_t *ancestor)
{
	if (!source || !ancestor)
		return false;
	if (source == ancestor)
		return true;
	struct contains_ctx ctx = {ancestor, false};
	obs_source_enum_full_tree(source, contains_cb, &ctx);
	return ctx.found;
}
