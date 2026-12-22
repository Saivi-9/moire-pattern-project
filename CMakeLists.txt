cmake_minimum_required(VERSION 3.25)

project(MoireLab LANGUAGES CXX)

# Only enable Debug and Release builds
set(CMAKE_CONFIGURATION_TYPES Debug Release)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- 1. Source files ---
set(APP_SOURCES
    Source/Application.h
    Source/Application.cpp
    Source/Main.cpp
)

# --- 2. GORGON FRAMEWORK ---
if(WIN32 AND EXISTS "C:/Program Files (x86)/Gorgon")
    list(APPEND CMAKE_PREFIX_PATH "C:/Program Files (x86)/Gorgon")
endif()

if(NOT TARGET Gorgon::Gorgon)
    find_package(Gorgon REQUIRED)
endif()

# --- 3. THE EXECUTABLE ---
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
add_executable(${PROJECT_NAME} WIN32 ${APP_SOURCES})
target_link_libraries(${PROJECT_NAME} PRIVATE Gorgon::Gorgon)

# Set output to the local 'Bin' folder for easy access during development
set_target_properties(${PROJECT_NAME} PROPERTIES
    DEBUG_POSTFIX "_d"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/Bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_CURRENT_SOURCE_DIR}/Bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_SOURCE_DIR}/Bin"
)

# --- 4. PACKAGING ---
set(CPACK_PACKAGE_NAME "${PROJECT_NAME}")
set(CPACK_PACKAGE_VENDOR "MoireLab")
set(CPACK_PACKAGE_VERSION "1.0.0")
set(CPACK_GENERATOR "ZIP;TGZ")
include(CPack)
