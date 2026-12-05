cmake_minimum_required(VERSION 4.4)
project(png_to_ico C)

set(CMAKE_C_STANDARD 23)

add_executable(png_to_ico
        includes/png2ico.h
        src/png2ico.c
        src/cli.c)
target_include_directories(png_to_ico PRIVATE includes)
target_compile_options(png_to_ico PRIVATE -Wswitch)
