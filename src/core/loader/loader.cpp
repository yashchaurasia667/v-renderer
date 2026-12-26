#include "loader.h"

#include <cassert>
#include <core/types.h>
#include <cstring>
#include <fmt/core.h>
#include <mikktspace.h>
#include <stb_image.h>
#include <unordered_map>
#include <variant>

#include <fastgltf/math.hpp>
#include <fastgltf/parser.hpp>
#include <fastgltf/tools.hpp>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>

// ------------------------
// --- helper functions ---
// ------------------------

static VkFilter extract_filter(fastgltf::Filter filter) {
  switch (filter) {
    case fastgltf::Filter::Nearest:
    case fastgltf::Filter::NearestMipMapNearest:
    case fastgltf::Filter::NearestMipMapLinear:
      return VK_FILTER_NEAREST;
    case fastgltf::Filter::Linear:
    case fastgltf::Filter::LinearMipMapNearest:
    case fastgltf::Filter::LinearMipMapLinear:
    default:
      return VK_FILTER_LINEAR;
  }
}

static VkSamplerMipmapMode extract_mipmap_mode(fastgltf::Filter filter) {
  switch (filter) {
    case fastgltf::Filter::NearestMipMapNearest:
    case fastgltf::Filter::LinearMipMapNearest:
      return VK_SAMPLER_MIPMAP_MODE_NEAREST;
    case fastgltf::Filter::NearestMipMapLinear:
    case fastgltf::Filter::LinearMipMapLinear:
    default:
      return VK_SAMPLER_MIPMAP_MODE_LINEAR;
  }
}

static VkSamplerAddressMode extract_wrap(fastgltf::Wrap wrap) {
  switch (wrap) {
    case fastgltf::Wrap::ClampToEdge:
      return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    case fastgltf::Wrap::MirroredRepeat:
      return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
    case fastgltf::Wrap::Repeat:
    default:
      return VK_SAMPLER_ADDRESS_MODE_REPEAT;
  }
}

// ------------------------
// --- vertex welding -----
// ------------------------

// hashing and comparing raw bytes is only valid while Vertex has no padding
static_assert(sizeof(Vertex) == 12 * sizeof(f32));

struct VertexHash {
  size_t operator()(const Vertex &v) const {
    const auto *bytes = reinterpret_cast<const unsigned char *>(&v);
    u64 hash = 14695981039346656037ull; // FNV-1a
    for (size_t i = 0; i < sizeof(Vertex); i++) {
      hash ^= bytes[i];
      hash *= 1099511628211ull;
    }
    return static_cast<size_t>(hash);
  }
};

struct VertexEqual {
  bool operator()(const Vertex &a, const Vertex &b) const { return std::memcmp(&a, &b, sizeof(Vertex)) == 0; }
};

// ---------------------------------
// --- mikkt callback functions ---
// ---------------------------------

static int mikk_getNumFaces(const SMikkTSpaceContext *pContext) {
  auto *data = static_cast<MikkUserData *>(pContext->m_pUserData);
  return static_cast<int>(data->vertices->size() / 3);
}

static int mikk_getNumVerticesOfFace(const SMikkTSpaceContext *pContext, const int iFace) { return 3; }

static void mikk_getPosition(const SMikkTSpaceContext *pContext, float fvPosOut[], const int iFace, const int iVert) {
  auto *data = static_cast<MikkUserData *>(pContext->m_pUserData);
  const Vertex &v = (*data->vertices)[iFace * 3 + iVert];
  fvPosOut[0] = v.pos[0];
  fvPosOut[1] = v.pos[1];
  fvPosOut[2] = v.pos[2];
}

static void mikk_getNormal(const SMikkTSpaceContext *pContext, float fvNormOut[], const int iFace, const int iVert) {
  auto *data = static_cast<MikkUserData *>(pContext->m_pUserData);
  const Vertex &v = (*data->vertices)[iFace * 3 + iVert];
  fvNormOut[0] = v.normal[0];
  fvNormOut[1] = v.normal[1];
  fvNormOut[2] = v.normal[2];
}

static void mikk_getTexCoord(const SMikkTSpaceContext *pContext, float fvTexcOut[], const int iFace, const int iVert) {
  auto *data = static_cast<MikkUserData *>(pContext->m_pUserData);
  const Vertex &v = (*data->vertices)[iFace * 3 + iVert];
  fvTexcOut[0] = v.uv[0];
  fvTexcOut[1] = v.uv[1];
}

