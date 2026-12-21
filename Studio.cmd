@echo off
setlocal
cd /d "%~dp0"
if exist ".venv\Scripts\python.exe" (
    ".venv\Scripts\python.exe" scripts\studio.py %*
) else (
    where python >nul 2>nul
    if not errorlevel 1 (
        python scripts\studio.py %*
    ) else (
        uv run --locked --python-preference only-managed python scripts\studio.py %*
    )
)
if errorlevel 1 (
    echo Studio failed to start. Check the compiler and GPU log above.
    pause
    exit /b 1
)
