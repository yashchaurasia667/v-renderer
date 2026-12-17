#pragma once
#include <core/types.h>

#include <filesystem>
#include <string>
#include <vector>

#include <fastgltf/core.hpp>
#include <fastgltf/types.hpp>

struct MeshData {
  std::string name;
  u32 startIndex;
  u32 indexCount;
};

struct ModelData {
  GpuMeshBuffers meshBuffers;
  std::vector<MeshData> meshes;
};

class Loader {
public:
  bool _isInitialized{false};

  Loader();
  // ~Loader();
  static Loader &get();
  bool load_model(const std::filesystem::path filePath);

private:
  fastgltf::Parser _parser;
  std::unordered_map<std::string, ModelData> _models;
};
