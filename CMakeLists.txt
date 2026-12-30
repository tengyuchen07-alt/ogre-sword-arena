cmake_minimum_required(VERSION 3.20)
project(Arena LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(SDK C:/OgreSDK CACHE PATH "OGRE SDK")
add_executable(Arena
  src/BladeTracker.cpp
  src/CharacterController.cpp
  src/CollisionDetection.cpp
  src/ContactPath.cpp
  src/Icosphere.cpp
  src/Swing.cpp
  src/FreeSlash.cpp
  src/main.cpp
  src/MeshDeformer.cpp
  src/NormalCalculator.cpp
  src/RecoveryController.cpp
)
target_include_directories(Arena PRIVATE include ${SDK}/include/OGRE)
target_link_libraries(Arena PRIVATE ${SDK}/lib/OgreMain.lib user32)
target_compile_definitions(Arena PRIVATE SDK="${SDK}" NOMINMAX)
foreach(lib OgreMain RenderSystem_GL Codec_STBI z)
 configure_file(${SDK}/bin/${lib}.dll ${CMAKE_BINARY_DIR}/Release/${lib}.dll COPYONLY)
endforeach()
configure_file(arena.cfg ${CMAKE_BINARY_DIR}/Release/arena.cfg COPYONLY)
target_compile_options(Arena PRIVATE /utf-8)
