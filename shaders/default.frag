#version 460

layout(location = 0) in vec3 normal;
layout(location = 1) in vec2 uv;
layout(location = 2) flat in float selected;

layout(set = 1, binding = 0) uniform sampler2D albedo_tex;

layout(location = 0) out vec4 FragColor;

const vec4 selected_color = vec4(0.85, 0.48, 0.22, 1.0);

void main() {
  FragColor = texture(albedo_tex, uv);
  if (selected > 0.5) {
    FragColor = mix(FragColor, selected_color, 0.3);
  }
}

