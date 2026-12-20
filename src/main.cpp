#include "fmt/core.h"
#include <core/app/renderer.h>

int main() {
  fmt::print("V-Render\n");
  // std::filesystem::path path = "./assets/DamagedHelmet.glb";

  Renderer app;
  // app.load_model(path);
  app.run();

  return 0;
}
