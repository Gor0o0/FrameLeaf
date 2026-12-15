@echo off
cd /d "%~dp0"
windres FrameLeaf.rc -O coff -o frameleaf-res.o || exit /b 1
g++ -std=c++17 -Wall -Wextra -O2 -s -static -mwindows -municode -o FrameLeaf.exe main.cpp frameleaf-res.o -lmfreadwrite -lmfplat -lmfuuid -lgdiplus -lshell32 -lole32 -luuid -lcomdlg32 -lgdi32 -lcomctl32 || exit /b 1
echo FrameLeaf.exe ready.
