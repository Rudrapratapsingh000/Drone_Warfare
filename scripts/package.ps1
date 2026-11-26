$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\build.ps1" -Config Release

$distDir = "dist"
if (Test-Path $distDir) { Remove-Item -Recurse -Force $distDir }
New-Item -ItemType Directory -Force -Path $distDir | Out-Null

Copy-Item "build/release/drone_warfare.exe" "$distDir/" -Force
Copy-Item "build/release/*.dll" "$distDir/" -ErrorAction SilentlyContinue
if (Test-Path "C:\glew-2.3.1\bin\Release\x64\glew32.dll") {
    Copy-Item "C:\glew-2.3.1\bin\Release\x64\glew32.dll" "$distDir/" -Force
}

$winlibsBin = (Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\BrechtSanders.WinLibs*" -Recurse -Filter "g++.exe" | Select-Object -First 1).DirectoryName
foreach ($dll in @("libstdc++-6.dll", "libgcc_s_seh-1.dll", "libwinpthread-1.dll")) {
    $dllPath = Join-Path $winlibsBin $dll
    if (Test-Path $dllPath) { Copy-Item $dllPath "$distDir/" -Force }
}

Copy-Item "shaders" "$distDir/shaders" -Recurse -Force
Copy-Item "config" "$distDir/config" -Recurse -Force
Remove-Item "$distDir/config/settings_user.json","$distDir/config/career_stats.json" -ErrorAction SilentlyContinue
Copy-Item "assets" "$distDir/assets" -Recurse -Force
Copy-Item "README.md","LICENSE","THIRD_PARTY_NOTICES.md" "$distDir/" -Force

@"
@echo off
cd /d "%~dp0"
drone_warfare.exe %*
"@ | Out-File -FilePath "$distDir/Launch_Drone_Warfare.bat" -Encoding ASCII

Write-Host "Packaged release into $distDir/"
Get-ChildItem $distDir | Select-Object Name, Length
