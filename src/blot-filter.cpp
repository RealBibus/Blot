#include "blot-common.hpp"

#include <algorithm>
#include <mutex>

#ifdef _WIN32
#include <windows.h>
#endif

namespace blot {
namespace {

template <typename T> T clamp_value(T value, T low, T high) {
  return std::min(std::max(value, low), high);
}

float clamp_float(double value, float low, float high) {
  return clamp_value(static_cast<float>(value), low, high);
}

struct RenderSettings {
  int mode;
  int shape;
  bool invert;
  float pos_x;
  float pos_y;
  float size_w;
  float size_h;
  float pixel_size;
  float blur_radius;
  float noise_speed;
  bool ignore_cursor;
  int cursor_radius;
};

void read_settings(Filter *f, obs_data_t *settings) {
  if (!settings)
    return;

  std::lock_guard<SpinLock> lock(f->settings_mutex);

  f->mode =
      clamp_value(static_cast<int>(obs_data_get_int(settings, "mode")), 0, 3);
  f->shape =
      clamp_value(static_cast<int>(obs_data_get_int(settings, "shape")), 0, 2);
  f->invert = obs_data_get_bool(settings, "invert");

  f->pos_x = clamp_float(obs_data_get_double(settings, "pos_x"), 0.0f, 0.999f);
  f->pos_y = clamp_float(obs_data_get_double(settings, "pos_y"), 0.0f, 0.999f);

  f->size_w = clamp_float(obs_data_get_double(settings, "size_w"), 0.001f,
                          1.0f - f->pos_x);
  f->size_h = clamp_float(obs_data_get_double(settings, "size_h"), 0.001f,
                          1.0f - f->pos_y);

  f->pixel_size = clamp_value(
      static_cast<int>(obs_data_get_int(settings, "pixel_size")), 2, 128);
  f->blur_radius = clamp_value(
      static_cast<int>(obs_data_get_int(settings, "blur_radius")), 1, 96);
  f->noise_speed =
      clamp_float(obs_data_get_double(settings, "noise_speed"), 0.0f, 30.0f);

  f->ignore_cursor = obs_data_get_bool(settings, "ignore_cursor");
  f->cursor_radius = clamp_value(
      static_cast<int>(obs_data_get_int(settings, "cursor_radius")), 12, 120);
}

void load_effects(Filter *f) {
  obs_enter_graphics();

  f->fallback_effect = obs_get_base_effect(OBS_EFFECT_DEFAULT);

  char *path = obs_module_file("blot.effect");
  if (path) {
    char *error = nullptr;
    f->effect = gs_effect_create_from_file(path, &error);
    if (error) {
      blog(LOG_WARNING, "[blot] could not load blot.effect: %s", error);
      bfree(error);
    }
    bfree(path);
  } else {
    blog(LOG_WARNING,
         "[blot] blot.effect not found in the plugin data directory");
  }

  obs_leave_graphics();
}

void set_int(gs_effect_t *effect, const char *name, int value) {
  if (gs_eparam_t *param = gs_effect_get_param_by_name(effect, name))
    gs_effect_set_int(param, value);
}

void set_float(gs_effect_t *effect, const char *name, float value) {
  if (gs_eparam_t *param = gs_effect_get_param_by_name(effect, name))
    gs_effect_set_float(param, value);
}

void set_bool(gs_effect_t *effect, const char *name, bool value) {
  if (gs_eparam_t *param = gs_effect_get_param_by_name(effect, name))
    gs_effect_set_bool(param, value);
}

void set_vec2(gs_effect_t *effect, const char *name, struct vec2 *value) {
  if (gs_eparam_t *param = gs_effect_get_param_by_name(effect, name))
    gs_effect_set_vec2(param, value);
}

void set_vec4(gs_effect_t *effect, const char *name, struct vec4 *value) {
  if (gs_eparam_t *param = gs_effect_get_param_by_name(effect, name))
    gs_effect_set_vec4(param, value);
}

void on_hold_hotkey(void *data, obs_hotkey_id id, obs_hotkey_t *hotkey,
                    bool pressed) {
  (void)id;
  (void)hotkey;

  Filter *f = static_cast<Filter *>(data);
  if (f)
    f->hold.store(pressed);
}

bool mode_modified(obs_properties_t *props, obs_property_t *property,
                   obs_data_t *settings) {
  (void)property;

  const int mode = static_cast<int>(obs_data_get_int(settings, "mode"));
  obs_property_set_visible(obs_properties_get(props, "pixel_size"),
                           mode == MODE_PIXELATE);
  obs_property_set_visible(obs_properties_get(props, "blur_radius"),
                           mode == MODE_BLUR);
  obs_property_set_visible(obs_properties_get(props, "noise_speed"),
                           mode == MODE_STATIC_NOISE);
  return true;
}

bool ignore_cursor_modified(obs_properties_t *props, obs_property_t *property,
                            obs_data_t *settings) {
  (void)property;

  obs_property_set_visible(obs_properties_get(props, "cursor_radius"),
                           obs_data_get_bool(settings, "ignore_cursor"));
  return true;
}

#ifdef _WIN32
struct SceneItemLookup {
  obs_source_t *target = nullptr;
  obs_sceneitem_t *item = nullptr;
};

bool enum_scene_item(obs_scene_t *, obs_sceneitem_t *item, void *param) {
  SceneItemLookup *lookup = static_cast<SceneItemLookup *>(param);
  if (lookup->item)
    return false;

  if (obs_sceneitem_get_source(item) == lookup->target) {
    lookup->item = item;
    return false;
  }

  if (obs_sceneitem_is_group(item))
    obs_sceneitem_group_enum_items(item, enum_scene_item, param);

  return lookup->item == nullptr;
}

bool find_scene_item(void *param, obs_source_t *source) {
  SceneItemLookup *lookup = static_cast<SceneItemLookup *>(param);
  if (lookup->item || !source)
    return true;

  obs_scene_t *scene = obs_scene_from_source(source);
  if (!scene)
    return true;

  obs_scene_enum_items(scene, enum_scene_item, param);
  return lookup->item == nullptr;
}
#endif

bool locate_cursor(Filter *f, obs_source_t *parent, uint32_t width,
                   uint32_t height) {
#ifdef _WIN32
  POINT point;
  if (!GetCursorPos(&point))
    return false;

  const int screen_w = GetSystemMetrics(SM_CXSCREEN);
  const int screen_h = GetSystemMetrics(SM_CYSCREEN);
  if (screen_w <= 0 || screen_h <= 0)
    return false;

  struct obs_video_info vi = {};
  if (!obs_get_video_info(&vi) || !vi.base_width || !vi.base_height)
    return false;

  const float canvas_x =
      float(point.x) * float(vi.base_width) / float(screen_w);
  const float canvas_y =
      float(point.y) * float(vi.base_height) / float(screen_h);

  float local_x = 0.0f;
  float local_y = 0.0f;

  SceneItemLookup lookup;
  lookup.target = parent;
  obs_enum_scenes(find_scene_item, &lookup);

  if (lookup.item) {
    struct obs_transform_info info = {};
    obs_sceneitem_get_info2(lookup.item, &info);

    const float sx = info.scale.x > 0.0f ? info.scale.x : 1.0f;
    const float sy = info.scale.y > 0.0f ? info.scale.y : 1.0f;
    local_x = (canvas_x - info.pos.x) / sx;
    local_y = (canvas_y - info.pos.y) / sy;
  } else if (width == static_cast<uint32_t>(screen_w) &&
             height == static_cast<uint32_t>(screen_h)) {
    local_x = float(point.x);
    local_y = float(point.y);
  } else {
    return false;
  }

  if (local_x < 0.0f || local_y < 0.0f || local_x > float(width) ||
      local_y > float(height))
    return false;

  vec2_set(&f->cursor_pos, local_x, local_y);
  return true;
#else
  (void)f;
  (void)parent;
  (void)width;
  (void)height;
  return false;
#endif
}

}

const char *get_name(void *type_data) {
  (void)type_data;
  return obs_module_text("BlotFilter");
}

void *create(obs_data_t *settings, obs_source_t *source) {
  Filter *f = new Filter();
  f->context = source;

  read_settings(f, settings);
  load_effects(f);

  return f;
}

void filter_add(void *data, obs_source_t *parent) {
  Filter *f = static_cast<Filter *>(data);
  if (!f || !parent || f->hold_hotkey != OBS_INVALID_HOTKEY_ID)
    return;

  f->hold_hotkey = obs_hotkey_register_source(
      parent, "blot.hold_to_hide", obs_module_text("Blot.HoldToHide"),
      on_hold_hotkey, f);
}

void filter_remove(void *data, obs_source_t *) {
  Filter *f = static_cast<Filter *>(data);
  if (!f || f->hold_hotkey == OBS_INVALID_HOTKEY_ID)
    return;

  obs_hotkey_unregister(f->hold_hotkey);
  f->hold_hotkey = OBS_INVALID_HOTKEY_ID;
}

void destroy(void *data) {
  Filter *f = static_cast<Filter *>(data);
  if (!f)
    return;

  if (f->hold_hotkey != OBS_INVALID_HOTKEY_ID)
    obs_hotkey_unregister(f->hold_hotkey);

  obs_enter_graphics();
  if (f->effect)
    gs_effect_destroy(f->effect);
  obs_leave_graphics();

  delete f;
}

void get_defaults(obs_data_t *settings) {
  obs_data_set_default_int(settings, "mode", MODE_BLACK);
  obs_data_set_default_int(settings, "shape", SHAPE_RECTANGLE);
  obs_data_set_default_bool(settings, "invert", false);

  obs_data_set_default_double(settings, "pos_x", 0.25);
  obs_data_set_default_double(settings, "pos_y", 0.25);
  obs_data_set_default_double(settings, "size_w", 0.5);
  obs_data_set_default_double(settings, "size_h", 0.5);

  obs_data_set_default_int(settings, "pixel_size", 16);
  obs_data_set_default_int(settings, "blur_radius", 32);
  obs_data_set_default_double(settings, "noise_speed", 12.0);

  obs_data_set_default_bool(settings, "ignore_cursor", false);
  obs_data_set_default_int(settings, "cursor_radius", 40);
}

obs_properties_t *get_properties(void *data) {
  (void)data;

  obs_properties_t *props = obs_properties_create();

  obs_property_t *mode =
      obs_properties_add_list(props, "mode", obs_module_text("Blot.Mode"),
                              OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
  obs_property_list_add_int(mode, obs_module_text("Blot.Mode.Black"),
                            MODE_BLACK);
  obs_property_list_add_int(mode, obs_module_text("Blot.Mode.Pixelate"),
                            MODE_PIXELATE);
  obs_property_list_add_int(mode, obs_module_text("Blot.Mode.Blur"), MODE_BLUR);
  obs_property_list_add_int(mode, obs_module_text("Blot.Mode.Noise"),
                            MODE_STATIC_NOISE);
  obs_property_set_modified_callback(mode, mode_modified);

  obs_property_t *shape =
      obs_properties_add_list(props, "shape", obs_module_text("Blot.Shape"),
                              OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
  obs_property_list_add_int(shape, obs_module_text("Blot.Shape.Rectangle"),
                            SHAPE_RECTANGLE);
  obs_property_list_add_int(shape, obs_module_text("Blot.Shape.Circle"),
                            SHAPE_CIRCLE);
  obs_property_list_add_int(shape, obs_module_text("Blot.Shape.Crop"),
                            SHAPE_CROP);

  obs_properties_add_bool(props, "invert", obs_module_text("Blot.Invert"));

  obs_properties_add_float_slider(props, "pos_x", obs_module_text("Blot.PosX"),
                                  0.0, 1.0, 0.001);
  obs_properties_add_float_slider(props, "pos_y", obs_module_text("Blot.PosY"),
                                  0.0, 1.0, 0.001);
  obs_properties_add_float_slider(
      props, "size_w", obs_module_text("Blot.SizeW"), 0.001, 1.0, 0.001);
  obs_properties_add_float_slider(
      props, "size_h", obs_module_text("Blot.SizeH"), 0.001, 1.0, 0.001);

  obs_properties_add_int_slider(props, "pixel_size",
                                obs_module_text("Blot.PixelSize"), 2, 128, 1);
  obs_properties_add_int_slider(props, "blur_radius",
                                obs_module_text("Blot.BlurRadius"), 1, 96, 1);
  obs_properties_add_float_slider(
      props, "noise_speed", obs_module_text("Blot.NoiseSpeed"), 0.0, 30.0, 0.5);

#ifdef _WIN32
  obs_property_t *ignore_cursor = obs_properties_add_bool(
      props, "ignore_cursor", obs_module_text("Blot.IgnoreCursor"));
  obs_property_set_modified_callback(ignore_cursor, ignore_cursor_modified);
  obs_properties_add_int_slider(
      props, "cursor_radius", obs_module_text("Blot.CursorRadius"), 12, 120, 1);
#endif

  return props;
}

void update(void *data, obs_data_t *settings) {
  Filter *f = static_cast<Filter *>(data);
  if (f)
    read_settings(f, settings);
}

void video_tick(void *data, float seconds) {
  Filter *f = static_cast<Filter *>(data);
  if (!f)
    return;

  f->time += seconds;
  if (f->time > 100.0f)
    f->time -= 100.0f;
}

void video_render(void *data, gs_effect_t *effect) {
  (void)effect;

  Filter *f = static_cast<Filter *>(data);
  if (!f || !f->context)
    return;

  gs_effect_t *use_effect = f->effect ? f->effect : f->fallback_effect;
  if (!use_effect) {
    obs_source_skip_video_filter(f->context);
    return;
  }

  obs_source_t *target = obs_filter_get_target(f->context);
  obs_source_t *parent = obs_filter_get_parent(f->context);
  uint32_t width = target ? obs_source_get_width(target) : 0;
  uint32_t height = target ? obs_source_get_height(target) : 0;
  if (width == 0 || height == 0) {
    width = parent ? obs_source_get_width(parent) : 0;
    height = parent ? obs_source_get_height(parent) : 0;
  }
  if (width == 0 || height == 0) {
    obs_source_skip_video_filter(f->context);
    return;
  }

  if (!obs_source_process_filter_begin(f->context, GS_RGBA,
                                       OBS_NO_DIRECT_RENDERING)) {
    obs_source_skip_video_filter(f->context);
    return;
  }

  RenderSettings s;
  {
    std::lock_guard<SpinLock> lock(f->settings_mutex);
    s.mode = f->mode;
    s.shape = f->shape;
    s.invert = f->invert;
    s.pos_x = f->pos_x;
    s.pos_y = f->pos_y;
    s.size_w = f->size_w;
    s.size_h = f->size_h;
    s.pixel_size = static_cast<float>(f->pixel_size);
    s.blur_radius = static_cast<float>(f->blur_radius);
    s.noise_speed = f->noise_speed;
    s.ignore_cursor = f->ignore_cursor;
    s.cursor_radius = f->cursor_radius;
  }

  f->cursor_valid = s.ignore_cursor && locate_cursor(f, parent, width, height);

  struct vec4 rect;
  vec4_set(&rect, s.pos_x, s.pos_y, s.size_w, s.size_h);
  set_vec4(use_effect, "blot_rect", &rect);

  struct vec2 texel;
  vec2_set(&texel, 1.0f / static_cast<float>(width),
           1.0f / static_cast<float>(height));
  set_vec2(use_effect, "blot_texel", &texel);

  set_int(use_effect, "blot_mode", s.mode);
  set_int(use_effect, "blot_shape", s.shape);
  set_bool(use_effect, "blot_invert", s.invert);
  set_bool(use_effect, "blot_hold", f->hold.load());
  set_float(use_effect, "blot_pixel_size", s.pixel_size);
  set_float(use_effect, "blot_blur_radius", s.blur_radius);

  set_vec2(use_effect, "blot_cursor", &f->cursor_pos);
  set_float(use_effect, "blot_cursor_radius",
            static_cast<float>(s.cursor_radius));
  set_bool(use_effect, "blot_cursor_valid", f->cursor_valid);

  set_float(use_effect, "blot_time", f->time * s.noise_speed);

  obs_source_process_filter_end(f->context, use_effect, width, height);
}

}
