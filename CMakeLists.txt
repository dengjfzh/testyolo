cmake_minimum_required(VERSION 3.16)
project(testyolo VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# 查找 Boost.dll
if(POLICY CMP0167)
    cmake_policy(SET CMP0167 NEW)
endif()
find_package(Boost REQUIRED)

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

# 查找 NCNN 组件
find_package(PkgConfig REQUIRED)
pkg_check_modules(NCNN ncnn)

# 查找 Vulkan 相关库（NCNN Vulkan 支持需要）
# 当 NCNN 从源码编译带 Vulkan 支持时，需要手动链接这些库
find_library(GLSLANG_SPIRV_LIB glslang SPIRV)
find_library(GLSLANG_LIB glslang)
find_library(GLSLANG_RESOURCE_LIB glslang-default-resource-limits)
find_library(SPIRV_LIB SPIRV)
find_library(SPIRV_TOOLS_LIB SPIRV-Tools)
find_library(SPIRV_TOOLS_OPT_LIB SPIRV-Tools-opt)

if(NCNN_FOUND)
    # 使用 PkgConfig 找到的 NCNN
    add_library(ncnn::ncnn INTERFACE IMPORTED)
    target_include_directories(ncnn::ncnn INTERFACE ${NCNN_INCLUDE_DIRS})
    
    # 构建链接库列表
    set(NCNN_LINK_LIBS ${NCNN_LIBRARIES})
    
    # 如果找到 glslang 等 Vulkan 相关库，添加它们
    # 这解决了 "undefined reference to glslang::..." 链接错误
    if(GLSLANG_SPIRV_LIB)
        list(APPEND NCNN_LINK_LIBS ${GLSLANG_SPIRV_LIB})
    endif()
    if(GLSLANG_LIB)
        list(APPEND NCNN_LINK_LIBS ${GLSLANG_LIB})
    endif()
    if(GLSLANG_RESOURCE_LIB)
        list(APPEND NCNN_LINK_LIBS ${GLSLANG_RESOURCE_LIB})
    endif()
    if(SPIRV_LIB)
        list(APPEND NCNN_LINK_LIBS ${SPIRV_LIB})
    endif()
    if(SPIRV_TOOLS_LIB)
        list(APPEND NCNN_LINK_LIBS ${SPIRV_TOOLS_LIB})
    endif()
    if(SPIRV_TOOLS_OPT_LIB)
        list(APPEND NCNN_LINK_LIBS ${SPIRV_TOOLS_OPT_LIB})
    endif()
    
    target_link_libraries(ncnn::ncnn INTERFACE ${NCNN_LINK_LIBS})
    set(NCNN_AVAILABLE TRUE)
    message(STATUS "NCNN found - object detection enabled")
    message(STATUS "NCNN link libs: ${NCNN_LINK_LIBS}")
else()
    # 尝试 find_package 方式
    find_package(ncnn QUIET)
    if(ncnn_FOUND)
        target_link_libraries(${PROJECT_NAME} PRIVATE ncnn::ncnn)
        set(NCNN_AVAILABLE TRUE)
        message(STATUS "NCNN found via find_package - object detection enabled")
    else()
        set(NCNN_AVAILABLE FALSE)
        message(WARNING "NCNN not found - object detection will be disabled")
        message(WARNING "To enable NCNN support:")
        message(WARNING "  1. Install NCNN: sudo apt-get install libncnn-dev (Ubuntu/Debian)")
        message(WARNING "  2. Or build from source: https://github.com/Tencent/ncnn")
    endif()
endif()

# 查找 OpenMP（NCNN 需要）
# 解决 "undefined reference to omp_get_num_threads" 错误
find_package(OpenMP QUIET)
if(OpenMP_CXX_FOUND)
    message(STATUS "OpenMP found - required for NCNN")
else()
    message(WARNING "OpenMP not found - NCNN may not work correctly")
endif()


# 定义可执行文件
add_executable(${PROJECT_NAME}
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
)

# 链接 Boost.dll
target_compile_definitions(${PROJECT_NAME} PRIVATE BOOST_DLL_USE_STD_FS)
target_link_libraries(${PROJECT_NAME} PRIVATE Boost::boost)

# 链接 Qt6 库
target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)

# 链接 FFmpeg 库（使用 IMPORTED_TARGET）
target_link_libraries(${PROJECT_NAME} PRIVATE PkgConfig::FFmpeg)

# 链接 NCNN 库（如果找到）
if(NCNN_FOUND)
    target_link_libraries(${PROJECT_NAME} PRIVATE ncnn::ncnn)
    target_compile_definitions(${PROJECT_NAME} PRIVATE NCNN_AVAILABLE)
    # NCNN 需要 OpenMP
    if(OpenMP_CXX_FOUND)
        target_link_libraries(${PROJECT_NAME} PRIVATE OpenMP::OpenMP_CXX)
    endif()
    message(STATUS "NCNN found - object detection enabled")
elseif(ncnn_FOUND)
    target_link_libraries(${PROJECT_NAME} PRIVATE ncnn::ncnn)
    target_compile_definitions(${PROJECT_NAME} PRIVATE NCNN_AVAILABLE)
    # NCNN 需要 OpenMP
    if(OpenMP_CXX_FOUND)
        target_link_libraries(${PROJECT_NAME} PRIVATE OpenMP::OpenMP_CXX)
    endif()
    message(STATUS "NCNN found via find_package - object detection enabled")
else()
    message(WARNING "NCNN not found - object detection will be disabled")
    message(WARNING "To enable NCNN support:")
    message(WARNING "  1. Install NCNN: sudo apt-get install libncnn-dev (Ubuntu/Debian)")
    message(WARNING "  2. Or build from source: https://github.com/Tencent/ncnn")
endif()


# 关闭优化并添加调试符号（便于调试）
target_compile_options(${PROJECT_NAME} PRIVATE -O0 -g3 -DDEBUG)
target_link_options(${PROJECT_NAME} PRIVATE -O0)
