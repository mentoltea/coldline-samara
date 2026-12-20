cmake_minimum_required(VERSION 3.20)
project(ColdlineSamara LANGUAGES C CXX)

if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The bundled raylib.dll requires a Windows x64 toolchain.")
endif()

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
add_library(coldline_raylib INTERFACE)
if(WIN32)
    set(raylib_dll "${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/raylib.dll")
    target_include_directories(coldline_raylib SYSTEM INTERFACE thirdparty/include)
    target_compile_definitions(coldline_raylib INTERFACE USE_LIBTYPE_SHARED)

    if(MSVC)
        set(raylib_def "${CMAKE_CURRENT_SOURCE_DIR}/cmake/raylib.def")
        set(raylib_import_library "${CMAKE_CURRENT_BINARY_DIR}/raylib.lib")
        add_custom_command(
            OUTPUT "${raylib_import_library}"
            COMMAND "${CMAKE_LINKER}" /LIB /NOLOGO /MACHINE:X64
                "/DEF:${raylib_def}" "/OUT:${raylib_import_library}"
            DEPENDS "${raylib_def}" "${raylib_dll}"
            VERBATIM
        )
        add_custom_target(raylib_import DEPENDS "${raylib_import_library}")
        add_dependencies(coldline_raylib raylib_import)
        target_link_libraries(coldline_raylib INTERFACE "${raylib_import_library}")
    else()
        target_link_libraries(coldline_raylib INTERFACE "${raylib_dll}")
    endif()
else()
    find_package(raylib 5.0 CONFIG REQUIRED)
    target_link_libraries(coldline_raylib INTERFACE raylib)
endif()

set(core_sources
    src/MemoryManager/memmanager.c
    src/MemoryManager/MManager.cpp
    src/Settings/settings.cpp
    src/Rendering/texturemanager.cpp
    src/Levels/levelmanager.cpp
    src/GameLogic/game.cpp
    src/GameLogic/effects.cpp
    src/GameLogic/gamedefs.cpp
    src/GameLogic/objects.cpp
    src/Levels/levelloader.cpp
)

function(add_coldline_core target)
    add_library(${target} STATIC ${core_sources})
    target_include_directories(${target} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(${target} PUBLIC coldline_raylib Threads::Threads)
endfunction()

add_coldline_core(coldline_core)

set(runtime_dir "${CMAKE_CURRENT_BINARY_DIR}/game")
if(CMAKE_CONFIGURATION_TYPES)
    string(APPEND runtime_dir "/$<CONFIG>")
endif()

function(stage_runtime_file source destination)
    set(output "${runtime_dir}/${destination}")
    get_filename_component(output_dir "${output}" DIRECTORY)
    add_custom_command(
        OUTPUT "${output}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${output_dir}"
        COMMAND ${CMAKE_COMMAND} -E copy "${source}" "${output}"
        DEPENDS "${source}"
        VERBATIM
    )
    set(runtime_files ${runtime_files} "${output}" PARENT_SCOPE)
endfunction()

foreach(asset IN ITEMS char.png pistol.png rifle.png shotgun.png)
    stage_runtime_file("${CMAKE_CURRENT_SOURCE_DIR}/assets/${asset}" "assets/${asset}")
endforeach()
stage_runtime_file("${CMAKE_CURRENT_SOURCE_DIR}/settings.json" settings.json)
if(WIN32)
    stage_runtime_file("${raylib_dll}" raylib.dll)
endif()

if(MINGW)
    stage_runtime_file("${CMAKE_CURRENT_SOURCE_DIR}/levels/1.lvl" levels/1.lvl)
    stage_runtime_file("${CMAKE_CURRENT_SOURCE_DIR}/levels/mirrors.lvl" levels/mirrors.lvl)
endif()

add_custom_target(coldline_runtime
    COMMAND ${CMAKE_COMMAND} -E make_directory "${runtime_dir}/levels"
    DEPENDS ${runtime_files}
)

function(add_coldline_executable target core)
    add_executable(${target} ${ARGN})
    target_link_libraries(${target} PRIVATE ${core})
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${runtime_dir}"
        VS_DEBUGGER_WORKING_DIRECTORY "${runtime_dir}"
    )
    add_dependencies(${target} coldline_runtime)
endfunction()

add_coldline_executable(main coldline_core src/main.cpp src/UI/ui.cpp)
add_coldline_executable(1_level coldline_core src/Levels/First/main.cpp)
add_coldline_executable(mirrors coldline_core src/Levels/Mirrors/main.cpp)

if(MSVC)
    add_coldline_core(coldline_core_static_runtime)
    add_coldline_executable(main-static coldline_core_static_runtime src/main.cpp src/UI/ui.cpp)
    set_target_properties(coldline_core_static_runtime main-static PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
elseif(MINGW)
    add_coldline_executable(main-static coldline_core src/main.cpp src/UI/ui.cpp)
    target_link_options(main-static PRIVATE -static)
endif()

function(export_runtime_level exporter filename)
    set(output "${runtime_dir}/levels/${filename}")
    add_custom_command(
        OUTPUT "${output}"
        COMMAND ${exporter} --export-level "${output}"
        DEPENDS ${exporter}
        VERBATIM
    )
    set(generated_levels ${generated_levels} "${output}" PARENT_SCOPE)
endfunction()

if(NOT MINGW)
    # The legacy files store native C++ object layouts. Export them with this build's ABI.
    export_runtime_level(1_level 1.lvl)
    export_runtime_level(mirrors mirrors.lvl)
    add_custom_target(coldline_levels DEPENDS ${generated_levels})
    add_dependencies(main coldline_levels)
    if(TARGET main-static)
        add_dependencies(main-static coldline_levels)
    endif()
endif()
