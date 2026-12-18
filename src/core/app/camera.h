#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class Camera {
public:
  glm::vec3 pos{0.0f, 0.0f, 5.0f};

  float speed{5.0f}, sensitivity{0.1f};
  float fov{45.0f}, yaw{-90.0f}, pitch{0};

  glm::vec3 get_forward() const {
    glm::vec3 front;
    front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    front.y = sin(glm::radians(pitch));
    front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
    front = glm::normalize(front);
    return front;
  }

  glm::mat4 get_view() const {
    return glm::lookAt(pos, pos + get_forward(), glm::vec3(0.0f, 1.0f, 0.0f));
  }

  glm::mat4 get_proj(float aspect, float nearPlane = 0.1f,
                     float farPlane = 1000.0f) const {
    glm::mat4 proj =
        glm::perspective(glm::radians(fov), aspect, nearPlane, farPlane);
    proj[1][1] *= -1;
    return proj;
  }

  void move(glm::vec3 localDir, float dt) {
    glm::vec3 forward = get_forward();
    glm::vec3 right =
        glm::normalize(glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f)));
    glm::vec3 up(0.0f, 1.0f, 0.0f);

    pos += (forward * localDir.z + right * localDir.x + up * localDir.y) *
           speed * dt;
  }

  void rotate(float dx, float dy) {
    yaw += dx * sensitivity;
    pitch = glm::clamp(pitch - dy * sensitivity, -89.0f, 89.0f);
  }
};
