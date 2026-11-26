param(
    [string]$Config = "Release"
)
$ErrorActionPreference = 'Stop'
$winlibsBin = (Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\BrechtSanders.WinLibs*" -Recurse -Filter "g++.exe" | Select-Object -First 1).DirectoryName
if ($winlibsBin) { $env:PATH = "$winlibsBin;$env:PATH" }

$buildDir = if ($Config -eq "Debug") { "build/debug" } else { "build/release" }
ctest --test-dir $buildDir --output-on-failure
