#include <core/engine/engine.h>
#include <iostream>

int main() {
  std::cout << "Hello renderer \n";

  Engine engine;
  engine.init(1280, 720);
  engine.run();

  return 0;
}
