@echo off
rem Baut AntsEverywhere als eigenstaendiges Spiel (.exe) fuer Windows. Doppelklick genuegt.
rem   exe_bauen.bat          fertige Fassung zum Weitergeben  -> Ordner "AntsEverywhere-Spiel"
rem   exe_bauen.bat test     Testfassung mit Log und Konsole  -> Ordner "AntsEverywhere-Test"
rem   Zusatz "still"         wartet am Ende nicht auf eine Taste (fuer Claude)
rem Dauert beim ersten Mal 20-60 Minuten (laeuft mit niedriger Prioritaet, der PC bleibt benutzbar).
rem Vorher das Projekt einmal im Editor geoeffnet haben (dann sind Materialien und Szene angelegt), Editor schliessen.
setlocal
echo Hinweis: Diese Datei BAUT das Spiel, sie startet es nicht.
echo Zum Spielen: Verknuepfung "AntsEverywhere" auf dem Desktop oder AntsEverywhere-Spiel\Windows\AntsEverywhere.exe
echo.
set "WARTEN=pause"
set "ART=Shipping"
set "NAME=AntsEverywhere-Spiel"
:argumente
if "%~1"=="" goto los
if /i "%~1"=="still" set "WARTEN=rem"
if /i "%~1"=="test" set "ART=Development"
if /i "%~1"=="test" set "NAME=AntsEverywhere-Test"
rem /1: %0 bleibt stehen, sonst zeigt %~dp0 unten auf den falschen Ordner
shift /1
goto argumente
:los
set "UE=G:\UnrealEngine\UE_5.9"
if not "%UE_ROOT%"=="" set "UE=%UE_ROOT%"
if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
  echo Unreal 5.9 nicht gefunden unter %UE%
  echo Bitte oben in dieser Datei den Pfad bei "set UE=" anpassen.
  %WARTEN%
  exit /b 1
)
set "PROJ=%~dp0AntsEverywhere.uproject"
set "PY=%UE%\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
rem Unreal 5.9 legt Python in einen Unterordner mit der Versionsnummer (z. B. Python3\3.13\Win64)
if not exist "%PY%" for /d %%D in ("%UE%\Engine\Binaries\ThirdParty\Python3\*") do if exist "%%~D\Win64\python.exe" set "PY=%%~D\Win64\python.exe"
for %%I in ("%~dp0..\..") do set "OUT=%%~fI\%NAME%"
"%PY%" "%~dp0exe_pruefen.py" vorher
if errorlevel 1 (
  %WARTEN%
  exit /b 1
)
echo Baue AntsEverywhere.exe (%ART%) nach %OUT% ...
start "" /low /wait /b cmd /c call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%PROJ%" -platform=Win64 -clientconfig=%ART% -build -cook -stage -pak -iostore -prereqs -nodebuginfo -archive -archivedirectory="%OUT%" -nop4 -utf8output -unattended -UbtArgs="-NoUBA -MaxParallelActions=6"
if errorlevel 1 (
  echo.
  echo FEHLER beim Bauen. Bitte das Fenster abfotografieren oder die Datei
  echo %%APPDATA%%\Unreal Engine\AutomationTool\Logs\...\Log.txt an Claude schicken.
  %WARTEN%
  exit /b 1
)
echo.
"%PY%" "%~dp0exe_pruefen.py" nachher "%OUT%"
if errorlevel 1 (
  %WARTEN%
  exit /b 1
)
echo Fertig: %OUT%\Windows\AntsEverywhere.exe
%WARTEN%
