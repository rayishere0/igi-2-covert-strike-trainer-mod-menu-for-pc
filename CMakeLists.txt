# CMakeLists.txt — build IGI2Trainer.exe with MinGW (32-bit).
#
#   cmake -B build -G "MinGW Makefiles" -DCMAKE_C_COMPILER=i686-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=i686-w64-mingw32-g++
#   cmake --build build
#
# Produces build/IGI2Trainer.exe (32-bit, static libgcc/libstdc++ so it
# runs on any Windows without extra DLLs).  Plain Win32 API only — no
# external dependencies.  The trainer must be 32-bit to match the retail
# igi2.exe (a 32-bit game); use the i686-w64-mingw32 toolchain, not x86_64.
cmake_minimum_required(VERSION 3.15)
project(IGI2Trainer CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(IGI2Trainer WIN32
    main.cpp
    trainer.cpp
)

target_compile_definitions(IGI2Trainer PRIVATE
    _WIN32_WINNT=0x0601
    WIN32_LEAN_AND_MEAN
)

target_link_libraries(IGI2Trainer PRIVATE user32 gdi32)

# Static runtime + GUI subsystem (MinGW only — MSVC uses /MT and
# /SUBSYSTEM:WINDOWS from build.bat instead).
#   - -mwindows  : Windows GUI subsystem (no console window).  This is
#     needed explicitly because the WIN32 keyword in add_executable only
#     adds it when CMAKE_SYSTEM_NAME is Windows (i.e. with a MinGW
#     toolchain file); a plain cross-compile from Linux lands as a
#     console exe without it.
#   - -static-libgcc -static-libstdc++ : no libgcc/libstdc++ DLLs, so the
#     exe is truly standalone.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(IGI2Trainer PRIVATE
        -mwindows -static-libgcc -static-libstdc++)
endif()

# Keep the output name clean and next to the build dir for easy copying.
set_target_properties(IGI2Trainer PROPERTIES OUTPUT_NAME "IGI2Trainer")
