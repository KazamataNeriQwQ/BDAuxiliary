cmake_minimum_required(VERSION 3.22)
project(bda CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(bda SHARED
        module/main.cpp
        core/log.cpp
        core/config.cpp
        il2cpp/il2cpp_resolver.cpp
        runtime/runtime_core.cpp
        runtime/rva_cache.cpp
        runtime/status.cpp
        runtime/spine_hooks.cpp
        runtime/cinema_hook.cpp
        runtime/voice_hooks.cpp
        runtime/audio_hooks.cpp
        runtime/install.cpp
        runtime/metadata_dump.cpp)

target_include_directories(bda PRIVATE
        core
        il2cpp
        runtime)

target_compile_options(bda PRIVATE
        -fvisibility=hidden
        -fvisibility-inlines-hidden
        -Wall
        -Wno-unused-parameter)

find_library(log-lib log)
find_library(android-lib android)

target_link_libraries(bda PRIVATE
        ${log-lib}
        ${android-lib}
        dl)
