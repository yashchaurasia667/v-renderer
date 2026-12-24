cmake_minimum_required(VERSION 4.0)
project("v-renderer" LANGUAGES C CXX)

# --- C++ stuff --
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- Dependencies ---
find_package(Vulkan REQUIRED)

# -- External libs ---
add_subdirectory("external/SDL3")
add_subdirectory("external/fmt")
add_subdirectory("external/fastgltf")
add_subdirectory("external/glm")
add_subdirectory("external/vk-bootstrap")
add_subdirectory("external/vma")
add_subdirectory("external/volk")

# --- Imgui ---
set(IMGUI_DIR "${CMAKE_SOURCE_DIR}/external/imgui")
set(IMGUI_SOURCES
  "${IMGUI_DIR}/imgui.cpp"
  "${IMGUI_DIR}/imgui_draw.cpp"
  "${IMGUI_DIR}/imgui_tables.cpp"
  "${IMGUI_DIR}/imgui_widgets.cpp"
  "${IMGUI_DIR}/imgui_demo.cpp"

  "${IMGUI_DIR}/backends/imgui_impl_vulkan.cpp"
  "${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp"
)
add_library(imgui STATIC ${IMGUI_SOURCES})

target_include_directories(imgui PUBLIC
  "${IMGUI_DIR}"
  "${IMGUI_DIR}/backends"
)

target_link_libraries(imgui PUBLIC
  Vulkan::Vulkan
  SDL3::SDL3
)

# --- mikkTSpace ---
add_library(mikkTSpace STATIC
  "${CMAKE_SOURCE_DIR}/external/mikkTSpace/mikktspace.c")

target_include_directories(mikkTSpace PUBLIC
  "${CMAKE_SOURCE_DIR}/external/mikkTSpace")

# --- Executable ---
file(GLOB_RECURSE SRC CONFIGURE_DEPENDS
  "${CMAKE_SOURCE_DIR}/src/*.cpp"
)

add_executable(${PROJECT_NAME} ${SRC})

target_include_directories(${PROJECT_NAME} PRIVATE
  "${CMAKE_SOURCE_DIR}/src/"
)
target_link_libraries(${PROJECT_NAME} PRIVATE
  Vulkan::Vulkan
  volk::volk
  GPUOpen::VulkanMemoryAllocator
  SDL3::SDL3
  glm::glm
  fastgltf
  vk-bootstrap::vk-bootstrap
  imgui
  mikkTSpace
  fmt::fmt
)

target_compile_options(${PROJECT_NAME} PRIVATE
  # -Wall
  # -Werror
)

# --- shader compilation ---
find_program(GLSL_LANG_VALIDATOR
  NAMES glslangValidator
  PATHS /usr/local/bin
)

if(NOT GLSL_LANG_VALIDATOR)
  message(FATAL_ERROR
    "glslangValidator was not found"
    "Please install the vulkan shader tools"
  )
endif()
message(STATUS "Using glslangValidator: ${GLSL_LANG_VALIDATOR}")

set(SPIRV_OUTPUT_DIR "${CMAKE_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${SPIRV_OUTPUT_DIR}")

file(GLOB_RECURSE SHADER_SRC CONFIGURE_DEPENDS
  "${CMAKE_SOURCE_DIR}/shaders/*.vert"
  "${CMAKE_SOURCE_DIR}/shaders/*.frag"
  "${CMAKE_SOURCE_DIR}/shaders/*.comp"
)

set(SPIRV_FILES)
foreach(SHADER IN LISTS SHADER_SRC)
  get_filename_component(FILE_NAME
    ${SHADER}
    NAME
  )
  set(SPIRV "${SPIRV_OUTPUT_DIR}/${FILE_NAME}.spv")

  message(STATUS "shader: ${SHADER}")
  message(STATUS "     -> ${SPIRV}")

  add_custom_command(
    OUTPUT "${SPIRV}"
    COMMAND "${GLSL_LANG_VALIDATOR}" "-V" "${SHADER}" "-o" "${SPIRV}"
    DEPENDS "${SHADER}"
    COMMENT "Compiling shader: ${FILE_NAME}"
    VERBATIM
  )
  list(APPEND SPIRV_FILES ${SPIRV})
endforeach()

add_custom_target(shaders DEPENDS ${SPIRV_FILES})
add_dependencies(${PROJECT_NAME} shaders)
