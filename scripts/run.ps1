param(
    [string]$Config = "Release",
    [switch]$BotOnly
)
$ErrorActionPreference = 'Stop'
$winlibsBin = (Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\BrechtSanders.WinLibs*" -Recurse -Filter "g++.exe" | Select-Object -First 1).DirectoryName
if ($winlibsBin) { $env:PATH = "$winlibsBin;$env:PATH" }

$buildDir = if ($Config -eq "Debug") { "build/debug" } else { "build/release" }
$exe = Join-Path $buildDir "drone_warfare.exe"
if (-not (Test-Path $exe)) {
    & "$PSScriptRoot\build.ps1" -Config $Config
}
if ($BotOnly) {
    & $exe --bot-only
} else {
    & $exe
}
