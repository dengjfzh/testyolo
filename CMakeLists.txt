cmake_minimum_required(VERSION 3.16)
project(testyolo VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# 查找 Qt6 组件
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)

# 使用 PkgConfig 查找 FFmpeg（一行搞定）
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFmpeg REQUIRED IMPORTED_TARGET
    libavcodec
    libavformat
    libavutil
    libswscale
    libswresample
)

# 查找 ONNX Runtime 组件
find_package(onnxruntime REQUIRED)


# 定义可执行文件
add_executable(${PROJECT_NAME}
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
)

# 链接 Qt6 库
target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)

# 链接 FFmpeg 库（使用 IMPORTED_TARGET）
target_link_libraries(${PROJECT_NAME} PRIVATE PkgConfig::FFmpeg)

# 链接 ONNX Runtime 库
target_link_libraries(${PROJECT_NAME} PRIVATE onnxruntime::onnxruntime)


# 关闭优化并添加调试符号（便于调试）
target_compile_options(${PROJECT_NAME} PRIVATE -O0 -g3 -DDEBUG)
target_link_options(${PROJECT_NAME} PRIVATE -O0)
