#include "blot-common.hpp"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("blot", "en-US")
OBS_MODULE_AUTHOR("Blot")

MODULE_EXPORT bool obs_module_load(void) {
  struct obs_source_info info = {};
  info.id = "blot_filter";
  info.type = OBS_SOURCE_TYPE_FILTER;
  info.output_flags = OBS_SOURCE_VIDEO;
  info.get_name = blot::get_name;
  info.create = blot::create;
  info.destroy = blot::destroy;
  info.filter_add = blot::filter_add;
  info.filter_remove = blot::filter_remove;
  info.get_defaults = blot::get_defaults;
  info.get_properties = blot::get_properties;
  info.update = blot::update;
  info.video_tick = blot::video_tick;
  info.video_render = blot::video_render;

  obs_register_source(&info);
  return true;
}

MODULE_EXPORT void obs_module_unload(void) {}
