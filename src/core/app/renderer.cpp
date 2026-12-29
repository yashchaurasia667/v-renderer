#include "renderer.h"

#include <cassert>
#include <limits>

#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_vulkan.h"

#include <filesystem>
#include <fmt/core.h>

Renderer *loadedRenderer = nullptr;

Renderer &Renderer::get() {
  assert(loadedRenderer != nullptr);
  return *loadedRenderer;
}

Renderer::~Renderer() {
  _quit = true;
  _load_cv.notify_all();

  if (_model_loader.joinable()) {
    _model_loader.join();
  }

  loadedRenderer = nullptr;
}

Renderer::Renderer() {
  assert(loadedRenderer == nullptr);
  loadedRenderer = this;

  _engine.init(1280, 720);
  _model_loader = std::thread(&Renderer::load_model_async, this);
}

void Renderer::run() {
  u64 lastTick = SDL_GetTicks();

  i32 hit_index = -1;
  while (!_quit) {
    u64 currentTick = SDL_GetTicks();
    _dt = static_cast<glm::float64>(currentTick - lastTick) / 1000.f;
    lastTick = currentTick;

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      ImGui_ImplSDL3_ProcessEvent(&event);
      if (event.type == SDL_EVENT_QUIT) {
        _quit = true;
      }
      if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_Q) {
        _quit = true;
      }
      if (event.type == SDL_EVENT_WINDOW_RESIZED || event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
        _engine.request_resize();
      }
      if (!ImGui::GetIO().WantCaptureMouse) {
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
          hit_index = _scene.cast_ray(_engine.get_window(), event.button.x, event.button.y);
          // fmt::print("{}\n", hit_index);
        }
        if (event.type == SDL_EVENT_MOUSE_MOTION && (event.motion.state & SDL_BUTTON_RMASK)) {
          _scene.camera.rotate(event.motion.xrel, event.motion.yrel);
        }
      }
    }

    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    {
      static char path[1024] = "./assets/DamagedHelmet.glb";
      static glm::vec3 pos = glm::vec3(0.0f);

      ImGui::Begin("Add Models");
      ImGui::InputText("path ", path, 1024);
      ImGui::InputFloat("x", &pos.x);
      ImGui::InputFloat("y", &pos.y);
      ImGui::InputFloat("z", &pos.z);
      if (ImGui::Button("Add Model")) {
        std::lock_guard<std::mutex> lock(_to_load_mutex);
        _to_load.push({path, pos});
        _load_cv.notify_one();
        // load_model(std::filesystem::path(path));
        // _scene.models.back().model = glm::translate(glm::mat4(1.0f), pos) * _scene.models.back().model;
      }

      // camera stuff
      ImGui::InputFloat("camera speed", &_scene.camera.speed);
      ImGui::SliderFloat("near", &_scene.camera.nearPlane, 0.00001f, 0.1f);
      ImGui::SliderFloat("far", &_scene.camera.farPlane, 10.f, 1000.f);
      ImGui::End();
    }
    {
      static Light light{};
      ImGui::Begin("Lighting");

      ImGui::Checkbox("environment reflections", &_scene.environment_reflections);
      ImGui::SliderFloat("reflection intensity", &_scene.reflection_intensity, 0.f, 1.f);

      if (ImGui::CollapsingHeader("directional light")) {
        ImGui::SliderFloat("x", &_scene.directionalLight.x, -1.f, 1.f);
        ImGui::SliderFloat("y", &_scene.directionalLight.y, -1.f, 1.f);
        ImGui::SliderFloat("z", &_scene.directionalLight.z, -1.f, 1.f);
        ImGui::SliderFloat("intensity", &_scene.directionalLightIntensity, 0.f, 10.f);
      }

      if (ImGui::CollapsingHeader("Add lights")) {
        if (ImGui::RadioButton("Point", reinterpret_cast<i32 *>(&light.type), static_cast<int>(LIGHT_TYPE::POINT))) {
        }
        ImGui::SameLine();
        if (ImGui::RadioButton("Spot", reinterpret_cast<i32 *>(&light.type), static_cast<int>(LIGHT_TYPE::SPOT))) {
        }

        if (light.type == LIGHT_TYPE::SPOT) {
          ImGui::Text("direction");
          ImGui::SliderFloat("dx", &light.direction.x, -1.f, 1.f);
          ImGui::SliderFloat("dy", &light.direction.y, -1.f, 1.f);
          ImGui::SliderFloat("dz", &light.direction.z, -1.f, 1.f);
        }

        ImGui::Text("position");
        ImGui::InputFloat("px", &light.position.x);
        ImGui::InputFloat("py", &light.position.y);
        ImGui::InputFloat("pz", &light.position.z);

        ImGui::InputFloat("brightness", &light.brightness);
        ImGui::ColorEdit3("color", &light.color.r, ImGuiColorEditFlags_HDR | ImGuiColorEditFlags_Float);
        if (ImGui::Button("Add Light")) {
          _scene.add_light(light);
        }
      }
      ImGui::End();
    }
    ImGui::Render();

    if (!ImGui::GetIO().WantCaptureKeyboard) {
      handle_movement();
    }
    process_loaded_models();
    _engine.draw_frame(_scene, hit_index);
  }
}

