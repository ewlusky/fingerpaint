@echo off
rem One time: lets the iPhone on your home network reach the bridge. Adds one Windows Firewall rule for TCP ports 8080
rem and 8443 on private networks only (your home network). Windows asks for permission first.
net session >nul 2>&1
if errorlevel 1 (
  powershell -NoProfile -Command "Start-Process -Verb RunAs -FilePath '%~f0'"
  exit /b
)
netsh advfirewall firewall delete rule name="iPhone Pad bridge" >nul 2>&1
netsh advfirewall firewall add rule name="iPhone Pad bridge" dir=in action=allow protocol=TCP localport=8080,8443 profile=private
if errorlevel 1 (echo The rule was not added. & pause & exit /b 1)
echo Done: the iPhone can reach the bridge on your home network.
pause
