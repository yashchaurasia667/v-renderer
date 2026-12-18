#version 460

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNorm;

layout(location = 0) out vec3 normal;

const mat4 model = mat4(1.0);
const mat4 view = mat4(
    1.0, 0.0, 0.0, 0.0,
    0.0, 1.0, 0.0, 0.0,
    0.0, 0.0, 1.0, 0.0,
    0.0, 0.0, -3.0, 1.0
  );
const mat4 proj = mat4(
    1.357995, 0.0, 0.0, 0.0,
    0.0, -2.414213, 0.0, 0.0,
    0.0, 0.0, -1.001001, -1.0,
    0.0, 0.0, -0.100100, 0.0
  );

void main() {
  gl_Position = proj * view * model * vec4(aPos, 1.0f);
  normal = mat3(model) * aNorm;
}
