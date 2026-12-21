#version 460

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNorm;
layout(location = 2) in vec2 aUv;

layout(set = 0, binding = 0) uniform SceneData {
  mat4 view, proj, viewProj;
  vec3 cameraPos;
  float _pad;
} sc;
layout(push_constant) uniform PushConstants {
  mat4 model;
  float selected;
} pc;

layout(location = 0) out vec3 normal;
layout(location = 1) out vec2 uv;
layout(location = 2) flat out float selected;

void main() {
  gl_Position = sc.viewProj * pc.model * vec4(aPos.x, aPos.y, aPos.z, 1.0f);
  normal = mat3(pc.model) * aNorm;
  uv = aUv;
  selected = pc.selected;
}
