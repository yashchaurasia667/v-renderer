#version 460

layout(location = 0) in vec3 normal;
layout(location = 0) out vec4 FragColor;

void main() {
  FragColor = vec4(normal, 1.0f);
}
