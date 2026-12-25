@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"

where gcc >nul 2>nul
if errorlevel 1 (
    echo gcc bulunamadi. MinGW-w64 kurulu ve PATH icinde olmali.
    exit /b 1
)

set FLAGS=-std=c11 -O2 -Wall -Wextra
if /i "%~1"=="test" goto test

set SOURCES=
for %%f in (src\*.c) do set SOURCES=!SOURCES! %%f
gcc %FLAGS% %SOURCES% -o notdefteri.exe -lshell32
if errorlevel 1 exit /b 1
echo Hazir: notdefteri.exe
exit /b 0

:test
gcc %FLAGS% tests\test_editor.c src\utf8.c src\buffer.c src\cursor.c src\undo.c src\editor.c src\file.c -o test_editor.exe
if errorlevel 1 exit /b 1
.\test_editor.exe
exit /b %errorlevel%