void Renderer::handle_movement() {
  const bool *keys = SDL_GetKeyboardState(nullptr);
  glm::vec3 moveDir(0.0f);

  if (keys[SDL_SCANCODE_W]) {
    moveDir.z += 1.0f;
  }
  if (keys[SDL_SCANCODE_S]) {
    moveDir.z -= 1.0f;
  }
  if (keys[SDL_SCANCODE_D]) {
    moveDir.x += 1.0f;
  }
  if (keys[SDL_SCANCODE_A]) {
    moveDir.x -= 1.0f;
  }
  if (keys[SDL_SCANCODE_SPACE]) {
    moveDir.y += 1.0f;
  }
  if (keys[SDL_SCANCODE_LCTRL]) {
    moveDir.y -= 1.0f;
  }

  if (glm::length(moveDir) > 0.0f) {
    _scene.camera.move(glm::normalize(moveDir), _dt);
  }
}

CpuModelData Renderer::load_model_from_file(const std::filesystem::path &filePath) {
  CpuModelData model = _loader.load_model(filePath);
  fmt::print(
    "vertices: {}\nindices: {}\nmeshes: {}\n", model.vertices.size(), model.indices.size(), model.meshes.size()
  );
  if (model.meshes.empty() || model.vertices.empty() || model.indices.empty()) {
    fmt::print("Failed to load model or empty model at: {}\n", filePath.string());
    return CpuModelData{};
  }
  return model;
}

