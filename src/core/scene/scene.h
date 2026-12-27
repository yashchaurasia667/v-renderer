#pragma once
#include "SDL3/SDL_video.h"
#include "glm/ext/vector_float3.hpp"
#include <core/scene/camera.h>
#include <core/types.h>

enum LIGHT_TYPE : i32 {
  POINT,
  SPOT,
};
struct Light {
  LIGHT_TYPE type;
  glm::vec3 direction{1.f, 0.f, 0.f};
  glm::vec3 color{1.f};
  glm::vec3 position{0.f};
  f32 brightness{1.f};
};

class Scene {
 public:
  Camera camera;
  i32 hit_index{-1};

  std::vector<DrawData> models;
  bool environment_reflections{true};
  f32 reflection_intensity{1.f};

  glm::vec3 directionalLight{1.f, 2.f, 1.f};
  f32 directionalLightIntensity = 1.0f;
  std::vector<Light> lights{};

  void add_light(Light light) { lights.push_back(light); }
  i32 cast_ray(SDL_Window *window, f32 x, f32 y) {
    // normalize
    i32 w, h;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    x = (x / (f32)w) * 2.f - 1.f;
    y = (y / (f32)h) * 2.f - 1.f;
    // fmt::print("click ({}, {})\n", x, y);

    // unproject
    glm::mat4 viewproj = camera.get_proj((f32)w / (f32)h) * camera.get_view();
    glm::mat4 unproj = glm::inverse(viewproj);

    glm::vec4 clip_near_h = unproj * glm::vec4(x, y, 0.f, 1.f);
    glm::vec3 clip_near = glm::vec3(clip_near_h) / clip_near_h.w;
    glm::vec4 clip_far_h = unproj * glm::vec4(x, y, 1.f, 1.f);
    glm::vec3 clip_far = glm::vec3(clip_far_h) / clip_far_h.w;

    glm::vec3 ray_origin = clip_near;
    glm::vec3 ray_dir = glm::normalize(clip_far - clip_near);

    // to per model local space
    hit_index = -1;
    f32 closest = INFINITY;
    for (u32 i = 0; i < models.size(); i++) {
      glm::mat4 inv_model = glm::inverse(models[i].model);
      glm::vec3 ray_origin_local = inv_model * glm::vec4(ray_origin, 1.f);
      glm::vec3 ray_dir_local = glm::normalize(inv_model * glm::vec4(ray_dir, 0.f));

      f32 t_min = 0.0, t_max = INFINITY;
      glm::vec3 t1 = (models[i].aabbMin - ray_origin_local) / ray_dir_local;
      glm::vec3 t2 = (models[i].aabbMax - ray_origin_local) / ray_dir_local;

      auto t_entry = glm::min(t1, t2);
      auto t_exit = glm::max(t1, t2);

      t_min = glm::max(t_min, glm::max(t_entry.x, glm::max(t_entry.y, t_entry.z)));
      t_max = glm::min(t_max, glm::min(t_exit.x, glm::min(t_exit.y, t_exit.z)));

      if (t_min < t_max && closest > t_min) {
        closest = t_min;
        hit_index = i;
      }
    }

    return hit_index;
  }
};
