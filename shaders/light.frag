#version 460

layout(location = 0) in vec2 offset;
layout(location = 1) flat in vec3 color;

layout(location = 0) out vec4 FragColor;

void main() {
  if (dot(offset, offset) > 1.0) discard;
  FragColor = vec4(color, 1.0);
}
