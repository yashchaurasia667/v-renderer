#version 460

layout(location = 0) in vec3 normal;
layout(location = 1) in vec2 uv;
layout(location = 2) flat in float selected;
layout(location = 3) in vec3 worldPos;
layout(location = 4) in mat3 tbn;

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

const vec3 light_color = vec3(1.0);
const vec3 L = normalize(vec3(1.0, 2.0, 1.0));
const vec4 selected_color = vec4(0.85, 0.48, 0.22, 1.0);

void main() {
  vec4 baseColor = texture(albedoMap, uv) * mat.baseColorFactor;
  if (baseColor.a <= 0.05) discard; // for transparency (kinda fake tho)

  vec3 viewDir = normalize(sc.cameraPos - worldPos);
  vec3 halfWay = normalize(L + viewDir);

  vec3 mapNormal = texture(normalMap, uv).rgb * 2.0 - 1.0;
  vec3 surfaceNormal = normalize(tbn * mapNormal);
  vec3 emissiveColor = texture(emissiveMap, uv).rgb * mat.emissiveFactor;
  vec3 occlusion = texture(occlusionMap, uv).rgb;

  vec4 mrSample = texture(metallicRoughnessMap, uv);
  float metallic = clamp(mrSample.g * mat.metallicFactor, 0.04, 1.0);
  float roughness = clamp(mrSample.b * mat.roughnessFactor, 0.0, 1.0);

  float specPower = max(2.0 / (roughness * roughness * roughness * roughness) - 2.0, 1.0);
  vec3 specularFactor = vec3(pow(max(dot(surfaceNormal, halfWay), 0.0), specPower));

  vec3 specColor = mix(vec3(0.04), baseColor.rgb, metallic);
  vec3 diffuseColor = mix(baseColor.rgb, vec3(0.0), metallic);

  float ambientFactor = 0.1;
  vec3 diffuseFactor = vec3(max(dot(surfaceNormal, L), ambientFactor));

  vec3 diffuse = diffuseColor * diffuseFactor;
  vec3 specular = specColor * specularFactor;

  vec3 color = (diffuse + specular) * occlusion + emissiveColor;
  FragColor = vec4(color, baseColor.a);
  if (selected > 0.5) {
    FragColor = mix(FragColor, selected_color, 0.3);
  }
}
