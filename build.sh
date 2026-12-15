#!/bin/sh
set -e
x86_64-w64-mingw32-windres --preprocessor=x86_64-w64-mingw32-gcc-posix --preprocessor-arg=-E --preprocessor-arg=-xc FrameLeaf.rc -O coff -o /tmp/frameleaf-res.o
${CXX:-x86_64-w64-mingw32-g++-posix} -std=c++17 -Wall -Wextra -O2 -s -static -mwindows -municode -o FrameLeaf.exe main.cpp /tmp/frameleaf-res.o -lmfreadwrite -lmfplat -lmfuuid -lgdiplus -lshell32 -lole32 -luuid -lcomdlg32 -lgdi32 -lcomctl32
