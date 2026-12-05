# 使用 Clang + libFuzzer + AddressSanitizer 构建模糊测试目标。
# 依赖 LLVM 安装目录（含 clang-cl.exe 与 compiler-rt）。
# 用法：powershell -ExecutionPolicy Bypass -File .\analysis\build_fuzz.ps1 [-LlvmDir <LLVM根目录>]
param(
    [string]$LlvmDir = "C:\Program Files\LLVM"
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)

$clang = Join-Path $LlvmDir "bin\clang-cl.exe"
if (-not (Test-Path $clang)) { throw "clang-cl.exe not found under $LlvmDir" }

# 复用 MSVC 的头文件与库，clang-cl 以 MSVC 为目标平台。
$vswhere = "C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
$install = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$msvc = (Get-ChildItem (Join-Path $install "VC\Tools\MSVC") -Directory |
    Sort-Object Name -Descending | Select-Object -First 1).FullName
$sdkRoot = "C:\Program Files (x86)\Windows Kits\10"
$sdkVersion = (Get-ChildItem (Join-Path $sdkRoot "Include") -Directory |
    Sort-Object Name -Descending | Select-Object -First 1).Name
$env:INCLUDE = "$msvc\include;$sdkRoot\Include\$sdkVersion\ucrt;$sdkRoot\Include\$sdkVersion\shared;$sdkRoot\Include\$sdkVersion\um"
$env:LIB = "$msvc\lib\x64;$sdkRoot\Lib\$sdkVersion\ucrt\x64;$sdkRoot\Lib\$sdkVersion\um\x64"

$outDir = Join-Path $root "build"
$objDir = Join-Path $outDir "fuzzobj"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
New-Item -ItemType Directory -Force -Path $objDir | Out-Null
$sources = @("fuzz_target.cpp", "util.cpp", "repository.cpp", "model.cpp") |
    ForEach-Object { Join-Path $root $_ }

Write-Host "Building fuzz target with libFuzzer + AddressSanitizer ..."
# MSVC 标准库在检测到 ASan 时会启用容器标注，与其他模块混编会触发
# /failifmismatch；统一关闭标注宏，保证所有编译单元一致。
& $clang /nologo /std:c++17 /EHsc /O1 /I $root `
    -D_DISABLE_STRING_ANNOTATION -D_DISABLE_VECTOR_ANNOTATION `
    "-fsanitize=fuzzer,address" `
    $sources "/Fe:$outDir\fuzz_target.exe" "/Fo:$objDir\"
if ($LASTEXITCODE -ne 0) { throw "Fuzz target build failed." }
Write-Host "Build finished: $outDir\fuzz_target.exe"