static void mikk_setTSpaceBasic(
  const SMikkTSpaceContext *pContext, const float fvTangent[], const float fSign, const int iFace, const int iVert
) {
  auto *data = static_cast<MikkUserData *>(pContext->m_pUserData);
  Vertex &v = (*data->vertices)[iFace * 3 + iVert];
  v.tangent[0] = fvTangent[0];
  v.tangent[1] = fvTangent[1];
  v.tangent[2] = fvTangent[2];
  v.tangent[3] = fSign;
}

// ---------------------
// --- api functions ---
// ---------------------

CpuModelData Loader::load_model(const std::filesystem::path &filePath) {
  auto data = fastgltf::GltfDataBuffer::FromPath(filePath);
  if (data.error() != fastgltf::Error::None) {
    show_error("Failed to load Model file");
    return CpuModelData{};
  }
  auto asset = _parser.loadGltf(
    data.get(), filePath.parent_path(), fastgltf::Options::LoadExternalBuffers | fastgltf::Options::LoadExternalImages
  );
  if (auto error = asset.error(); error != fastgltf::Error::None) {
    show_error("Some error occurred while reading the buffer, parsing JSON or validating data");
    return CpuModelData{};
  }

  CpuModelData model_data;
  for (auto &mesh : asset->meshes) {
    std::vector<MeshData> primitives;
    for (auto &primitive : mesh.primitives) {
      MeshData mesh_data;
      mesh_data.name = mesh.name;
      mesh_data.startIndex = model_data.indices.size();

      if (primitive.materialIndex.has_value()) {
        mesh_data.materialIndex = (i32)primitive.materialIndex.value();
      }

      auto pos_attr = primitive.findAttribute("POSITION");
      auto norm_attr = primitive.findAttribute("NORMAL");
      auto uv_attr = primitive.findAttribute("TEXCOORD_0");
      auto tangent_attr = primitive.findAttribute("TANGENT");
      if (pos_attr == primitive.attributes.end() || norm_attr == primitive.attributes.end()) {
        continue;
      }

      const auto &posAccessor = asset.get().accessors[pos_attr->accessorIndex];
      const auto &normAccessor = asset.get().accessors[norm_attr->accessorIndex];
      u32 baseVertex = model_data.vertices.size();
      model_data.vertices.resize(baseVertex + posAccessor.count);

      // vertex position
      fastgltf::iterateAccessorWithIndex<fastgltf::math::fvec3>(
        asset.get(), posAccessor, [&](fastgltf::math::fvec3 v, size_t idx) {
          model_data.vertices[baseVertex + idx].pos[0] = v.x();
          model_data.vertices[baseVertex + idx].pos[1] = v.y();
          model_data.vertices[baseVertex + idx].pos[2] = v.z();
        }
      );
      // vertex normals
      fastgltf::iterateAccessorWithIndex<fastgltf::math::fvec3>(
        asset.get(), normAccessor, [&](fastgltf::math::fvec3 n, size_t idx) {
          model_data.vertices[baseVertex + idx].normal[0] = n.x();
          model_data.vertices[baseVertex + idx].normal[1] = n.y();
          model_data.vertices[baseVertex + idx].normal[2] = n.z();
        }
      );
      // vertex uv
      if (uv_attr != primitive.attributes.end()) {
        const auto &uvAccessor = asset.get().accessors[uv_attr->accessorIndex];
        fastgltf::iterateAccessorWithIndex<fastgltf::math::fvec2>(
          asset.get(), uvAccessor, [&](fastgltf::math::fvec2 v, size_t idx) {
            model_data.vertices[baseVertex + idx].uv[0] = v.x();
            model_data.vertices[baseVertex + idx].uv[1] = v.y();
          }
        );
      }

      // vertex tangent
      if (tangent_attr != primitive.attributes.end()) {
        fastgltf::iterateAccessorWithIndex<fastgltf::math::fvec4>(
          asset.get(), asset->accessors[tangent_attr->accessorIndex], [&](fastgltf::math::fvec4 v, size_t idx) {
            model_data.vertices[baseVertex + idx].tangent[0] = v.x();
            model_data.vertices[baseVertex + idx].tangent[1] = v.y();
            model_data.vertices[baseVertex + idx].tangent[2] = v.z();
            model_data.vertices[baseVertex + idx].tangent[3] = v.w();
          }
        );
      }

      // indices
      if (primitive.indicesAccessor.has_value()) {
        const auto &indexAccessor = asset->accessors[primitive.indicesAccessor.value()];
        fastgltf::iterateAccessor<u32>(asset.get(), indexAccessor, [&](u32 index) {
          model_data.indices.push_back(index + baseVertex);
        });
      }
      mesh_data.indexCount = model_data.indices.size() - mesh_data.startIndex;
      primitives.push_back(mesh_data);
    }
    model_data.meshes.push_back(primitives);
  }

  for (auto &gltf_sampler : asset->samplers) {
    Sampler sampler{};
    sampler.magFilter = extract_filter(gltf_sampler.magFilter.value_or(fastgltf::Filter::Linear));
    sampler.minFilter = extract_filter(gltf_sampler.minFilter.value_or(fastgltf::Filter::Linear));
    sampler.mipmapMode = extract_mipmap_mode(gltf_sampler.minFilter.value_or(fastgltf::Filter::LinearMipMapLinear));
    sampler.addressModeU = extract_wrap(gltf_sampler.wrapS);
    sampler.addressModeV = extract_wrap(gltf_sampler.wrapT);
    sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sampler.anisotropyEnable = VK_FALSE;
    sampler.maxAnisotropy = 8.0f;
    model_data.samplers.push_back(sampler);
  }

  for (auto &img : asset->images) {
    CpuImageData img_data{};
    int width = 0, height = 0, channels = 0;
    unsigned char *pixels = nullptr;

    std::visit(
      fastgltf::visitor{
        [&](auto &) {},
        [&](fastgltf::sources::URI &filePathSource) {
          // External image file (e.g. .png / .jpg)
          const auto fullPath =
            filePath.parent_path() / std::string(filePathSource.uri->path().begin(), filePathSource.uri->path().end());
          pixels = stbi_load(fullPath.c_str(), &width, &height, &channels, STBI_rgb_alpha);
        },
        [&](fastgltf::sources::Vector &vector) {
          // Raw bytes already in memory
          pixels = stbi_load_from_memory(
            reinterpret_cast<const stbi_uc *>(vector.bytes.data()), static_cast<int>(vector.bytes.size()), &width,
            &height, &channels, STBI_rgb_alpha
          );
        },
        [&](fastgltf::sources::BufferView &view) {
          auto &bufferView = asset->bufferViews[view.bufferViewIndex];
          auto &buffer = asset->buffers[bufferView.bufferIndex];
          std::visit(
            fastgltf::visitor{
              [&](auto &) {},
              [&](fastgltf::sources::Array &array) {
                pixels = stbi_load_from_memory(
                  reinterpret_cast<const stbi_uc *>(array.bytes.data() + bufferView.byteOffset),
                  static_cast<int>(bufferView.byteLength), &width, &height, &channels, STBI_rgb_alpha
                );
              },
              [&](fastgltf::sources::Vector &vector) {
                pixels = stbi_load_from_memory(
                  reinterpret_cast<const stbi_uc *>(vector.bytes.data() + bufferView.byteOffset),
                  static_cast<int>(bufferView.byteLength), &width, &height, &channels, STBI_rgb_alpha
                );
              },
            },
            buffer.data
          );
        },
      },
      img.data
    );

    if (pixels) {
      img_data.width = static_cast<u32>(width);
      img_data.height = static_cast<u32>(height);
      img_data.isSrgb = false;
      size_t size = static_cast<size_t>(width) * height * 4;
      img_data.pixels.assign(pixels, pixels + size);
      stbi_image_free(pixels);
    }

    model_data.images.push_back(std::move(img_data));
  }

  auto resolve_texture = [&](const auto &texture_info, i32 &out_image_idx, i32 &out_sampler_idx) {
    if (texture_info.has_value()) {
      const auto &tex = asset->textures[texture_info->textureIndex];
      if (tex.imageIndex.has_value()) out_image_idx = tex.imageIndex.value();
      if (tex.samplerIndex.has_value()) out_sampler_idx = tex.samplerIndex.value();
    }
  };

  for (auto &mat : asset->materials) {
    CpuMaterialData material_data{};
    resolve_texture(
      mat.pbrData.baseColorTexture, material_data.baseColorImageIndex, material_data.baseColorSamplerIndex
    );
    resolve_texture(
      mat.pbrData.metallicRoughnessTexture, material_data.metallicRoughnessImageIndex,
      material_data.metallicRoughnessSamplerIndex
    );
    resolve_texture(mat.normalTexture, material_data.normalMapImageIndex, material_data.normalMapSamplerIndex);
    resolve_texture(mat.emissiveTexture, material_data.emissiveMapImageIndex, material_data.emissiveMapSamplerIndex);
    resolve_texture(mat.occlusionTexture, material_data.OcclusionMapImageIndex, material_data.OcclusionMapSamplerIndex);

    if (mat.pbrData.baseColorTexture.has_value()) {
      model_data.images[material_data.baseColorImageIndex].isSrgb = true;
    }
    if (mat.emissiveTexture.has_value()) {
      model_data.images[material_data.emissiveMapImageIndex].isSrgb = true;
    }

    auto cf = mat.pbrData.baseColorFactor;
    material_data.factors.baseColorFactor = glm::vec4(cf.x(), cf.y(), cf.z(), cf.w());
    material_data.factors.emissiveFactor =
      glm::vec3(mat.emissiveFactor.x(), mat.emissiveFactor.y(), mat.emissiveFactor.z());
    material_data.factors.metallicFactor = mat.pbrData.metallicFactor;
    material_data.factors.roughnessFactor = mat.pbrData.roughnessFactor;

    model_data.materials.push_back(std::move(material_data));
  }

  // resolve tangents
  std::vector<Vertex> vertices(model_data.indices.size());
  for (u32 i = 0; i < model_data.indices.size(); i++) {
    vertices[i] = model_data.vertices[model_data.indices[i]];
  }
  MikkUserData user_data{};
  user_data.vertices = &vertices;

  SMikkTSpaceInterface iface{};
  iface.m_getNumFaces = mikk_getNumFaces;
  iface.m_getNumVerticesOfFace = mikk_getNumVerticesOfFace;
  iface.m_getPosition = mikk_getPosition;
  iface.m_getNormal = mikk_getNormal;
  iface.m_getTexCoord = mikk_getTexCoord;
  iface.m_setTSpaceBasic = mikk_setTSpaceBasic;

  SMikkTSpaceContext mikkTContext = {.m_pInterface = &iface, .m_pUserData = &user_data};
  genTangSpaceDefault(&mikkTContext);

  // weld identical corners; index count and order stay the same, so MeshData ranges remain valid
  std::unordered_map<Vertex, u32, VertexHash, VertexEqual> unique;
  std::vector<Vertex> welded;
  unique.reserve(vertices.size());
  welded.reserve(vertices.size());

  for (u32 i = 0; i < vertices.size(); i++) {
    auto [it, inserted] = unique.try_emplace(vertices[i], static_cast<u32>(welded.size()));
    if (inserted) welded.push_back(vertices[i]);
    model_data.indices[i] = it->second;
  }

  fmt::print("weld: {} source, {} flat, {} welded\n", model_data.vertices.size(), vertices.size(), welded.size());
  model_data.vertices = std::move(welded);

  // nodes hierarchy
  model_data.nodes.resize(asset->nodes.size());
  for (u32 i = 0; i < asset->nodes.size(); i++) {
    auto &node = asset->nodes[i];
    Node n{};
    n.children.assign(node.children.begin(), node.children.end());
    n.mesh = node.meshIndex.has_value() ? node.meshIndex.value() : -1;
    std::visit(
      fastgltf::visitor{
        [&](const fastgltf::TRS &trs) {
          n.translation = glm::vec3(trs.translation.x(), trs.translation.y(), trs.translation.z());
          n.rotation = glm::quat(trs.rotation.w(), trs.rotation.x(), trs.rotation.y(), trs.rotation.z());
          n.scale = glm::vec3(trs.scale.x(), trs.scale.y(), trs.scale.z());
        },
        [&](const fastgltf::math::fmat4x4 &matrix) {
          glm::mat4 m;
          memcpy(&m, matrix.data(), sizeof(glm::mat4));
          glm::vec3 skew;
          glm::vec4 perspective;
          glm::decompose(m, n.scale, n.rotation, n.translation, skew, perspective);
        },
      },
      node.transform
    );

    model_data.nodes[i] = n;
  }

  for (u32 i = 0; i < model_data.nodes.size(); i++) {
    for (i32 childIdx : model_data.nodes[i].children) {
      model_data.nodes[childIdx].parent = static_cast<i32>(i);
    }
  }

  auto &scene = asset->scenes[asset->defaultScene.value_or(0)];
  for (auto rootIdx : scene.nodeIndices) {
    model_data.rootNodes.push_back(static_cast<i32>(rootIdx));
  }

  fmt::print("\n");
  fmt::print("sampler size: {}\n", model_data.samplers.size());
  fmt::print("images size: {}\n", model_data.images.size());
  fmt::print(
    "images[0].pixels.size(): {}, width*height: {}\n", model_data.images[0].pixels.size(),
    model_data.images[0].width * model_data.images[0].height * 4
  );
  fmt::print("materials size: {}\n", model_data.materials.size());
  fmt::print("\n");

  return model_data;
}
