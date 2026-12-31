cmake_minimum_required(VERSION 3.28)
project(TulparViewer LANGUAGES CXX)

find_package(simVis CONFIG REQUIRED)
find_package(osgEarth CONFIG REQUIRED COMPONENTS osgEarthImGui)

add_executable(tulpar_viewer
  viewer.cpp
  replay-dataset.cc
  replay-json.cc
  replay-panels.cc
  replay-scene.cc
  replay-view.cc
)
target_compile_features(tulpar_viewer PRIVATE cxx_std_20)
target_compile_definitions(tulpar_viewer PRIVATE _USE_MATH_DEFINES NOMINMAX)
target_link_libraries(tulpar_viewer PRIVATE VSI::simVis osgEarth::osgEarthImGui)
