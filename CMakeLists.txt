cmake_minimum_required(VERSION 4.4)
project(png_to_ico C)

set(CMAKE_C_STANDARD 23)

add_executable(png_to_ico pngtoico.c
        png2ico.h
        cli.c)

target_compile_options(png_to_ico PRIVATE -Wswitch)
