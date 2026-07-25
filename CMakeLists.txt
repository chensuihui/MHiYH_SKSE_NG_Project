cmake_minimum_required(VERSION 3.24)

project(
    MHiYH
    VERSION 0.2.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

find_package(CommonLibSSE CONFIG REQUIRED)

add_commonlibsse_plugin(
    ${PROJECT_NAME}
    AUTHOR "MHiYH Project"
    SOURCES
        src/Database.cpp
        src/LinkedRefs.cpp
        src/Papyrus.cpp
        src/Plugin.cpp
        src/Serialization.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE include)
target_precompile_headers(${PROJECT_NAME} PRIVATE include/PCH.h)
target_compile_definitions(
    ${PROJECT_NAME}
    PRIVATE
        _UNICODE
        UNICODE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
)

if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /permissive- /Zc:preprocessor /utf-8)
endif()

source_group(
    TREE "${CMAKE_CURRENT_SOURCE_DIR}"
    FILES
        include/PCH.h
        include/MMTYH/Database.h
        include/MMTYH/LinkedRefs.h
        include/MMTYH/Papyrus.h
        include/MMTYH/Plugin.h
        include/MMTYH/Serialization.h
        include/MMTYH/Types.h
        src/Database.cpp
        src/LinkedRefs.cpp
        src/Papyrus.cpp
        src/Plugin.cpp
        src/Serialization.cpp
)
