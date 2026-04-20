$ErrorActionPreference = "Stop"

Set-Location $PSScriptRoot

if (-not (Test-Path .\c_backend\minesweeper.exe)) {
  Write-Host "尚未編譯 C 後端，先執行： .\\c_backend\\build.ps1" -ForegroundColor Yellow
  exit 1
}

python -m pip install -r .\requirements.txt
python .\app.py

