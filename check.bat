@echo off
setlocal
cd /d "%~dp0"
set "OUT=%TEMP%\FrameLeaf-test-%RANDOM%-%RANDOM%"
mkdir "%OUT%" || goto fail
start "" /wait "%CD%\FrameLeaf.exe" --check "%CD%\examples\three-frames.mp4" 16 "%OUT%"
if errorlevel 1 goto fail
if not exist "%OUT%\FrameLeaf 1\001_*.png" goto fail
if not exist "%OUT%\FrameLeaf 1\003_*.png" goto fail
if not exist "%OUT%\FrameLeaf 1\Sheet.png" goto fail
if not exist "%OUT%\FrameLeaf 1\Frames.zip" goto fail
start "" /wait "%CD%\FrameLeaf.exe" --check "%CD%\examples\timeline-73s.mp4" 16 "%OUT%"
if errorlevel 1 goto fail
if not exist "%OUT%\FrameLeaf 2\001_*.png" goto fail
if not exist "%OUT%\FrameLeaf 2\016_00-01-*.png" goto fail
if not exist "%OUT%\FrameLeaf 2\Sheet.png" goto fail
if not exist "%OUT%\FrameLeaf 2\Frames.zip" goto fail
echo PASS: two sample exports are ready in "%OUT%"
start "" "%OUT%"
pause
exit /b 0
:fail
echo FAIL: check the sample files, Windows Media Foundation and write permissions.
echo Test folder: "%OUT%"
pause
exit /b 1
