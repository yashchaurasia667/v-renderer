#version 460

layout(set = 0, binding = 0) uniform SceneData {
  mat4 view;
  mat4 proj;
  mat4 viewProj;
  vec3 cameraPos;
  float _pad;
} sc;

layout(location = 0) in vec3 nearPoint;
layout(location = 1) in vec3 farPoint;

layout(location = 0) out vec4 FragColor;

vec4 grid(vec3 fragPos3D, float scale, bool drawAxis) {
  vec2 coord = fragPos3D.xz * scale;
  vec2 derivative = fwidth(coord);
  vec2 g = abs(fract(coord - 0.5) - 0.5) / derivative;
  float line = min(g.x, g.y);
  
  float minimumz = min(derivative.y, 1.0);
  float minimumx = min(derivative.x, 1.0);

  vec4 color = vec4(0.6, 0.6, 0.6, 1.0 - min(line, 1.0));

  if (drawAxis) {
    // z asix -> blue 
    if (fragPos3D.x > -0.05 * minimumx && fragPos3D.x < 0.05 * minimumx) {
      color = vec4(0.25, 0.45, 0.95, 1.0 - min(g.x, 1.0));
    }
    // x asix -> red
    if (fragPos3D.z > -0.05 * minimumz && fragPos3D.z < 0.05 * minimumz) {
      color = vec4(0.95, 0.25, 0.25, 1.0 - min(g.y, 1.0));
    }
  }
  return color;
}

void main() {
  vec3 ray = farPoint - nearPoint;
  float t = -nearPoint.y / ray.y;
  if (t <= 0.0) discard;

  vec3 fragPos3D = nearPoint + t * ray;
  vec4 clipPos = sc.viewProj * vec4(fragPos3D, 1.0);
  gl_FragDepth = clamp(clipPos.z / clipPos.w, 0.0, 1.0);

  float dist = length(fragPos3D - sc.cameraPos);
  float fade = clamp(1.0 - dist / 100.0, 0.0, 1.0);

  vec4 minorGrid = grid(fragPos3D, 1.0, false) * 0.5;
  vec4 majorGrid = grid(fragPos3D, 0.1, true) * 1.0;

  vec4 finalGrid = max(minorGrid, majorGrid);
  finalGrid.a *= fade;

  if (finalGrid.a < 0.01) discard;

  FragColor = finalGrid;
}

