#pragma once

#if defined(__has_include)
#if __has_include(<obs/obs-module.h>)
#define BLOT_HEADERS_ARE_PREFIXED 1
#endif
#endif

#ifdef BLOT_HEADERS_ARE_PREFIXED
#include <obs/graphics/vec2.h>
#include <obs/graphics/vec4.h>
#include <obs/obs-module.h>
#include <obs/util/base.h>
#else
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <obs-module.h>
#include <util/base.h>
#endif

#include <atomic>

namespace blot {

struct SpinLock {
  std::atomic_flag flag = ATOMIC_FLAG_INIT;

  void lock() {
    while (flag.test_and_set(std::memory_order_acquire)) {
    }
  }

  void unlock() { flag.clear(std::memory_order_release); }
};

enum Mode {
  MODE_BLACK = 0,
  MODE_PIXELATE = 1,
  MODE_BLUR = 2,
  MODE_STATIC_NOISE = 3,
};

enum Shape {
  SHAPE_RECTANGLE = 0,
  SHAPE_CIRCLE = 1,
  SHAPE_CROP = 2,
};

struct Filter {
  obs_source_t *context = nullptr;

  gs_effect_t *effect = nullptr;
  gs_effect_t *fallback_effect = nullptr;

  obs_hotkey_id hold_hotkey = OBS_INVALID_HOTKEY_ID;
  SpinLock settings_mutex;

  int mode = MODE_BLACK;
  int shape = SHAPE_RECTANGLE;
  bool invert = false;

  std::atomic<bool> hold{false};

  float pos_x = 0.25f;
  float pos_y = 0.25f;
  float size_w = 0.5f;
  float size_h = 0.5f;

  int pixel_size = 16;
  int blur_radius = 32;
  float noise_speed = 12.0f;

  bool ignore_cursor = false;
  int cursor_radius = 40;
  struct vec2 cursor_pos;
  bool cursor_valid = false;

  float time = 0.0f;
};

const char *get_name(void *type_data);
void *create(obs_data_t *settings, obs_source_t *source);
void destroy(void *data);
void filter_add(void *data, obs_source_t *parent);
void filter_remove(void *data, obs_source_t *parent);
void get_defaults(obs_data_t *settings);
obs_properties_t *get_properties(void *data);
void update(void *data, obs_data_t *settings);
void video_tick(void *data, float seconds);
void video_render(void *data, gs_effect_t *effect);

}
