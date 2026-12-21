#pragma once

#include <core/app/camera.h>
#include <core/types.h>

#include <core/engine/engine.h>
#include <core/loader/loader.h>

class Renderer {
 public:
  Engine engine;
  Loader loader;
  Camera camera;

  Renderer();
  static Renderer &get();

  void run();
  void load_model(const std::filesystem::path &filePath);

 private:
  bool quit{false};
  f32 dt{0};
  std::vector<DrawData> _models;

  void handle_movement();
  i32 cast_ray(f32 x, f32 y);

};
