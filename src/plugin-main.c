/*
Constellations
Copyright (C) 2026 Eion Dailey <Eiondailey@live.com>

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program. If not, see <https://www.gnu.org/licenses/>
*/

#include <obs-module.h>
#include <plugin-support.h>

#include "shape-defs.h"
#include "pattern-media.h"
#include "matte-transition.h"
#include "tiles-transition.h"
#include "vortex-transition.h"
#include "palette.h"
#include "common.h"

#ifdef CONSTELLATIONS_HAS_QT
extern struct obs_source_info crawl_transition;
extern struct obs_source_info cover_transition;
#endif

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE(PLUGIN_NAME, "en-US")

MODULE_EXPORT const char *obs_module_description(void)
{
	return "Constellations — tiled shape backgrounds, borders, filters and scene transitions for OBS.";
}

MODULE_EXPORT const char *obs_module_name(void)
{
	return "Constellations";
}

bool obs_module_load(void)
{
	obs_log(LOG_INFO, "Constellations loading (version %s)", PLUGIN_VERSION);
	cpat_media_init();
	cfx_loader_init();
	constellations_register_palette();
	constellations_register_pattern_source();
	constellations_register_blueprint();
	constellations_register_pattern_border();
	constellations_register_mosaic();
	constellations_register_tile_fill();
#ifdef CONSTELLATIONS_HAS_QT
	constellations_register_text_tiles();
#endif
	obs_register_source(&tiles_transition);
	obs_register_source(&vortex_transition);
	obs_register_source(&matte_transition);
#ifdef CONSTELLATIONS_HAS_QT
	obs_register_source(&crawl_transition);
	obs_register_source(&cover_transition);
#endif
	obs_log(LOG_INFO, "Constellations loaded");
	return true;
}

void obs_module_unload(void)
{
	cfx_loader_shutdown();
	obs_log(LOG_INFO, "Constellations unloaded");
}
