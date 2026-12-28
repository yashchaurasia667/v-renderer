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
  uint lightCount;
  vec4 directionalLight;
  LightBuffer lights;
  float reflectionIntensity;
  uint environmentReflections;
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
const float ambient_factor = 0.1;

vec2 sampleEquirectangular(vec3 dir) {
  const vec2 invAtan = vec2(0.1591549, 0.3183099); // 1/(2*PI), 1/PI
  vec2 uv = vec2(atan(dir.z, dir.x), asin(clamp(dir.y, -1.0, 1.0)));
  uv *= invAtan;
  uv += 0.5;
  return uv;
}

vec3 shade(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 diffuseColor, vec3 specularColor, float specularPow) {
  float NdotL = max(dot(N, L), 0.0);
  vec3 H = normalize(L + V);
  float spec = pow(max(dot(N, H), 0.0), specularPow);
  return (diffuseColor + specularColor * spec) * radiance * NdotL;
}

// vec3 shadeSpotLight(vec3 N, vec3 V, Light light) {
//   vec3 lightDir = light.direction.xyz;
//   vec3 H = normalize(lightDir + V);
//   float NdotL = max(dot(N, lightDir), 0.0);
// }

void main() {
  // base color
  vec4 baseColor = texture(albedoMap, uv) * mat.baseColorFactor;
  // TODO: real transparency later maybe
  if (baseColor.a <= 0.05) discard; // for transparency (kinda fake tho)

  // metallic nd roughness
  vec4 metallicRoughness = texture(metallicRoughnessMap, uv);
  float metallic = metallicRoughness.b * mat.metallicFactor;
  float roughness = metallicRoughness.g * mat.roughnessFactor;

  // normals
  vec3 mapNormal = texture(normalMap, uv).rgb * 2.0 - 1.0;
  vec3 surfaceNormal = normalize(tbn * mapNormal);

  // emissive & occlusion
  vec3 emissive = texture(emissiveMap, uv).rgb * mat.emissiveFactor;
  float occlusion = texture(occlusionMap, uv).r;

  // view vectors
  vec3 viewDir = normalize(sc.cameraPos - worldPos);
  vec3 reflected = reflect(-viewDir, surfaceNormal);

  // hdri sampling
  vec2 envUv = sampleEquirectangular(reflected);
  vec3 envReflection = texture(envMap, envUv).rgb;

  // specular
  float specularPow = max(2.0 / (roughness * roughness * roughness * roughness) - 2.0, 1.0);
  vec3 specularColor = mix(vec3(0.04), baseColor.rgb, metallic);

  // ambient & diffuse
  vec3 radiance = light_color * sc.directionalLight.w;
  vec3 diffuseColor = mix(baseColor.rgb, vec3(0.0), metallic);

  vec3 ambient = diffuseColor * ambient_factor;
  vec3 direct = shade(surfaceNormal, viewDir, L, radiance, diffuseColor, specularColor, specularPow);

  // lights
  for (int i = 0; i < sc.lightCount; i++) {
    Light light = sc.lights.data[i];

    if (light.positionType.w == 0) {
      vec3 toLight = light.positionType.xyz - worldPos;
      float d2 = max(dot(toLight, toLight), 0.01);
      vec3 radiance = light.colorIntensity.rgb * light.colorIntensity.a / d2;

      direct += shade(surfaceNormal, viewDir, toLight * inversesqrt(d2), radiance,
          diffuseColor, specularColor, specularPow);
    }
    else if (light.positionType.w == 1) {
      vec3 toLight = light.positionType.xyz - worldPos;
      float d2 = max(dot(toLight, toLight), 0.01);
      vec3 lightDir = toLight * inversesqrt(d2);

      // direction = where the cone points
      float angle = dot(-lightDir, normalize(light.direction.xyz));
      float cone = smoothstep(0.90, 0.95, angle); // ~26° outer, ~18° inner

      vec3 spotRadiance = light.colorIntensity.rgb * light.colorIntensity.a * cone / d2;
      direct += shade(surfaceNormal, viewDir, lightDir, spotRadiance,
          diffuseColor, specularColor, specularPow);
    }
  }

  // reflections
  float fresnel = metallic + (1.0 - metallic) * pow(1.0 - max(dot(surfaceNormal, viewDir), 0.0), 5.0);
  vec3 iblSpecular = envReflection * mix(vec3(0.04), baseColor.rgb, fresnel) * (1.0 - roughness);

  vec3 color = direct + ambient;
  if (sc.environmentReflections != 0u) {
    color = color + iblSpecular * sc.reflectionIntensity;
  }

  color = color * occlusion + emissive;
  color = pow(color, vec3(1.0 / 1.2)); // smol gamma correction

  FragColor = vec4(color, baseColor.a);
  if (selected > 0.5) {
    FragColor = mix(FragColor, selected_color, 0.3);
  }
}
