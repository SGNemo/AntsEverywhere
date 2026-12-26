# AntVisLab: prüft die Ameisen-Darstellung (Unreal-Teil Source/AntsEverywhere/Private/Ants/Core) ohne Unreal.
# Baut den Sim-Kern und die engine-freien Darstellungs-Dateien, schreibt Szenen für den Bild-Renderer (web/).
cmake_minimum_required(VERSION 3.20)
project(AntVisLab CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(REPO ${CMAKE_CURRENT_SOURCE_DIR}/../..)
add_subdirectory(${REPO}/SimCore ${CMAKE_BINARY_DIR}/simcore)
set(CORE ${REPO}/Unreal/AntsEverywhere/Source/AntsEverywhere/Private/Ants/Core)
file(GLOB VIS_SOURCES CONFIGURE_DEPENDS ${CORE}/*.cpp)
add_executable(antvis main.cpp ${VIS_SOURCES})
target_include_directories(antvis PRIVATE ${CORE} ${CORE}/../../../Public)
target_link_libraries(antvis PRIVATE antsim_core)
# wie Unreal: Schatten-Variablen sind Fehler, Warnungen streng
target_compile_options(antvis PRIVATE -Wall -Wextra -Wshadow -Wno-unused-parameter -Werror=shadow)
