cmake_minimum_required(VERSION 3.24)
project(OptixPathTracer LANGUAGES CXX)
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use a 64-bit Windows toolchain.")
endif()

find_package(CUDAToolkit 12.8 REQUIRED)
set(OPTIX_ROOT "" CACHE PATH "OptiX 9.x SDK or optix-dev checkout")
find_path(OPTIX_INCLUDE_DIR optix.h HINTS "${OPTIX_ROOT}" "$ENV{OPTIX_ROOT}"
    "$ENV{ProgramData}/NVIDIA Corporation/OptiX SDK 9.1.0"
    "$ENV{ProgramData}/NVIDIA Corporation/OptiX SDK 9.0.0"
    PATH_SUFFIXES include)
if(NOT OPTIX_INCLUDE_DIR)
    message(FATAL_ERROR "Set OPTIX_ROOT to an OptiX 9.x distribution containing include/optix.h.")
endif()

get_filename_component(HOST_COMPILER_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
set(PTX "${CMAKE_CURRENT_BINARY_DIR}/bin/path_tracer.ptx")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin")
if(DEFINED ENV{SIMULATION_TOOLS})
    file(TO_CMAKE_PATH "$ENV{SIMULATION_TOOLS}" shared_tools)
    add_custom_command(OUTPUT "${PTX}"
        COMMAND "${shared_tools}/python/python.exe" "${shared_tools}/compile-nvrtc.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/device.cu" "${PTX}"
        DEPENDS src/device.cu src/shared.h "${shared_tools}/compile-nvrtc.py"
        VERBATIM)
else()
    add_custom_command(OUTPUT "${PTX}"
        COMMAND "${CUDAToolkit_NVCC_EXECUTABLE}" --ptx --std=c++17 --gpu-architecture=compute_75
            -ccbin "${HOST_COMPILER_DIR}" "-I${OPTIX_INCLUDE_DIR}"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/device.cu" -o "${PTX}"
        DEPENDS src/device.cu src/shared.h
        VERBATIM)
endif()
add_custom_target(PathTracerPTX DEPENDS "${PTX}")
add_executable(OptixPathTracer WIN32 src/main.cpp src/renderer.cpp)
add_dependencies(OptixPathTracer PathTracerPTX)
target_compile_features(OptixPathTracer PRIVATE cxx_std_17)
target_compile_definitions(OptixPathTracer PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_include_directories(OptixPathTracer PRIVATE "${OPTIX_INCLUDE_DIR}")
target_link_libraries(OptixPathTracer PRIVATE CUDA::cuda_driver windowscodecs ole32 uuid shell32 user32 gdi32 advapi32 comdlg32)
set_target_properties(OptixPathTracer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bin/$<0:>")
