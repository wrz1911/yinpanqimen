cmake_minimum_required(VERSION 3.25)

# 编译器与 libliui 的验收基线保持一致（Clang 23+ / libstdc++）。必须在
# project() 之前确定，否则 CMake 会先用默认的 c++ 探测编译器。
if(NOT DEFINED CMAKE_CXX_COMPILER AND "$ENV{CXX}" STREQUAL "")
    set(CMAKE_CXX_COMPILER clang++ CACHE FILEPATH "C++ 编译器")
endif()

# 硬基线 C++26（用户决定，2026-12-21）：连编译器的可用性探测也用 C++26 做，
# 与 libliui 的做法一致。
set(CMAKE_REQUIRED_FLAGS "-std=c++26")

project(yinpanqimen VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 每个目标都要显式声明 cxx_std_26（编译器不支持就在配置阶段失败），并把
# src/baseline.hpp 强制带进每一个翻译单元（标准不够就在第一行 #error）。
function(yinpanqimen_target target)
    target_compile_features(${target} PRIVATE cxx_std_26)
    target_compile_options(${target} PRIVATE
        "SHELL:-include ${CMAKE_SOURCE_DIR}/src/baseline.hpp")
endfunction()

# 编译基线（用户决定，2026-12-21）：本项目与领域依赖统一 -O3 -march=native。
# 依赖侧同一基线见 scripts/build-deps.sh 的 YINPANQIMEN_BASELINE_FLAGS。
set(YINPANQIMEN_BASELINE_FLAGS "-O3 -march=native"
    CACHE STRING "统一编译基线")
separate_arguments(YINPANQIMEN_BASELINE_LIST UNIX_COMMAND
    "${YINPANQIMEN_BASELINE_FLAGS}")
add_compile_options(${YINPANQIMEN_BASELINE_LIST})

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "构建类型" FORCE)
endif()

# ---- libliui：只读引用源码树与它已构建的共享库 ----
# libliui 没有安装到系统，build 树里也没有导出的 Targets 文件，所以这里手工
# 声明 imported target；不改 libliui 仓库、不重编它。
set(LIBLIUI_ROOT "$ENV{HOME}/jing/libliui"
    CACHE PATH "libliui 源码树（含 include/libliui/xun.hpp）")
set(LIBLIUI_BUILD "${LIBLIUI_ROOT}/build"
    CACHE PATH "libliui 构建目录（含 liblibliui_*.so）")

foreach(_lib core ui)
    if(NOT EXISTS "${LIBLIUI_BUILD}/liblibliui_${_lib}.so")
        message(FATAL_ERROR
                "找不到 liblibliui_${_lib}.so：${LIBLIUI_BUILD}（先构建 libliui）")
    endif()
endforeach()

add_library(libliui::core SHARED IMPORTED)
set_target_properties(libliui::core PROPERTIES
    IMPORTED_LOCATION "${LIBLIUI_BUILD}/liblibliui_core.so"
    INTERFACE_INCLUDE_DIRECTORIES "${LIBLIUI_ROOT}/include")

add_library(libliui::agency SHARED IMPORTED)
set_target_properties(libliui::agency PROPERTIES
    IMPORTED_LOCATION "${LIBLIUI_BUILD}/liblibliui_agency.so"
    INTERFACE_INCLUDE_DIRECTORIES "${LIBLIUI_ROOT}/include")

add_library(libliui::agency_host SHARED IMPORTED)
set_target_properties(libliui::agency_host PROPERTIES
    IMPORTED_LOCATION "${LIBLIUI_BUILD}/liblibliui_agency_host.so"
    INTERFACE_INCLUDE_DIRECTORIES "${LIBLIUI_ROOT}/include"
    INTERFACE_LINK_LIBRARIES libliui::agency)

find_package(nlohmann_json REQUIRED)
find_package(CURL REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)

add_library(libliui::ui SHARED IMPORTED)
set_target_properties(libliui::ui PROPERTIES
    IMPORTED_LOCATION "${LIBLIUI_BUILD}/liblibliui_ui.so"
    INTERFACE_INCLUDE_DIRECTORIES "${LIBLIUI_ROOT}/include"
    INTERFACE_LINK_LIBRARIES libliui::core)

set(CMAKE_BUILD_RPATH "${LIBLIUI_BUILD}")
set(CMAKE_INSTALL_RPATH "${LIBLIUI_BUILD}")

# ---- 领域依赖：项目内固定前缀（scripts/build-deps.sh 安装）----
list(APPEND CMAKE_PREFIX_PATH "${CMAKE_SOURCE_DIR}/_prefix")
find_package(qimen CONFIG REQUIRED)
find_package(ZLIB REQUIRED)
find_package(Threads REQUIRED)

# ---- 前端 ----
add_executable(yinpanqimen
    src/main.cpp
    src/scene.cpp
    src/leaves.cpp
    src/terms.cpp
    src/agency.cpp
    src/history.cpp
    src/history_http.cpp
    src/instance.cpp
)
yinpanqimen_target(yinpanqimen)
target_compile_definitions(yinpanqimen PRIVATE
    YINPANQIMEN_HELP_DIR="${CMAKE_SOURCE_DIR}/assets/help")
target_link_libraries(yinpanqimen PRIVATE
    libliui::ui
    libliui::core
    libliui::agency_host
    libliui::agency
    Qimen::Core
    nlohmann_json::nlohmann_json
    CURL::libcurl
    PkgConfig::XKBCOMMON
    ZLIB::ZLIB
    Threads::Threads
)

# 窗口边框探针：客户端装饰 + 阴影边距下公开 API 的实际行为。
add_executable(yinpanqimen_frame_probe tools/probe_frame.cpp)
yinpanqimen_target(yinpanqimen_frame_probe)
target_include_directories(yinpanqimen_frame_probe PRIVATE src)
target_link_libraries(yinpanqimen_frame_probe PRIVATE
    libliui::core
    ZLIB::ZLIB
)

# headless 布局探针：不开窗口，只 solve 并打印节点 box。
add_executable(yinpanqimen_probe tools/probe_layout.cpp)
yinpanqimen_target(yinpanqimen_probe)
target_sources(yinpanqimen_probe PRIVATE src/scene.cpp src/terms.cpp
    src/history.cpp)
target_include_directories(yinpanqimen_probe PRIVATE src)
target_link_libraries(yinpanqimen_probe PRIVATE
    libliui::ui
    libliui::core
    Qimen::Core
    nlohmann_json::nlohmann_json
)
