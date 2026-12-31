cmake_minimum_required(VERSION 3.16)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

project("GalacticUML" LANGUAGES CXX)

find_package(Catch2 3 REQUIRED)
find_package(Threads REQUIRED)
find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)

# Build the framework without its example executables
set(FRAMEWORK_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/VulkanFramework/framework)
add_subdirectory(lib/VulkanFramework/framework)
target_link_libraries(framework PUBLIC Vulkan::Vulkan glfw)
target_include_directories(framework SYSTEM INTERFACE
    ${FRAMEWORK_DIR}
    ${FRAMEWORK_DIR}/libs
    ${FRAMEWORK_DIR}/libs/ImGui
    ${FRAMEWORK_DIR}/libs/ImPlot
)

add_compile_options(-Wall -Wextra -Wpedantic)

# Model
set(GALACTICUML_MODEL
    src/model/attribute.cpp
    src/model/class.cpp
    src/model/method.cpp
    src/model/parameter.cpp
    src/model/relation.cpp
    src/model/serialization.cpp
    src/model/uml.cpp
    src/model/variable.cpp
)

add_library(model ${GALACTICUML_MODEL})
target_include_directories(model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(model PUBLIC ${FRAMEWORK_DIR}/libs)

# Controller
set(GALACTICUML_CONTROLLER
    src/controller/controller.cpp
)

add_library(controller ${GALACTICUML_CONTROLLER})
target_link_libraries(controller PUBLIC model Threads::Threads)

# Embed the two faces with ImGui's own compressor at build time
add_executable(font_compressor ${FRAMEWORK_DIR}/libs/ImGui/misc/fonts/binary_to_compressed_c.cpp)
foreach(weight IN ITEMS regular bold)
    set(font "${CMAKE_CURRENT_SOURCE_DIR}/fonts/droid-sans.${weight}.ttf")
    set(header "${CMAKE_CURRENT_BINARY_DIR}/droid_sans_${weight}.h")
    add_custom_command(
        OUTPUT "${header}"
        COMMAND ${CMAKE_COMMAND} "-DCOMPRESSOR=$<TARGET_FILE:font_compressor>"
                "-DFONT=${font}" "-DOUTPUT=${header}" -DSYMBOL=droid_sans_${weight}
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedFont.cmake"
        DEPENDS font_compressor "${font}" cmake/EmbedFont.cmake
        VERBATIM
    )
    list(APPEND FONT_HEADERS "${header}")
endforeach()

# View
add_library(view
    ${FONT_HEADERS}
    src/view/classDiagramView.cpp
    src/view/classView.cpp
    src/view/gui.cpp
    src/view/relationView.cpp
)
target_include_directories(view PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(view PUBLIC controller framework)

# Application
add_executable(GalacticUML src/main.cpp src/galacticUML.cpp)
target_link_libraries(GalacticUML PRIVATE view)

# Interactive fixture, built separately from the automated tests
add_executable(GalacticUML-view-test EXCLUDE_FROM_ALL tests/viewTest.cpp src/galacticUML.cpp)
target_link_libraries(GalacticUML-view-test PRIVATE view)

# Tests
set(CATCH_TESTS
    tests/controller.cpp
    tests/model.cpp
    tests/serialization.cpp
    tests/uml.cpp
    tests/view.cpp
)

add_executable(GalacticUML-tests ${CATCH_TESTS})
target_link_libraries(GalacticUML-tests PRIVATE view Catch2::Catch2WithMain)

enable_testing()
include(Catch)
catch_discover_tests(GalacticUML-tests)
