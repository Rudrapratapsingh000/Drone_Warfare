param(
    [string]$Config = "Release"
)
$ErrorActionPreference = 'Stop'
$winlibsBin = (Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\BrechtSanders.WinLibs*" -Recurse -Filter "g++.exe" | Select-Object -First 1).DirectoryName
if ($winlibsBin) { $env:PATH = "$winlibsBin;$env:PATH" }

$buildDir = if ($Config -eq "Debug") { "build/debug" } else { "build/release" }
cmake -S . -B $buildDir -G Ninja "-DCMAKE_BUILD_TYPE=$Config" "-DCMAKE_C_COMPILER=$winlibsBin\gcc.exe" "-DCMAKE_CXX_COMPILER=$winlibsBin\g++.exe"
cmake --build $buildDir --parallel
