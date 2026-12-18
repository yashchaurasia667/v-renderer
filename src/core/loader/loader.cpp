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
  std::vector<Vertex> vertices;
  std::vector<u32> indices;

  for (auto &mesh : asset->meshes) {
    MeshData mesh_data;
    mesh_data.name = mesh.name;
    mesh_data.startIndex = indices.size();

    for (auto &primitive : mesh.primitives) {
      auto pos_attr = primitive.findAttribute("POSITION");
      auto norm_attr = primitive.findAttribute("NORMAL");
      if (pos_attr == primitive.attributes.end() ||
          norm_attr == primitive.attributes.end())
        continue;

      const auto &posAccessor = asset.get().accessors[pos_attr->accessorIndex];
      const auto &normAccessor = asset.get().accessors[norm_attr->accessorIndex];
      u32 baseVertex = vertices.size();
      vertices.resize(baseVertex + posAccessor.count);

      fastgltf::iterateAccessorWithIndex<fastgltf::math::fvec3>(asset.get(), posAccessor, [&](fastgltf::math::fvec3 v, size_t idx) {
          vertices[baseVertex + idx].pos[0] = v.x();
          vertices[baseVertex + idx].pos[1] = v.y();
          vertices[baseVertex + idx].pos[2] = v.z();
      });
      fastgltf::iterateAccessorWithIndex<fastgltf::math::fvec3>(asset.get(), normAccessor, [&](fastgltf::math::fvec3 n, size_t idx) {
          vertices[baseVertex + idx].normal[0] = n.x();
          vertices[baseVertex + idx].normal[1] = n.y();
          vertices[baseVertex + idx].normal[2] = n.z();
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

const ModelData *Loader::get_model(const std::filesystem::path filePath) {
  return &_models[filePath.string()];
}