void Renderer::process_loaded_models() {
  std::queue<LoadedModel> completed;
  {
    std::lock_guard<std::mutex> lock(_to_upload_mutex);
    completed.swap(_to_upload);
  }

  while (!completed.empty()) {
    LoadedModel loaded = std::move(completed.front());
    completed.pop();

    auto &model = loaded.data;
    auto &pos = loaded.pos;

    // TODO: fix this to calculate aabb after applying the transformations
    glm::vec3 aabb_min(std::numeric_limits<f32>::max());
    glm::vec3 aabb_max(std::numeric_limits<f32>::lowest());
    for (auto &v : model.vertices) {
      aabb_min = glm::min(aabb_min, glm::vec3(v.pos[0], v.pos[1], v.pos[2]));
      aabb_max = glm::max(aabb_max, glm::vec3(v.pos[0], v.pos[1], v.pos[2]));
    }

    GpuMeshBuffers buffers = _engine.upload_model(model.vertices, model.indices);
    DrawData model_data = {
      // .path = filePath.string(),
      .model = glm::translate(glm::mat4(1.f), pos),
      .nodes = model.nodes,
      .rootNodes = model.rootNodes,
      .meshBuffers = buffers,
      .meshes = model.meshes,
      .aabbMin = aabb_min,
      .aabbMax = aabb_max,
    };

    model_data.textures.reserve(model.images.size());
    for (auto &img : model.images) {
      Texture texture = _engine.upload_texture(img);
      model_data.textures.push_back(texture);
    }

    for (auto &sampler : model.samplers) {
      _engine.get_or_create_sampler(sampler);
    }

    model_data.materialSets.reserve(model.materials.size());
    for (const auto &mat : model.materials) {
      if (mat.baseColorImageIndex < 0 || mat.baseColorSamplerIndex < 0) {
        model_data.materialSets.push_back(VK_NULL_HANDLE);
        continue;
      }
      AllocatedBuffer buf = _engine.create_material_buffer();
      memcpy(buf.alloc_info.pMappedData, &mat.factors, sizeof(MaterialFactors));

      // VkImageView view = model_data.textures[mat.baseColorImageIndex].imageView;
      // VkSampler sampler = engine.get_or_create_sampler(model.samplers[mat.baseColorSamplerIndex]);

      std::array<VkImageView, 5> views = {
        mat.baseColorImageIndex >= 0 ? model_data.textures[mat.baseColorImageIndex].imageView : VK_NULL_HANDLE,
        mat.metallicRoughnessImageIndex >= 0 ? model_data.textures[mat.metallicRoughnessImageIndex].imageView
                                             : VK_NULL_HANDLE,
        mat.normalMapImageIndex >= 0 ? model_data.textures[mat.normalMapImageIndex].imageView : VK_NULL_HANDLE,
        mat.emissiveMapImageIndex >= 0 ? model_data.textures[mat.emissiveMapImageIndex].imageView : VK_NULL_HANDLE,
        mat.OcclusionMapImageIndex >= 0 ? model_data.textures[mat.OcclusionMapImageIndex].imageView : VK_NULL_HANDLE,
      };

      std::array<VkSampler, 5> samplers = {
        mat.baseColorSamplerIndex >= 0 ? _engine.get_or_create_sampler(model.samplers[mat.baseColorSamplerIndex])
                                       : VK_NULL_HANDLE,
        mat.metallicRoughnessSamplerIndex >= 0
          ? _engine.get_or_create_sampler(model.samplers[mat.metallicRoughnessSamplerIndex])
          : VK_NULL_HANDLE,
        mat.normalMapSamplerIndex >= 0 ? _engine.get_or_create_sampler(model.samplers[mat.normalMapSamplerIndex])
                                       : VK_NULL_HANDLE,
        mat.emissiveMapSamplerIndex >= 0 ? _engine.get_or_create_sampler(model.samplers[mat.emissiveMapSamplerIndex])
                                         : VK_NULL_HANDLE,
        mat.OcclusionMapSamplerIndex >= 0 ? _engine.get_or_create_sampler(model.samplers[mat.OcclusionMapSamplerIndex])
                                          : VK_NULL_HANDLE,
      };

      model_data.materialSets.push_back(_engine.create_material_set(views, samplers, buf.buffer));
      model_data.materialFactors.push_back(buf);
    }
    _scene.models.push_back(std::move(model_data));
  }
}

void Renderer::load_model_async() {
  while (true) {
    ModelToLoad request;
    {
      std::unique_lock<std::mutex> lock(_to_load_mutex);
      _load_cv.wait(lock, [this] { return _quit || !_to_load.empty(); });

      if (_quit && _to_load.empty()) {
        break;
      }

      request = std::move(_to_load.front());
      _to_load.pop();
    }

    CpuModelData data = load_model_from_file(request.path);
    {
      std::lock_guard<std::mutex> lock(_to_upload_mutex);
      _to_upload.push({std::move(data), request.pos});
    }
  }
}
