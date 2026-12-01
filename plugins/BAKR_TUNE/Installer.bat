@echo off
REM Installation automatique du plugin (demande les droits administrateur)
net session >nul 2>&1 || (powershell -Command "Start-Process -FilePath %~f0 -Verb RunAs" & exit /b)
xcopy /E /I /Y "%~dp0BAKR TUNE.vst3" "C:\Program Files\Common Files\VST3\BAKR TUNE.vst3"
if errorlevel 1 (echo ERREUR : copie impossible. & pause & exit /b 1)
echo.
echo BAKR TUNE est installe dans C:\Program Files\Common Files\VST3
echo Dans FL Studio : Options ^> Manage plugins ^> Find installed plugins.
echo Puis mets-le en PREMIER slot du Mixer sur ta piste de voix.
pause
