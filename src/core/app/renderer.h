#pragma once

#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <queue>
#include <thread>

#include <core/engine/engine.h>
#include <core/loader/loader.h>
#include <core/scene/camera.h>
#include <core/scene/scene.h>
#include <core/types.h>

struct ModelToLoad {
  std::filesystem::path path;
  glm::vec3 pos;
};

struct LoadedModel {
  CpuModelData data;
  glm::vec3 pos;
};

class Renderer {
 public:
  Renderer();
  ~Renderer();

  static Renderer &get();

  void run();

 private:
  Engine _engine;
  Loader _loader;
  Scene _scene;

  std::atomic<bool> _quit{false};
  f32 _dt{0};

  std::mutex _to_load_mutex;
  std::mutex _to_upload_mutex;
  std::condition_variable _load_cv;

  std::thread _model_loader;

  std::queue<ModelToLoad> _to_load;
  std::queue<LoadedModel> _to_upload;

  CpuModelData load_model_from_file(const std::filesystem::path &path);
  void process_loaded_models();

  void handle_movement();
  void load_model_async();
};
