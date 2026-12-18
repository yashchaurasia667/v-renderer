#include "loader.h"
#include <cassert>
#include <fmt/core.h>

#include <fastgltf/math.hpp>
#include <fastgltf/parser.hpp>
#include <fastgltf/tools.hpp>

CpuModelData Loader::load_model(const std::filesystem::path &filePath) {
  auto data = fastgltf::GltfDataBuffer::FromPath(filePath);
  if (data.error() != fastgltf::Error::None) {
    show_error("Failed to load Model file");
    return CpuModelData{};
  }

  auto asset = _parser.loadGltf(data.get(), filePath.parent_path(),
                                fastgltf::Options::LoadExternalBuffers);
  if (auto error = asset.error(); error != fastgltf::Error::None) {
    show_error("Some error occurred while reading the buffer, parsing JSON or "
               "validating data");
    return CpuModelData{};
  }

  CpuModelData model_data;

  for (auto &mesh : asset->meshes) {
    MeshData mesh_data;
    mesh_data.name = mesh.name;
    mesh_data.startIndex = model_data.indices.size();

    for (auto &primitive : mesh.primitives) {
      auto pos_attr = primitive.findAttribute("POSITION");
      auto norm_attr = primitive.findAttribute("NORMAL");
      if (pos_attr == primitive.attributes.end() ||
          norm_attr == primitive.attributes.end())
        continue;

      const auto &posAccessor = asset.get().accessors[pos_attr->accessorIndex];
      const auto &normAccessor =
          asset.get().accessors[norm_attr->accessorIndex];
      u32 baseVertex = model_data.vertices.size();
      model_data.vertices.resize(baseVertex + posAccessor.count);

      fastgltf::iterateAccessorWithIndex<fastgltf::math::fvec3>(
          asset.get(), posAccessor, [&](fastgltf::math::fvec3 v, size_t idx) {
            model_data.vertices[baseVertex + idx].pos[0] = v.x();
            model_data.vertices[baseVertex + idx].pos[1] = v.y();
            model_data.vertices[baseVertex + idx].pos[2] = v.z();
          });
      fastgltf::iterateAccessorWithIndex<fastgltf::math::fvec3>(
          asset.get(), normAccessor, [&](fastgltf::math::fvec3 n, size_t idx) {
            model_data.vertices[baseVertex + idx].normal[0] = n.x();
            model_data.vertices[baseVertex + idx].normal[1] = n.y();
            model_data.vertices[baseVertex + idx].normal[2] = n.z();
          });

      if (primitive.indicesAccessor.has_value()) {
        const auto &indexAccessor =
            asset->accessors[primitive.indicesAccessor.value()];
        fastgltf::iterateAccessor<u32>(
            asset.get(), indexAccessor, [&](u32 index) {
              model_data.indices.push_back(index + baseVertex);
            });
      }
    }
    mesh_data.indexCount = model_data.indices.size() - mesh_data.startIndex;
    model_data.meshes.push_back(std::move(mesh_data));
  }
  return model_data;
}
