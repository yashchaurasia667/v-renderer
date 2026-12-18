#pragma once

#include <cstdint>
#include <vector>

#include <fmt/core.h>
#include <vma/vk_mem_alloc.h>
#include <vulkan/vk_enum_string_helper.h>
#include <vulkan/vulkan.h>

#define VK_CHECK(x)                                                            \
  do {                                                                         \
    VkResult err = x;                                                          \
    if (err) {                                                                 \
      fmt::print("Detected Vulkan Error: {}", string_VkResult(err));           \
      abort();                                                                 \
    }                                                                          \
  } while (0);

typedef uint32_t u32;
typedef uint16_t u16;
typedef int32_t i32;
typedef int16_t i16;
typedef float f32;

struct AllocatedImage {
  VkImage image{};
  VkImageView imageView{};
  VkFormat imageFormat{};
  VkExtent2D imageExtent{};
  VmaAllocation allocation{};
};

struct AllocatedBuffer {
  VkBuffer buffer;
  VmaAllocation allocation;
  VmaAllocationInfo alloc_info;
};

struct GpuMeshBuffers {
  AllocatedBuffer vertexBuffer;
  AllocatedBuffer indexBuffer;
};

// move back to loader later (after making app)
struct MeshData {
  std::string name;
  u32 startIndex;
  u32 indexCount;
};

struct ModelData {
  GpuMeshBuffers meshBuffers;
  std::vector<MeshData> meshes;
};

struct Vertex {
  f32 pos[3];
  f32 normal[3];
};
