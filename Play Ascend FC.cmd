@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if exist "%LocalAppData%\Programs\Python\Python312\python.exe" (
    "%LocalAppData%\Programs\Python\Python312\python.exe" -B agent\play.py
) else (
    where py.exe >nul 2>&1
    if errorlevel 1 (
        python -B agent\play.py
    ) else (
        py -3 -B agent\play.py
    )
)
if errorlevel 1 pause
