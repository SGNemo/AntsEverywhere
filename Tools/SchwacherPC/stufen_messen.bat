@echo off
rem Misst alle vier Grafikstufen auf diesem PC, danach noch einmal mit gebremstem Prozessor (wie ein schwaecherer PC).
rem Vorher: Projekt gebaut, Unreal-Editor zu. Dauert 8 bis 10 Minuten. Es oeffnen sich nacheinander drei Spielfenster und schliessen sich selbst.
rem Ergebnis: Ordner Unreal\AntsEverywhere\Saved\AntBench, je Lauf eine bench_*.md
setlocal
set "UE=G:\UnrealEngine\UE_5.9"
if not "%UE_ROOT%"=="" set "UE=%UE_ROOT%"
set "EXE=%UE%\Engine\Binaries\Win64\UnrealEditor.exe"
set "PROJ=%~dp0..\..\Unreal\AntsEverywhere\AntsEverywhere.uproject"
if not exist "%EXE%" (
  echo Unreal 5.9 nicht gefunden unter %UE%
  exit /b 1
)
call :lauf "alle Kerne" ""
call :lauf "4 Kerne, 8 Threads" "/affinity FF"
call :lauf "2 Kerne, 4 Threads" "/affinity F"
echo Fertig.
exit /b 0

:lauf
echo Lauf: %~1
start "" /wait %~2 "%EXE%" "%PROJ%" -game -windowed -ResX=1920 -ResY=1080 -nosplash -OhneMenue -ExecCmds="ant.bench 2000 stufen quit"
exit /b 0
