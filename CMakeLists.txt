cmake_minimum_required(VERSION 3.25)

project(SimpleCamera VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

# One DLL for SE and AE. VR has a different camera and is not supported.
set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)

add_subdirectory(extern/CommonLibSSE-NG CommonLibSSE EXCLUDE_FROM_ALL)
include(extern/CommonLibSSE-NG/cmake/CommonLibSSE.cmake)

add_commonlibsse_plugin(
	${PROJECT_NAME}
	USE_ADDRESS_LIBRARY
	SOURCES
		src/main.cpp
		src/CameraLag.cpp
		src/Menu.cpp
		src/Settings.cpp
		src/ShoulderOffsets.cpp
)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)
target_compile_definitions(${PROJECT_NAME} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(${PROJECT_NAME} PRIVATE src)
target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE extern/SKSEMenuFramework)
target_compile_options(${PROJECT_NAME} PRIVATE /W4 /Zi)
# Symbols, so that crash logs name the function. The DLL itself only stores the file name of the PDB.
target_link_options(${PROJECT_NAME} PRIVATE /DEBUG /OPT:REF /OPT:ICF /PDBALTPATH:%_PDB%)

# The smoothing maths, tested without the game.
enable_testing()
add_executable(LagFilterTests tests/LagFilterTests.cpp)
target_compile_options(LagFilterTests PRIVATE /W4)
add_test(NAME LagFilter COMMAND LagFilterTests)
