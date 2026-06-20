cmake_minimum_required(VERSION 3.20)
project(CameraApp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15")

enable_language(OBJCXX)

find_library(AVFOUNDATION_LIBRARY AVFoundation)
find_library(COREMEDIA_LIBRARY CoreMedia)
find_library(ACCELERATE_LIBRARY Accelerate)
find_library(VIDEOTOOLBOX_LIBRARY VideoToolbox)
find_library(IMAGEIO_LIBRARY ImageIO)
find_library(COREVIDEO_LIBRARY CoreVideo)
find_library(COREGRAPHICS_LIBRARY CoreGraphics)
find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(GLEW REQUIRED)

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
  src/Camera/AVCamera.mm
  src/Renderer/Renderer.cpp
  src/Renderer/Shader.cpp
  src/Renderer/Texture.cpp
  src/Renderer/Effects.cpp
  src/UI/UI.cpp
  src/Capture/AVRecorder.mm
  src/Capture/AVSnapshot.mm
)

add_executable(cam_app MACOSX_BUNDLE
  ${APP_SOURCES}
  ${IMGUI_SOURCES}
)

target_include_directories(cam_app PRIVATE
  ${CMAKE_SOURCE_DIR}/src
  ${IMGUI_DIR}
  ${IMGUI_DIR}/backends
  ${GLEW_INCLUDE_DIRS}
)

target_link_libraries(cam_app
  ${AVFOUNDATION_LIBRARY}
  ${COREMEDIA_LIBRARY}
  ${ACCELERATE_LIBRARY}
  ${VIDEOTOOLBOX_LIBRARY}
  ${IMAGEIO_LIBRARY}
  ${COREVIDEO_LIBRARY}
  ${COREGRAPHICS_LIBRARY}
  ${OPENGL_gl_LIBRARY}
  glfw
  GLEW::GLEW
)

if(APPLE)
  set_target_properties(cam_app PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.camera.app"
    MACOSX_BUNDLE_BUNDLE_NAME "Camera App"
    MACOSX_BUNDLE_BUNDLE_VERSION "1.0"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/Info.plist"
  )
  target_link_libraries(cam_app
    "-framework OpenGL"
    "-framework Foundation"
    "-framework CoreFoundation"
  )
endif()
