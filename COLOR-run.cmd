@echo off
rem Color Splash port: starts the task watcher (win\watch.ps1). It runs win\task.ps1 when win\task.go appears.
start "Color Splash port watcher" powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0win\watch.ps1"
