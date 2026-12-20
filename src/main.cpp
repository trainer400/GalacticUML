#include "galacticUML.h"

#include <cstdlib>
#include <exception>
#include <iostream>

int main() {
  try {

    // Execute the entire application
    GalacticUML application;
    application.init();
    application.run();

    return EXIT_SUCCESS;
  } catch (const std::exception &error) {
    std::cerr << "GalacticUML: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
