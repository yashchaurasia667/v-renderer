#pragma once
#include <core/types.h>

#include <filesystem>
#include <string>

#include <fastgltf/core.hpp>
#include <fastgltf/types.hpp>

class Loader {
public:
  bool _isInitialized{false};

  Loader();
  // ~Loader();
  static Loader &get();
  bool load_model(const std::filesystem::path filePath);
  const ModelData* get_model(const std::filesystem::path filePath);

private:
  fastgltf::Parser _parser;
  std::unordered_map<std::string, ModelData> _models;
};
