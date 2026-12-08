# Build script: auto-detect MSVC toolchain and compile app and tests.
# All sources are flat in the repository root.
# Usage:
#   .\build.ps1          # build app
#   .\build.ps1 -Test    # build app and unit tests
param(
    [switch]$Test
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

function Resolve-MsvcEnvironment {
    $vswhere = "C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
    $installPath = $null
    if (Test-Path $vswhere) {
        $installPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    }
    if ([string]::IsNullOrWhiteSpace($installPath)) {
        $candidate = "C:\Program Files\Microsoft Visual Studio\2022\Community"
        if (Test-Path $candidate) { $installPath = $candidate }
    }
    if ([string]::IsNullOrWhiteSpace($installPath)) {
        throw "Visual Studio 2022 with MSVC toolchain not found."
    }
    $msvcRoot = Join-Path $installPath "VC\Tools\MSVC"
    $msvcVersion = Get-ChildItem $msvcRoot -Directory | Sort-Object Name -Descending | Select-Object -First 1
    if ($null -eq $msvcVersion) { throw "MSVC version directory not found." }
    $msvc = $msvcVersion.FullName

    $sdkRoot = "C:\Program Files (x86)\Windows Kits\10"
    $sdkVersion = Get-ChildItem (Join-Path $sdkRoot "Include") -Directory | Sort-Object Name -Descending | Select-Object -First 1
    if ($null -eq $sdkVersion) { throw "Windows SDK not found." }
    $sdk = Join-Path $sdkRoot "Include\$($sdkVersion.Name)"
    $sdkLib = Join-Path $sdkRoot "Lib\$($sdkVersion.Name)"

    $env:Path = "$msvc\bin\Hostx64\x64;$env:Path"
    $env:INCLUDE = "$msvc\include;$sdk\ucrt;$sdk\shared;$sdk\um"
    $env:LIB = "$msvc\lib\x64;$sdkLib\ucrt\x64;$sdkLib\um\x64"
}

Resolve-MsvcEnvironment

$testFileNames = @("test_main.cpp", "unit_money_tests.cpp",
                   "integration_tests.cpp", "fuzz_target.cpp")
$sources = Get-ChildItem $root -Filter *.cpp |
    Where-Object { $testFileNames -notcontains $_.Name } |
    ForEach-Object { $_.FullName }
$outDir = Join-Path $root "build"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

Write-Host "Compiling application ..."
& cl /nologo /EHsc /std:c++17 /utf-8 /W4 /O2 /I $root /Fe:"$outDir\accounting.exe" /Fo:"$outDir\\" $sources
if ($LASTEXITCODE -ne 0) { throw "Application build failed." }

if ($Test) {
    $libSources = $sources | Where-Object {
        $_ -notmatch "\\main\.cpp$" -and $_ -notmatch "\\console_ui\.cpp$" -and
        $_ -notmatch "\\demo\.cpp$"
    }
    $targets = @(
        @{ Name = "accounting_tests.exe";
           Sources = $libSources + (Join-Path $root "test_main.cpp") },
        @{ Name = "unit_money_tests.exe";
           Sources = @((Join-Path $root "util.cpp"),
                       (Join-Path $root "unit_money_tests.cpp")) },
        @{ Name = "integration_tests.exe";
           Sources = $libSources + (Join-Path $root "integration_tests.cpp") }
    )
    foreach ($target in $targets) {
        Write-Host ("Compiling " + $target.Name + " ...")
        & cl /nologo /EHsc /std:c++17 /utf-8 /W4 /O2 /I $root `
            "/Fe:$outDir\$($target.Name)" "/Fo:$outDir\\" $target.Sources
        if ($LASTEXITCODE -ne 0) { throw ($target.Name + " build failed.") }
    }
}

Write-Host "Build finished. Output: $outDir"
