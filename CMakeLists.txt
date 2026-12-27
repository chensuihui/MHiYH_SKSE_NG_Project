cmake_minimum_required(VERSION 3.24)

project(
    MHiYH
    VERSION 0.6.4.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

find_package(CommonLibSSE CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

add_commonlibsse_plugin(
    ${PROJECT_NAME}
    AUTHOR "MHiYH Project"
    SOURCES
        src/Database.cpp
        src/LinkedRefs.cpp
        src/Papyrus.cpp
        src/Plugin.cpp
        src/PrismaUI.cpp
        src/Serialization.cpp
        src/Scheduler.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE include)
target_link_libraries(${PROJECT_NAME} PRIVATE nlohmann_json::nlohmann_json)
target_precompile_headers(${PROJECT_NAME} PRIVATE include/PCH.h)
target_compile_definitions(
    ${PROJECT_NAME}
    PRIVATE
        _UNICODE
        UNICODE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        MMTYH_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
        MMTYH_VERSION_MINOR=${PROJECT_VERSION_MINOR}
        MMTYH_VERSION_PATCH=${PROJECT_VERSION_PATCH}
        MMTYH_VERSION_TWEAK=${PROJECT_VERSION_TWEAK}
)

if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /permissive- /Zc:preprocessor /utf-8)
endif()

# Stage the native plugin for packaging.
add_custom_command(
    TARGET ${PROJECT_NAME}
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/runtime/SKSE/Plugins"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:${PROJECT_NAME}>"
        "${CMAKE_CURRENT_SOURCE_DIR}/runtime/SKSE/Plugins/$<TARGET_FILE_NAME:${PROJECT_NAME}>"
    COMMENT "Staging MHiYH.dll in runtime/SKSE/Plugins"
)

source_group(
    TREE "${CMAKE_CURRENT_SOURCE_DIR}"
    FILES
        include/PCH.h
        include/MMTYH/Database.h
        include/MMTYH/LinkedRefs.h
        include/MMTYH/Papyrus.h
        include/MMTYH/Plugin.h
        include/MMTYH/PrismaUI.h
        include/PrismaUI_API.h
        include/MMTYH/Serialization.h
        include/MMTYH/Scheduler.h
        include/MMTYH/Types.h
        src/Database.cpp
        src/LinkedRefs.cpp
        src/Papyrus.cpp
        src/Plugin.cpp
        src/PrismaUI.cpp
        src/Serialization.cpp
        src/Scheduler.cpp
)
