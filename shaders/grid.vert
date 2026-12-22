#version 460

layout(set = 0, binding = 0) uniform SceneData {
  mat4 view;
  mat4 proj;
  mat4 viewProj;
  vec3 cameraPos;
  float _pad;
} sc;

layout(location = 0) out vec3 nearPoint;
layout(location = 1) out vec3 farPoint;

const vec3 positions[4] = vec3[](
    vec3(-1.0, 1.0, 0.0), // top left
    vec3(-1.0, -1.0, 0.0), // bottom left
    vec3(1.0, 1.0, 0.0), // top right
    vec3(1.0, -1.0, 0.0) // bottom right
  );

const uint indices[6] = uint[](
    0, 2, 1,
    2, 3, 1
  );

vec3 unproject(float x, float y, float z, mat4 viewProj) {
  vec4 p = inverse(viewProj) * vec4(x, y, z, 1.0);
  return p.xyz / p.w;
}

void main() {
  vec3 p = positions[indices[gl_VertexIndex]];

  nearPoint = unproject(p.x, p.y, 0.0, sc.viewProj);
  farPoint = unproject(p.x, p.y, 1.0, sc.viewProj);

  gl_Position = vec4(p, 1.0);
}
