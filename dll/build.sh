#!/bin/sh
# Build version.dll with 32-bit MinGW-w64 (Linux: apt install g++-mingw-w64-i686)
i686-w64-mingw32-g++ -shared -O2 -s -static -static-libgcc -static-libstdc++ -o version.dll outline.cpp version.def -ld3d9
