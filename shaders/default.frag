#version 460

layout(location = 0) in vec3 normal;
layout(location = 1) in vec2 uv;
layout(set=1, binding = 0) uniform sampler2D baseColorTex;

layout(location = 0) out vec4 FragColor;

void main() {
  // FragColor = vec4(normal, 1.0f);
  FragColor = texture(baseColorTex, uv);
}
