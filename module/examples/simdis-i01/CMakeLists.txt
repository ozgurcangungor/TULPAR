cmake_minimum_required(VERSION 3.28)
project(TulparViewerPrototype LANGUAGES CXX)

find_package(simVis CONFIG REQUIRED)
find_package(OpenSceneGraph REQUIRED COMPONENTS osgText)

add_executable(tulpar_viewer_prototype viewer.cpp)
target_include_directories(tulpar_viewer_prototype PRIVATE bridge)
target_compile_features(tulpar_viewer_prototype PRIVATE cxx_std_20)
target_compile_definitions(tulpar_viewer_prototype PRIVATE _USE_MATH_DEFINES NOMINMAX)
target_link_libraries(tulpar_viewer_prototype PRIVATE VSI::simVis ${OSGTEXT_LIBRARY} ws2_32)
