# 运行 Clang-Tidy 静态分析。
# 自动探测本机 MSVC 与 Windows SDK 的头文件路径，逐个编译单元分析。
# 用法：powershell -ExecutionPolicy Bypass -File .\analysis\run_clang_tidy.ps1 [-OutFile result.txt]
param(
    [string]$OutFile = "clang_tidy_report.txt",
    [string]$ClangTidyPath = "clang-tidy"
)
$ErrorActionPreference = "Continue"
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)

function Resolve-Toolchain {
    $vswhere = "C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) { throw "vswhere not found" }
    $install = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ([string]::IsNullOrWhiteSpace($install)) { throw "MSVC not found" }
    $msvc = (Get-ChildItem (Join-Path $install "VC\Tools\MSVC") -Directory |
        Sort-Object Name -Descending | Select-Object -First 1).FullName
    $sdkRoot = "C:\Program Files (x86)\Windows Kits\10"
    $sdkVersion = (Get-ChildItem (Join-Path $sdkRoot "Include") -Directory |
        Sort-Object Name -Descending | Select-Object -First 1).Name
    return @{
        Include = @(
            (Join-Path $msvc "include"),
            (Join-Path $sdkRoot "Include\$sdkVersion\ucrt"),
            (Join-Path $sdkRoot "Include\$sdkVersion\shared"),
            (Join-Path $sdkRoot "Include\$sdkVersion\um")
        )
    }
}

$toolchain = Resolve-Toolchain
$tidyArgs = @()
foreach ($inc in $toolchain.Include) { $tidyArgs += "-I$inc" }
$tidyArgs += "-std=c++17"
$tidyArgs += "-fms-extensions"
$tidyArgs += "-fms-compatibility"
$tidyArgs += "-D_MSC_VER=1944"
$tidyArgs += "-D_CRT_SECURE_NO_WARNINGS"

Push-Location $root
try {
    "" | Set-Content -Encoding UTF8 $OutFile
    $sources = Get-ChildItem $root -Filter *.cpp | ForEach-Object { $_.Name }
    $stdoutFile = Join-Path $env:TEMP "clang_tidy_stdout.txt"
    $stderrFile = Join-Path $env:TEMP "clang_tidy_stderr.txt"
    foreach ($src in $sources) {
        Write-Host ("Analyzing " + $src)
        $argList = @("--quiet", $src, "--") + $tidyArgs
        $proc = Start-Process -FilePath $ClangTidyPath -ArgumentList $argList -NoNewWindow -Wait -PassThru `
            -RedirectStandardOutput $stdoutFile -RedirectStandardError $stderrFile
        $text = Get-Content $stdoutFile -Raw -ErrorAction SilentlyContinue
        if ($null -eq $text) { $text = "" }
        Add-Content -Encoding UTF8 -Path $OutFile -Value $text.TrimEnd()
    }
    Write-Host ("Clang-Tidy report written to " + $OutFile)
} finally {
    Pop-Location
}
