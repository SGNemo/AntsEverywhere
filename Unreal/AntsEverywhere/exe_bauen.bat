@echo off
rem Baut AntsEverywhere als eigenstaendiges Spiel (.exe) fuer Windows.
rem Doppelklick genuegt. Dauert beim ersten Mal 20-60 Minuten (laeuft mit niedriger Prioritaet, der PC bleibt benutzbar).
rem Ergebnis: Ordner "AntsEverywhere-Spiel" neben dem Ordner "Unreal" (darin Windows\AntsEverywhere.exe).
rem Vorher das Projekt einmal im Editor geoeffnet haben (dann sind Materialien und Szene angelegt).
setlocal
set "UE=G:\UnrealEngine\UE_5.9"
if not "%UE_ROOT%"=="" set "UE=%UE_ROOT%"
if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
  echo Unreal 5.9 nicht gefunden unter %UE%
  echo Bitte oben in dieser Datei den Pfad bei "set UE=" anpassen.
  pause
  exit /b 1
)
set "PROJ=%~dp0AntsEverywhere.uproject"
set "OUT=%~dp0..\..\AntsEverywhere-Spiel"
echo Baue AntsEverywhere.exe nach %OUT% ...
start "" /low /wait /b cmd /c call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%PROJ%" -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive -archivedirectory="%OUT%" -nop4 -utf8output -unattended -noP4
if errorlevel 1 (
  echo.
  echo FEHLER beim Bauen. Bitte das Fenster abfotografieren oder die Datei
  echo %%APPDATA%%\Unreal Engine\AutomationTool\Logs\...\Log.txt an Claude schicken.
  pause
  exit /b 1
)
echo.
echo Fertig: %OUT%\Windows\AntsEverywhere.exe
pause
