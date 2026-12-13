cmake_minimum_required(VERSION 3.21)  # 3.21: CMakePresets.json v3

project(phase_field_sim
    VERSION 1.0.0
    DESCRIPTION "Simulador de campos de fase e trilhas de particulas tracadoras"
    LANGUAGES CXX)


# Configuracao global

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de build" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS Debug Release RelWithDebInfo MinSizeRel)
endif()

set(CMAKE_CXX_EXTENSIONS OFF)

# O projeto nao usa modulos C++20. Com CMake >= 3.28 + Ninja + GCC >= 14 o CMake
# liga sozinho a varredura de modulos (-fmodules-ts, -fdeps-format=p1689r5, dyndep),
# que e lenta e instavel no MinGW. Desligar deixa Ninja e MinGW Makefiles com a
# mesma linha de compilacao.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)

option(PFS_BUILD_TESTS          "Compila os testes unitarios"                          ON)
option(PFS_WARNINGS_AS_ERRORS   "Trata warnings como erros"                            OFF)
option(PFS_STATIC_RUNTIME       "MinGW: liga libgcc/libstdc++ estaticamente (.exe portatil)" ON)


# Alvos de interface: warnings e runtime

add_library(pfs_warnings INTERFACE)
if(MSVC)
    target_compile_options(pfs_warnings INTERFACE /W4 /permissive-)
    if(PFS_WARNINGS_AS_ERRORS)
        target_compile_options(pfs_warnings INTERFACE /WX)
    endif()
else()
    target_compile_options(pfs_warnings INTERFACE
        -Wall -Wextra -Wpedantic
        -Wshadow -Wnon-virtual-dtor -Wold-style-cast -Wcast-align
        -Woverloaded-virtual -Wdouble-promotion -Wformat=2)
    if(PFS_WARNINGS_AS_ERRORS)
        target_compile_options(pfs_warnings INTERFACE -Werror)
    endif()
endif()

add_library(pfs_runtime INTERFACE)
if(MINGW AND PFS_STATIC_RUNTIME)
    # Evita dependencia de libstdc++-6.dll / libgcc_s_seh-1.dll fora do MSYS2.
    target_link_options(pfs_runtime INTERFACE -static -static-libgcc -static-libstdc++)
endif()


# Biblioteca principal

add_library(pfs STATIC
    src/core/PhaseField.cpp
    src/core/Integrator.cpp
    src/sim/TrailBuffer.cpp
    src/sim/Particle.cpp
    src/sim/SimulationEngine.cpp)

target_include_directories(pfs PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_compile_features(pfs PUBLIC cxx_std_20)
target_link_libraries(pfs PRIVATE pfs_warnings)

#
# Executavel

add_executable(phase_field_sim src/app/main.cpp)
target_link_libraries(phase_field_sim PRIVATE pfs pfs_warnings pfs_runtime)

# Testes

if(PFS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
