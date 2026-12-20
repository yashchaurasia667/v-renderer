#include "renderer.h"
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_vulkan.h"

#include <cassert>
#include <filesystem>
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
      ImGui_ImplSDL3_ProcessEvent(&event);
      if (event.type == SDL_EVENT_QUIT) {
        quit = true;
      }
      if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_Q) {
        quit = true;
      }
      if (event.type == SDL_EVENT_WINDOW_RESIZED || event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
        engine.request_resize();
      }
      if (
        event.type == SDL_EVENT_MOUSE_MOTION && (event.motion.state & SDL_BUTTON_RMASK) &&
        !ImGui::GetIO().WantCaptureMouse
      ) {
        camera.rotate(event.motion.xrel, event.motion.yrel);
      }
    }

    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    {
      static char path[1024] = {};
      static glm::vec3 pos = glm::vec3(1.0f);

      ImGui::Begin("Add Models");
      ImGui::InputText("path ", path, 1024);
      ImGui::InputFloat("x", &pos.x);
      ImGui::InputFloat("y", &pos.y);
      ImGui::InputFloat("z", &pos.z);
      if (ImGui::Button("Add Model")) {
        load_model(std::filesystem::path(path));
        _models.back().model = glm::translate(_models.back().model, pos);
      }
      ImGui::End();
    }
    ImGui::Render();

    if (!ImGui::GetIO().WantCaptureKeyboard) {
      handle_movement();
    }
    engine.draw_frame(&_models, camera);
  }
}

void Renderer::handle_movement() {
  const bool *keys = SDL_GetKeyboardState(nullptr);
  glm::vec3 moveDir(0.0f);

  if (keys[SDL_SCANCODE_W]) moveDir.z += 1.0f;
  if (keys[SDL_SCANCODE_S]) moveDir.z -= 1.0f;
  if (keys[SDL_SCANCODE_D]) moveDir.x += 1.0f;
  if (keys[SDL_SCANCODE_A]) moveDir.x -= 1.0f;
  if (keys[SDL_SCANCODE_SPACE]) moveDir.y += 1.0f;
  if (keys[SDL_SCANCODE_LCTRL]) moveDir.y -= 1.0f;

  if (glm::length(moveDir) > 0.0f) {
    camera.move(glm::normalize(moveDir), dt);
  }
}

void Renderer::load_model(const std::filesystem::path &filePath) {
  CpuModelData model = loader.load_model(filePath);
  if (model.meshes.empty() || model.vertices.empty() || model.indices.empty()) {
    fmt::print("Failed to load model or empty model at: \n", filePath.string());
    return;
  }

  GpuMeshBuffers buffers = engine.upload_model(model.vertices, model.indices);
  DrawData model_data = {
    .model = glm::mat4(1.0f),
    .meshBuffers = buffers,
    .meshes = std::move(model.meshes),
  };
  for (auto &img : model.images) {
    Texture texture = engine.upload_texture(img);
    model_data.textures.push_back(texture);
  }

  for (auto &sampler : model.samplers) {
    engine.get_or_create_sampler(sampler);
  }

  model_data.materialSets.reserve(model.materials.size());
  for (const auto &mat : model.materials) {
    if (mat.baseColorImageIndex < 0 || mat.baseColorSamplerIndex < 0) {
      model_data.materialSets.push_back(VK_NULL_HANDLE);
      continue;
    }

    VkImageView view = model_data.textures[mat.baseColorImageIndex].imageView;
    VkSampler sampler = engine.get_or_create_sampler(model.samplers[mat.baseColorSamplerIndex]);

    model_data.materialSets.push_back(engine.create_material_set(view, sampler));
  }
  _models.push_back(model_data);
}
