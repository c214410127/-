$ErrorActionPreference = 'Stop'

Set-Location $PSScriptRoot

$gccExe = 'C:\Users\TKU\Downloads\MinGW\MinGW\bin\gcc.exe'
$mingwBin = 'C:\Users\TKU\Downloads\MinGW\MinGW\bin'
if (-not (Test-Path $gccExe)) {
  Write-Host 'gcc.exe not found at:' -ForegroundColor Yellow
  Write-Host ('  ' + $gccExe) -ForegroundColor Yellow
  Write-Host 'Fix the path in c_backend\\build.ps1 or add MinGW\\bin to PATH.' -ForegroundColor Yellow
  exit 1
}

if (-not ($env:Path -like ($mingwBin + '*'))) {
  $env:Path = ($mingwBin + ';' + $env:Path)
}

& $gccExe -O2 -std=c11 -Wall -Wextra -o minesweeper.exe .\minesweeper.c
Write-Host 'OK: built minesweeper.exe' -ForegroundColor Green

