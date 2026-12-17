#include "loader.h"
#include <cassert>
#include <core/engine/engine.h>

#include <fastgltf/math.hpp>
#include <fastgltf/parser.hpp>
#include <fastgltf/tools.hpp>
#include <fmt/core.h>

static const char *ERROR_PREFIX = "\033[31m[ERROR]";

Loader *loadedLoader = nullptr;
Loader &Loader::get() { return *loadedLoader; }

Loader::Loader() {
  assert(loadedLoader == nullptr);
  loadedLoader = this;
}

bool Loader::load_model(const std::filesystem::path filePath) {
  auto data = fastgltf::GltfDataBuffer::FromPath(filePath);
  if (data.error() != fastgltf::Error::None) {
    fmt::print("{} Failed to load Model file\n", ERROR_PREFIX);
    return false;
  }

  auto asset = _parser.loadGltf(data.get(), filePath.parent_path(),
                                fastgltf::Options::LoadExternalBuffers);
  if (auto error = asset.error(); error != fastgltf::Error::None) {
    fmt::print("{} Some error occurred while reading the buffer, parsing JSON "
               "or validating data\n",
               ERROR_PREFIX);
    return false;
  }

  ModelData model_data;
  std::vector<f32> vertices;
  std::vector<u32> indices;

  for (auto &mesh : asset->meshes) {
    MeshData mesh_data;
    mesh_data.name = mesh.name;
    mesh_data.startIndex = indices.size();

    for (auto &primitive : mesh.primitives) {
      auto attr = primitive.findAttribute("POSITION");
      if (attr == primitive.attributes.end())
        continue;

      const auto &posAccessor = asset.get().accessors[attr->accessorIndex];
      u32 baseVertex = vertices.size() / 3;

      fastgltf::iterateAccessor<fastgltf::math::fvec3>(
          asset.get(), posAccessor, [&](fastgltf::math::fvec3 v) {
            vertices.push_back(v.x());
            vertices.push_back(v.y());
            vertices.push_back(v.z());
          });
      if (primitive.indicesAccessor.has_value()) {
        const auto &indexAccessor =
            asset->accessors[primitive.indicesAccessor.value()];
        fastgltf::iterateAccessor<u32>(
            asset.get(), indexAccessor,
            [&](u32 index) { indices.push_back(index + baseVertex); });
      }
    }
    mesh_data.indexCount = indices.size() - mesh_data.startIndex;
    model_data.meshes.push_back(std::move(mesh_data));
  }
  if (!vertices.empty() && !indices.empty()) {
    model_data.meshBuffers = Engine::get().upload_model(vertices, indices);
  }
  _models[filePath.string()] = std::move(model_data);

  return true;
}
