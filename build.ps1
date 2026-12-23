# Builds ThorHammerEverywhere.asi (32-bit DLL) with Zig.
# Usage: .\build.ps1 [-Zig path\to\zig.exe]
param([string]$Zig = "zig")
$ErrorActionPreference = "Stop"
$out = Join-Path $PSScriptRoot "build"
New-Item -ItemType Directory $out -Force | Out-Null
& $Zig cc -target x86-windows-gnu -O2 -shared -s -Wall `
    -o (Join-Path $out "ThorHammerEverywhere.asi") (Join-Path $PSScriptRoot "src\ThorHammerEverywhere.c")
if ($LASTEXITCODE) { exit $LASTEXITCODE }
Copy-Item (Join-Path $PSScriptRoot "src\ThorHammerEverywhere.ini") $out -Force
Remove-Item (Join-Path $out "*.lib") -ErrorAction SilentlyContinue
Write-Host "Built: $out\ThorHammerEverywhere.asi"
