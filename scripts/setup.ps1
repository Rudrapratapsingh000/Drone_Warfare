$ErrorActionPreference = 'Stop'
Write-Host "Checking WinLibs GCC, CMake, and Ninja..."
$winlibsBin = (Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\BrechtSanders.WinLibs*" -Recurse -Filter "g++.exe" | Select-Object -First 1).DirectoryName
if (-not $winlibsBin) {
    throw "WinLibs GCC not found. Run: winget install BrechtSanders.WinLibs.POSIX.UCRT"
}
$env:PATH = "$winlibsBin;$env:PATH"
g++ --version
cmake --version
ninja --version
Write-Host "Environment verified successfully."
