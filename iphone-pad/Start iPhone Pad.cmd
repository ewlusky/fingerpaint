@echo off
rem Starts the iPhone Pad bridge: keep this window open while you play. Close it (or press Ctrl+C) to stop.
cd /d "%~dp0"
title iPhone Pad bridge
where node >nul 2>nul || (echo Node.js is not installed: get the LTS from https://nodejs.org/ and run this again. & pause & exit /b 1)
if not exist "node_modules\ws\package.json" (
  echo Getting the bridge's parts, one time only...
  call npm install --no-audit --no-fund || (echo npm install failed. & pause & exit /b 1)
)
node bridge.mjs --open %*
pause
