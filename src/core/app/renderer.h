#pragma once

#include <core/types.h>

#include <core/engine/engine.h>
#include <core/loader/loader.h>
#include <core/scene/camera.h>
#include <core/scene/scene.h>

class Renderer {
 public:
  Renderer();
  static Renderer &get();

  void run();
  void load_model(const std::filesystem::path &filePath);

 private:
  Engine _engine;
  Loader _loader;
  Scene _scene;

  bool _quit{false};
  f32 _dt{0};

  void handle_movement();
};
