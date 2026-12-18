#include <filesystem>
#include <iostream>

#include <core/engine/engine.h>
#include <core/loader/loader.h>

int main() {
  std::cout << "Hello renderer \n";

  Engine engine;
  Loader loader;
  std::filesystem::path path = "./assets/DamagedHelmet.glb";

  engine.init(1280, 720);
  loader.load_model(path);
  engine.add_to_draw_queue(loader.get_model(path));

  engine.run();

  return 0;
}
