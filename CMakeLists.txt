cmake_minimum_required(VERSION 3.16)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

project("GalacticUML" LANGUAGES CXX)
add_compile_options(-Wall -Wextra -Wpedantic)

find_package(Catch2 3 REQUIRED)
find_package(Threads REQUIRED)

# Model
set(GALACTICUML_MODEL
    src/model/attribute.cpp
    src/model/class.cpp
    src/model/method.cpp
    src/model/parameter.cpp
    src/model/relation.cpp
    src/model/uml.cpp
    src/model/variable.cpp
)

add_library(model ${GALACTICUML_MODEL})
target_include_directories(model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/lib/VulkanFramework/framework)
target_include_directories(model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/lib/VulkanFramework/framework/libs)

# Controller
set(GALACTICUML_CONTROLLER
    src/controller/controller.cpp
)

add_library(controller ${GALACTICUML_CONTROLLER})
target_link_libraries(controller PUBLIC model Threads::Threads)

# Tests
set(CATCH_TESTS
    tests/controller.cpp
    tests/model.cpp
    tests/uml.cpp
)

add_executable(GalacticUML-tests ${CATCH_TESTS})
target_link_libraries(GalacticUML-tests PRIVATE controller Catch2::Catch2WithMain)

enable_testing()
include(Catch)
catch_discover_tests(GalacticUML-tests)
