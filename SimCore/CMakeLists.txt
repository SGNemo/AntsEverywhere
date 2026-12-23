# SimCore: Ameisen-Simulation ohne Engine. Baut die Bibliothek antsim_core und das Werkzeug antsim.
cmake_minimum_required(VERSION 3.20)
project(AntSimCore CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
# Schnell, aber bitgleich: -O3 und LTO ändern keine Rechenergebnisse (kein FMA, kein fast-math, s. u.).
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
option(ANTSIM_NATIVE "für die CPU dieses Rechners optimieren" ON)
if(ANTSIM_NATIVE)
  add_compile_options(-march=native)
endif()
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_ok OUTPUT ipo_msg)
if(ipo_ok AND NOT DEFINED CMAKE_INTERPROCEDURAL_OPTIMIZATION) # mit -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF abschaltbar (Prüfbau)
  set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
endif()

# Felder des Spielstands aus den Headern (src/SaveFields.inl, wird mit eingecheckt)
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  file(GLOB CORE_HEADERS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/include/antsim/*.h)
  add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/save_fields.stamp
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_save.py
    COMMAND ${CMAKE_COMMAND} -E touch ${CMAKE_CURRENT_BINARY_DIR}/save_fields.stamp
    DEPENDS ${CORE_HEADERS} ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_save.py)
  add_custom_target(save_fields DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/save_fields.stamp)
endif()

file(GLOB CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_library(antsim_core STATIC ${CORE_SOURCES})
if(Python3_FOUND)
  add_dependencies(antsim_core save_fields)
endif()
set_target_properties(antsim_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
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

# C-Schnittstelle für ColonyLab (C#): libantsimc
add_library(antsimc SHARED ${CMAKE_CURRENT_SOURCE_DIR}/capi/antsim_capi.cpp)
target_link_libraries(antsimc PRIVATE antsim_core)
