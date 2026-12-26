#pragma once
#include <core/types.h>
#include <vector>

#include <glm/ext/matrix_float4x4.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

class Scene {
 public:
  glm::mat4 compute_local_matrix(const Node &node) {
    glm::mat4 t = glm::translate(glm::mat4(1.f), node.translation);
    glm::mat4 r = glm::mat4_cast(node.rotation);
    glm::mat4 s = glm::scale(glm::mat4(1.f), node.scale);
    return t * r * s;
  }

  void update_world_transforms(const CpuModelData &model, i32 nodeIdx, const glm::mat4 &parentWorld) {
    const Node &node = model.nodes[nodeIdx];
    glm::mat4 local = compute_local_matrix(node);
    glm::mat4 world = parentWorld * local;

    worldMatrices[nodeIdx] = world;

    for (i32 childIdx : node.children) {
      update_world_transforms(model, childIdx, world);
    }
  }

  void build(const CpuModelData &model) {
    worldMatrices.resize(model.nodes.size());
    for (i32 rootIdx : model.rootNodes) {
      update_world_transforms(model, rootIdx, glm::mat4(1.f));
    }
  }

 private:
  std::vector<glm::mat4> worldMatrices{};
};
