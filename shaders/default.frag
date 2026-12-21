#version 460

layout(location = 0) in vec3 normal;
layout(location = 1) in vec2 uv;
layout(location = 2) flat in float selected;

layout(set=1, binding = 0) uniform sampler2D baseColorTex;

layout(location = 0) out vec4 FragColor;

void main() {
  // FragColor = vec4(normal, 1.0f);
  FragColor = selected == 1.0 ? vec4(0.0, 0.0, 0.0, 1.0) : texture(baseColorTex, uv);
}
