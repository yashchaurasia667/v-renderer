#version 460

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNorm;

layout(set = 0, binding = 0) uniform SceneData {
  mat4 view, proj, viewProj;
  vec3 cameraPos;
  float _pad;
} sc;
layout(push_constant) uniform PushConstants {
  mat4 model;
} pc;

layout(location = 0) out vec3 normal;

void main() {
  gl_Position = sc.viewProj * pc.model * vec4(aPos.x, aPos.y, aPos.z, 1.0f);
  normal = mat3(pc.model) * aNorm;
}
