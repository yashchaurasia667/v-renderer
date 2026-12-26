#pragma once

#include "fastgltf/types.hpp"
#include "glm/fwd.hpp"
#include <cstdint>
#include <vector>

#include <fmt/core.h>
#include <fmt/format.h>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/gtc/quaternion.hpp>

#include <vma/vk_mem_alloc.h>
#include <vulkan/vk_enum_string_helper.h>
#include <vulkan/vulkan.h>

#define VK_CHECK(x)                                                                                                    \
  do {                                                                                                                 \
    VkResult err = x;                                                                                                  \
    if (err) {                                                                                                         \
      fmt::print("Detected Vulkan Error: {}", string_VkResult(err));                                                   \
      abort();                                                                                                         \
    }                                                                                                                  \
  } while (0);

typedef uint64_t u64;
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;
typedef int32_t i32;
typedef int16_t i16;
typedef float f32;

template <typename... Args> inline void show_error(fmt::format_string<Args...> fmt_str, Args &&...args) {
  fmt::print("\033[31m[ERROR]\033[0m {}\n", fmt::format(fmt_str, std::forward<Args>(args)...));
}

struct AllocatedImage {
  VkImage image{};
  VkImageView imageView{};
  VkFormat imageFormat{};
  VkExtent2D imageExtent{};
  VmaAllocation allocation{};
};

struct AllocatedBuffer {
  VkBuffer buffer{};
  VmaAllocation allocation{};
  VmaAllocationInfo alloc_info{};
};

struct Node {
  i32 parent{-1}, mesh{-1};
  std::vector<i32> children{};
  glm::vec3 translation{0.0}, scale{1.0};
  glm::quat rotation{1.f, 0.f, 0.f, 0.f};
};

struct GpuMeshBuffers {
  AllocatedBuffer vertexBuffer{};
  AllocatedBuffer indexBuffer{};
};

struct Vertex {
  f32 pos[3];
  f32 normal[3];
  f32 uv[2];
  f32 tangent[4];
};

struct Texture : AllocatedImage {
  VmaAllocationInfo alloc_info{};
};

struct Sampler {
  VkFilter magFilter{}, minFilter{};
  VkSamplerMipmapMode mipmapMode{};
  VkSamplerAddressMode addressModeU{}, addressModeV{}, addressModeW{};
  u32 anisotropyEnable{};
  f32 maxAnisotropy{};

  auto operator<=>(const Sampler &) const = default;
};

struct MeshData {
  std::string name{};
  u32 startIndex{0};
  u32 indexCount{0};
  i32 materialIndex{-1};
};

struct CpuImageData {
  std::vector<u8> pixels;
  u32 width, height;
  bool isSrgb;
};

struct MaterialFactors {
  glm::vec4 baseColorFactor{1.f};
  glm::vec3 emissiveFactor{0.f};
  float metallicFactor{1.f};
  float roughnessFactor{1.f};
  float _pad[3]{}; // std140 alignment padding
};

struct CpuMaterialData {
  i32 baseColorImageIndex{-1}, baseColorSamplerIndex{-1};
  i32 metallicRoughnessImageIndex{-1}, metallicRoughnessSamplerIndex{-1};
  i32 normalMapImageIndex{-1}, normalMapSamplerIndex{-1};
  i32 emissiveMapImageIndex{-1}, emissiveMapSamplerIndex{-1};
  i32 OcclusionMapImageIndex{-1}, OcclusionMapSamplerIndex{-1};
  MaterialFactors factors;
};

struct CpuModelData {
  std::vector<Vertex> vertices{};
  std::vector<u32> indices{};
  std::vector<std::vector<MeshData>> meshes{};

  std::vector<Node> nodes{};
  std::vector<i32> rootNodes{};

  std::vector<CpuImageData> images{};
  std::vector<Sampler> samplers{};
  std::vector<CpuMaterialData> materials{};
};

struct DrawData {
  std::string path;
  glm::mat4 model{};

  std::vector<Node> nodes{};
  std::vector<i32> rootNodes{};

  GpuMeshBuffers meshBuffers{};
  std::vector<std::vector<MeshData>> meshes{};
  // std::vector<MeshData> meshes{};
  std::vector<Texture> textures;

  std::vector<VkDescriptorSet> materialSets;
  std::vector<AllocatedBuffer> materialFactors;

  glm::vec3 aabbMin{};
  glm::vec3 aabbMax{};
};
