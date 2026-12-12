param([string]$OutputName = 'CustomsTrainer-v5.exe')
$ErrorActionPreference = 'Stop'
$vswhere = 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
$vsInstall = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsInstall) { throw 'Install the Visual Studio C++ desktop tools to rebuild.' }
$vc = (Get-ChildItem (Join-Path $vsInstall 'VC\Tools\MSVC') -Directory | Sort-Object Name -Descending | Select-Object -First 1).FullName
$sdk = 'C:\Program Files (x86)\Windows Kits\10'
$sdkVersion = (Get-ChildItem "$sdk\Include" -Directory | Sort-Object Name -Descending | Select-Object -First 1).Name
$env:INCLUDE = "$vc\include;$sdk\Include\$sdkVersion\ucrt;$sdk\Include\$sdkVersion\shared;$sdk\Include\$sdkVersion\um"
$env:LIB = "$vc\lib\x64;$sdk\Lib\$sdkVersion\ucrt\x64;$sdk\Lib\$sdkVersion\um\x64"
Push-Location $PSScriptRoot
try {
    & "$vc\bin\Hostx64\x64\ml64.exe" /nologo /c /Fohook.obj hook.asm
    if ($LASTEXITCODE -ne 0) { throw 'Assembly failed.' }
    # Keep the local checkout path and debug symbols out of public executables.
    $repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
    & "$vc\bin\Hostx64\x64\cl.exe" /nologo /std:c++17 /O2 /MT /EHsc /W4 /DUNICODE /D_UNICODE /experimental:deterministic "/pathmap:$repoRoot=/src" /Brepro trainer.cpp hook.obj /Fotrainer.obj "/Fe..\$OutputName" /link /SUBSYSTEM:WINDOWS /DEBUG:NONE /Brepro user32.lib kernel32.lib bcrypt.lib shell32.lib gdi32.lib
    if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
} finally { Pop-Location }
