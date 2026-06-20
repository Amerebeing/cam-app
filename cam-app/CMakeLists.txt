cmake_minimum_required(VERSION 3.20)
project(CameraApp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenCV REQUIRED COMPONENTS core imgproc highgui videoio imgcodecs)
find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(GLEW REQUIRED)

# ImGui sources
set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui)
set(IMGUI_SOURCES
  ${IMGUI_DIR}/imgui.cpp
  ${IMGUI_DIR}/imgui_demo.cpp
  ${IMGUI_DIR}/imgui_draw.cpp
  ${IMGUI_DIR}/imgui_tables.cpp
  ${IMGUI_DIR}/imgui_widgets.cpp
  ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
  ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

set(APP_SOURCES
  src/main.cpp
  src/App.cpp
  src/Camera/CameraDevice.cpp
  src/Renderer/Renderer.cpp
  src/Renderer/Shader.cpp
  src/Renderer/Texture.cpp
  src/Renderer/Effects.cpp
  src/UI/UI.cpp
  src/Capture/Snapshot.cpp
  src/Capture/Recorder.cpp
)

add_executable(cam_app
  ${APP_SOURCES}
  ${IMGUI_SOURCES}
)

target_include_directories(cam_app PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${IMGUI_DIR}
  ${IMGUI_DIR}/backends
  ${OpenCV_INCLUDE_DIRS}
  ${GLEW_INCLUDE_DIRS}
)

target_link_libraries(cam_app
  ${OpenCV_LIBS}
  ${OPENGL_gl_LIBRARY}
  glfw
  GLEW::GLEW
)

if(APPLE)
  target_link_libraries(cam_app "-framework OpenGL")
endif()
