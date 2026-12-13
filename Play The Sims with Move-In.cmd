@echo off
setlocal
set "PYTHONPATH=%LOCALAPPDATA%\SimsNeighborhoodMoveIn\python;%PYTHONPATH%"
set "SIMS_EXE=%ProgramFiles(x86)%\Steam\steamapps\common\The Sims Legacy Collection\Sims.exe"
if not "%~1"=="" set "SIMS_EXE=%~1"
python "%~dp0launch_map_move_in.py" "%SIMS_EXE%"
if errorlevel 1 pause
