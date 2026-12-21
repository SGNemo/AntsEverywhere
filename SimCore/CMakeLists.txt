# SimCore: Ameisen-Simulation ohne Engine. Baut die Bibliothek antsim_core und das Werkzeug antsim.
cmake_minimum_required(VERSION 3.20)
project(AntSimCore CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

file(GLOB CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_library(antsim_core STATIC ${CORE_SOURCES})
target_include_directories(antsim_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
# Bitgleich zum C#-Kern: kein FMA-Zusammenziehen, keine "schnelle" Mathematik, Ganzzahl-Überlauf wie C#.
target_compile_options(antsim_core PUBLIC -ffp-contract=off -fno-fast-math -fwrapv -fno-exceptions -fno-rtti
  -Wall -Wno-unused-variable -Wno-unused-but-set-variable -Wno-sign-compare -Wshadow=local)
find_package(Threads REQUIRED)
target_link_libraries(antsim_core PUBLIC Threads::Threads)

file(GLOB CLI_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cli/*.cpp)
if(CLI_SOURCES)
  add_executable(antsim ${CLI_SOURCES})
  target_link_libraries(antsim PRIVATE antsim_core)
endif()
