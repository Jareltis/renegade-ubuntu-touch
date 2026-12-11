@echo off
rem Starts the port inside WSL (see README.md in this folder). Adjust the distribution name and the
rem two paths. Close the game window to quit.
title Renegade (port)
wsl.exe -d Ubuntu-24.04 -- env GGC_BUILD=/home/me/renegade-ubuntu-touch/build/linux64 "GGC_DATA=/mnt/c/Program Files (x86)/Steam/steamapps/common/Command & Conquer Renegade" bash /home/me/renegade-ubuntu-touch/ubuntu-touch/tools/pc-wsl/play.sh %*
if errorlevel 1 pause
