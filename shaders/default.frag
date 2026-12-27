#version 460
#extension GL_EXT_buffer_reference : require

layout(location = 0) in vec3 normal;
layout(location = 1) in vec2 uv;
layout(location = 2) flat in float selected;
layout(location = 3) in vec3 worldPos;
layout(location = 4) in mat3 tbn;

struct Light {
  vec4 positionType;
  vec4 colorIntensity;
  vec4 direction;
};

layout(buffer_reference, std430, buffer_reference_align = 16) readonly buffer LightBuffer {
  Light data[];
};

layout(set = 0, binding = 0) uniform SceneData {
  mat4 view, proj, viewProj;
  vec3 cameraPos;
  int lightCount;
  vec4 directionalLight;
  LightBuffer lights;
} sc;
layout(set = 0, binding = 1) uniform sampler2D envMap;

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

vec3 L = normalize(sc.directionalLight.xyz);
const vec3 light_color = vec3(1.0);
const vec4 selected_color = vec4(0.85, 0.48, 0.22, 1.0);

vec2 sampleEquirectangular(vec3 dir) {
  const vec2 invAtan = vec2(0.1591549, 0.3183099); // 1/(2*PI), 1/PI
  vec2 uv = vec2(atan(dir.z, dir.x), asin(clamp(dir.y, -1.0, 1.0)));
  uv *= invAtan;
  uv += 0.5;
  return uv;
}

void main() {
  vec4 baseColor = texture(albedoMap, uv) * mat.baseColorFactor;
  if (baseColor.a <= 0.05) discard; // for transparency (kinda fake tho)

  // normal map
  vec3 mapNormal = texture(normalMap, uv).rgb * 2.0 - 1.0;
  vec3 surfaceNormal = normalize(tbn * mapNormal);

  // metallic roughness
  vec4 mrSample = texture(metallicRoughnessMap, uv);
  float metallic = clamp(mrSample.b * mat.metallicFactor, 0.0, 1.0);
  float roughness = clamp(mrSample.g * mat.roughnessFactor, 0.04, 1.0);

  // emissive & occlusion
  vec3 emissiveColor = texture(emissiveMap, uv).rgb * mat.emissiveFactor;
  float occlusion = texture(occlusionMap, uv).r;

  // view vectors
  vec3 viewDir = normalize(sc.cameraPos - worldPos);
  vec3 halfWay = normalize(L + viewDir);
  vec3 reflected = reflect(-viewDir, surfaceNormal);

  // hdri sampling
  vec2 envUv = sampleEquirectangular(reflected);
  vec3 envReflection = texture(envMap, envUv).rgb;

  // ambient & diffuse
  float ambientFactor = 0.1;
  vec3 diffuseFactor = vec3(max(dot(surfaceNormal, L), ambientFactor));
  vec3 diffuseColor = mix(baseColor.rgb, vec3(0.0), metallic);
  vec3 diffuse = diffuseColor * diffuseFactor;

  // specular
  float specPower = max(2.0 / (roughness * roughness * roughness * roughness) - 2.0, 1.0);
  float specularFactor = pow(max(dot(surfaceNormal, halfWay), 0.0), specPower);
  vec3 specColor = mix(vec3(0.04), baseColor.rgb, metallic);
  vec3 specular = light_color * specColor * specularFactor;

  // reflections
  float fresnel = metallic + (1.0 - metallic) * pow(1.0 - max(dot(surfaceNormal, viewDir), 0.0), 5.0);
  vec3 iblSpecular = envReflection * mix(vec3(0.04), baseColor.rgb, fresnel) * (1.0 - roughness);

  vec3 color = (diffuse + specular + iblSpecular + pointLight) * occlusion + emissiveColor;
  color = pow(color, vec3(1.0 / 1.2)); // smol gamma correction
  FragColor = vec4(color, baseColor.a);
  if (selected > 0.5) {
    FragColor = mix(FragColor, selected_color, 0.3);
  }
}
