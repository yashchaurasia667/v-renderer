#version 460

layout(location = 0) out vec3 outcolor;

const vec3 vertices[3] = vec3[3](
  vec3(0.0f, -1.0f, 1.0f),
  vec3(-1.0f, 1.0f, 1.0f),
  vec3(1.0f, 1.0f, 1.0f)
);
const vec3 colors[3] = vec3[3](
  vec3(1.0f, 0.0f, 0.0f),
  vec3(0.0f, 1.0f, 0.0f),
  vec3(0.0f, 0.0f, 1.0f)
);
void main() {
  gl_Position = vec4(vertices[gl_VertexIndex], 1.0f);
  outcolor = colors[gl_VertexIndex];
}
