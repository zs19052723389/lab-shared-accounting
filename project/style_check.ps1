# Style self-check (cpplint substitute for this environment).
# Checks: tab characters, trailing whitespace, line length > 80,
#         and presence of header guards in .h files.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$files = Get-ChildItem $root -Recurse -Include *.h,*.cpp | Where-Object { $_.FullName -notmatch "\\build\\" }

$violations = 0
$totalLines = 0

foreach ($file in $files) {
    $lines = [System.IO.File]::ReadAllLines($file.FullName, [System.Text.Encoding]::UTF8)
    $totalLines += $lines.Count
    $lineNumber = 0
    foreach ($line in $lines) {
        $lineNumber++
        if ($line.Contains("`t")) {
            Write-Host ("TAB     {0}:{1}" -f $file.Name, $lineNumber)
            $violations++
        }
        if ($line -ne $line.TrimEnd()) {
            Write-Host ("TRAIL   {0}:{1}" -f $file.Name, $lineNumber)
            $violations++
        }
        if ($line.Length -gt 80) {
            Write-Host ("LONG    {0}:{1} ({2} chars)" -f $file.Name, $lineNumber, $line.Length)
            $violations++
        }
    }
    if ($file.Extension -eq ".h") {
        $guardName = "CODE_" + ($file.Directory.Name.ToUpper()) + "_" + ($file.BaseName.ToUpper()) + "_H_"
        $content = $lines -join "`n"
        if ($content -notmatch "#ifndef") {
            Write-Host ("GUARD   {0}: missing #ifndef" -f $file.Name)
            $violations++
        }
    }
}

Write-Host ""
Write-Host ("Checked {0} files, {1} lines, {2} violations." -f $files.Count, $totalLines, $violations)
if ($violations -eq 0) { Write-Host "Style check PASSED." } else { Write-Host "Style check FAILED." }
