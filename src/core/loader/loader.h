#pragma once
#include <core/types.h>
#include <filesystem>

#include <fastgltf/core.hpp>
#include <fastgltf/types.hpp>

struct MikkUserData {
  std::vector<Vertex> *vertices;
};

class Loader {
public:
  CpuModelData load_model(const std::filesystem::path &filePath);

private:
  fastgltf::Parser _parser;
};
