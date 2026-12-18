#version 460

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNorm;
layout(push_constant) uniform PushConstants {
  mat4 model;
  mat4 viewPorj;
} pc;

layout(location = 0) out vec3 normal;

void main() {
  gl_Position = pc.viewPorj * pc.model * vec4(aPos.x, aPos.y, -aPos.z, 1.0f);
  normal = mat3(pc.model) * aNorm;
}
