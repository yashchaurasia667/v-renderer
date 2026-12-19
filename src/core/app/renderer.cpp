#include "renderer.h"
#include "SDL3/SDL_timer.h"
#include "glm/fwd.hpp"

#include <cassert>
#include <fmt/core.h>

Renderer *loadedRenderer = nullptr;

Renderer &Renderer::get() {
  assert(loadedRenderer != nullptr);
  return *loadedRenderer;
}

Renderer::Renderer() {
  assert(loadedRenderer == nullptr);
  loadedRenderer = this;
  _models.clear();
  engine.init(1280, 720);
}

void Renderer::run() {
  u64 lastTick = SDL_GetTicks();

  while (!quit) {
    u64 currentTick = SDL_GetTicks();
    dt = static_cast<glm::float64>(currentTick - lastTick) / 1000.f;
    lastTick = currentTick;

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT) {
        quit = true;
      }
      if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_Q) {
        quit = true;
      }
      if (event.type == SDL_EVENT_WINDOW_RESIZED ||
          event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
        engine.request_resize();
      }
      if (event.type == SDL_EVENT_MOUSE_MOTION && (event.motion.state & SDL_BUTTON_RMASK)) {
        camera.rotate(event.motion.xrel, event.motion.yrel);
      }
    }

    handle_movement();
    engine.draw_frame(&_models, camera);
  }
}

void Renderer::handle_movement() {
  const bool *keys = SDL_GetKeyboardState(nullptr);
  glm::vec3 moveDir(0.0f);

  if (keys[SDL_SCANCODE_W])
    moveDir.z += 1.0f;
  if (keys[SDL_SCANCODE_S])
    moveDir.z -= 1.0f;
  if (keys[SDL_SCANCODE_D])
    moveDir.x += 1.0f;
  if (keys[SDL_SCANCODE_A])
    moveDir.x -= 1.0f;
  if (keys[SDL_SCANCODE_SPACE])
    moveDir.y += 1.0f;
  if (keys[SDL_SCANCODE_LCTRL])
    moveDir.y -= 1.0f;

  if (glm::length(moveDir) > 0.0f) {
    camera.move(glm::normalize(moveDir), dt);
  }
}

void Renderer::load_model(const std::filesystem::path filePath) {
  CpuModelData model = loader.load_model(filePath);
  if (model.meshes.empty() || model.vertices.empty() || model.indices.empty()) {
    fmt::print("Failed to load model or empty model so discarding\n");
    return;
  }

  GpuMeshBuffers buffers = engine.upload_model(model.vertices, model.indices);

  DrawData model_data = {
      .model = glm::mat4(1.0f),
      .meshBuffers = buffers,
      .meshes = std::move(model.meshes),
  };
  _models[filePath.string()] = std::move(model_data);
}
