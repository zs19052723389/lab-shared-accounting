# 运行 Cppcheck 静态分析。
# 用法：powershell -ExecutionPolicy Bypass -File .\analysis\run_cppcheck.ps1 [-OutFile result.txt]
param(
    [string]$OutFile = "cppcheck_report.txt",
    [string]$CppcheckPath = "cppcheck"
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
Push-Location $root
try {
    $files = Get-ChildItem $root -Filter *.cpp | ForEach-Object { $_.Name }
    & $CppcheckPath --enable=all --std=c++17 --language=c++ --platform=win64 `
        --inline-suppr --suppress=missingIncludeSystem --suppress=unusedFunction `
        -I . --template="{file}:{line}:{severity}:{id}:{message}" `
        --output-file=$OutFile $files
    Write-Host ("Cppcheck report written to " + $OutFile)
} finally {
    Pop-Location
}
