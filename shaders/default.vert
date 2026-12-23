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
layout(location = 3) out vec3 worldPos;

void main() {
  vec4 worldPosition = pc.model * vec4(aPos, 1.0f);
  normal = normalize(mat3(pc.model) * aNorm);
  uv = aUv;
  selected = pc.selected;
  worldPos = worldPosition.xyz;

  gl_Position = sc.viewProj * worldPosition;
}
