#version 460
#extension GL_EXT_buffer_reference : require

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
} sc;

layout(location = 0) out vec2 offset;
layout(location = 1) flat out vec3 color;

const float radius = 0.1;

void main() {
  const vec2 corners[6] = vec2[](
      vec2(-1, -1), vec2(1, -1), vec2(1, 1),
      vec2(-1, -1), vec2(1, 1), vec2(-1, 1));

  Light light = sc.lights.data[gl_InstanceIndex];
  offset = corners[gl_VertexIndex];
  color = light.colorIntensity.rgb;

  vec3 right = vec3(sc.view[0][0], sc.view[1][0], sc.view[2][0]);
  vec3 up = vec3(sc.view[0][1], sc.view[1][1], sc.view[2][1]);
  vec3 pos = light.positionType.xyz + (right * offset.x + up * offset.y) * radius;

  gl_Position = sc.viewProj * vec4(pos, 1.0);
}
