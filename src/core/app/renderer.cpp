#include "renderer.h"
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_vulkan.h"

#include <cassert>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fmt/core.h>
#include <limits>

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

  i32 hit_index = -1;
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
      if (!ImGui::GetIO().WantCaptureMouse) {
        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) {
          hit_index = cast_ray(event.button.x, event.button.y);
          // fmt::print("{}\n", hit_index);
        }
        if (event.type == SDL_EVENT_MOUSE_MOTION && (event.motion.state & SDL_BUTTON_RMASK)) {
          camera.rotate(event.motion.xrel, event.motion.yrel);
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
        load_model(std::filesystem::path(path));
        _models.back().model = glm::translate(glm::mat4(1.0f), pos) * _models.back().model;
      }

      // camera stuff
      ImGui::InputFloat("camera speed", &camera.speed);
      ImGui::SliderFloat("near", &camera.nearPlane, 0.00001f, 0.1f);
      ImGui::SliderFloat("far", &camera.farPlane, 10.f, 1000.f);
      ImGui::End();
    }
    ImGui::Render();

    if (!ImGui::GetIO().WantCaptureKeyboard) {
      handle_movement();
    }
    engine.draw_frame(&_models, camera, hit_index);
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
  fmt::print(
    "vertices: {}\nindices: {}\nmeshes: {}\n", model.vertices.size(), model.indices.size(), model.meshes.size()
  );
  if (model.meshes.empty() || model.vertices.empty() || model.indices.empty()) {
    fmt::print("Failed to load model or empty model at: \n", filePath.string());
    return;
  }

  glm::vec3 aabb_min(std::numeric_limits<f32>::max());
  glm::vec3 aabb_max(std::numeric_limits<f32>::lowest());
  for (auto &v : model.vertices) {
    aabb_min = glm::min(aabb_min, glm::vec3(v.pos[0], v.pos[2], v.pos[2]));
    aabb_max = glm::max(aabb_max, glm::vec3(v.pos[0], v.pos[2], v.pos[2]));
  }

  GpuMeshBuffers buffers = engine.upload_model(model.vertices, model.indices);
  DrawData model_data = {
    .path = filePath.string(),
    .model = glm::mat4(1.f),
    // .model = glm::rotate(glm::mat4(1.0f), glm::radians(90.f), glm::vec3(1.f, 0.f, 0.f)),

    .nodes = std::move(model.nodes),
    .rootNodes = std::move(model.rootNodes),

    .meshBuffers = buffers,
    .meshes = std::move(model.meshes),

    .aabbMin = aabb_min,
    .aabbMax = aabb_max,
  };

  model_data.textures.reserve(model.images.size());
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
    AllocatedBuffer buf = engine.create_material_buffer();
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
      mat.baseColorSamplerIndex >= 0 ? engine.get_or_create_sampler(model.samplers[mat.baseColorSamplerIndex])
                                     : VK_NULL_HANDLE,
      mat.metallicRoughnessSamplerIndex >= 0
        ? engine.get_or_create_sampler(model.samplers[mat.metallicRoughnessSamplerIndex])
        : VK_NULL_HANDLE,
      mat.normalMapSamplerIndex >= 0 ? engine.get_or_create_sampler(model.samplers[mat.normalMapSamplerIndex])
                                     : VK_NULL_HANDLE,
      mat.emissiveMapSamplerIndex >= 0 ? engine.get_or_create_sampler(model.samplers[mat.emissiveMapSamplerIndex])
                                       : VK_NULL_HANDLE,
      mat.OcclusionMapSamplerIndex >= 0 ? engine.get_or_create_sampler(model.samplers[mat.OcclusionMapSamplerIndex])
                                        : VK_NULL_HANDLE,
    };

    model_data.materialSets.push_back(engine.create_material_set(views, samplers, buf.buffer));
    model_data.materialFactors.push_back(buf);
  }
  _models.push_back(model_data);
}

i32 Renderer::cast_ray(f32 x, f32 y) {
  // normalize
  i32 w, h;
  SDL_GetWindowSizeInPixels(engine.get_window(), &w, &h);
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
  f32 closest = INFINITY;
  i32 hit_index = -1;
  for (u32 i = 0; i < _models.size(); i++) {
    glm::mat4 inv_model = glm::inverse(_models[i].model);
    glm::vec3 ray_origin_local = inv_model * glm::vec4(ray_origin, 1.f);
    glm::vec3 ray_dir_local = glm::normalize(inv_model * glm::vec4(ray_dir, 0.f));

    f32 t_min = 0.0, t_max = INFINITY;
    glm::vec3 t1 = (_models[i].aabbMin - ray_origin_local) / ray_dir_local;
    glm::vec3 t2 = (_models[i].aabbMax - ray_origin_local) / ray_dir_local;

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
