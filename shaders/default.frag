#version 460

layout(location = 0) in vec3 normal;
layout(location = 1) in vec2 uv;
layout(location = 2) flat in float selected;
layout(location = 3) in vec3 worldPos;

layout(set = 0, binding = 0) uniform SceneData {
  mat4 view;
  mat4 proj;
  mat4 viewProj;
  vec3 cameraPos;
  float _pad;
} sc;

layout(set = 1, binding = 0) uniform sampler2D albedoMap;
layout(set = 1, binding = 1) uniform sampler2D metallicRoughnessMap;
layout(set = 1, binding = 2) uniform sampler2D normalMap;
layout(set = 1, binding = 3) uniform sampler2D emissiveMap;
layout(set = 1, binding = 4) uniform sampler2D occlusionMap;

layout(set = 1, binding = 5) uniform MaterialFactors {
  vec4 baseColorFactor;
  vec3 emissiveFactor;
  float metallicFactor;
  float roughnessFactor;
  float _pad[3];
} mat;

layout(location = 0) out vec4 FragColor;

const vec4 selected_color = vec4(0.85, 0.48, 0.22, 1.0);
void main() {
  vec4 baseColor = texture(albedoMap, uv) * mat.baseColorFactor;
  if (baseColor.a <= 0.05) discard; // for transparency (kinda fake tho)

  FragColor = baseColor;
  if (selected > 0.5) {
    FragColor = mix(baseColor, selected_color, 0.3);
  }
}
