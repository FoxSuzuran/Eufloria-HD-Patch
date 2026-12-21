param([string]$Python = "$PSScriptRoot\..\.work\pack-env\Scripts\python.exe")
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$Python = (Get-Command $Python -CommandType Application | Select-Object -First 1).Source
$env:PYTHONIOENCODING = 'utf-8'
$env:PATH = "$(Split-Path -Parent $Python);$env:PATH"
if (-not (Get-Command x86_64-w64-mingw32-clang++ -ErrorAction SilentlyContinue)) {
    $tool = Get-ChildItem -Path "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\MartinStorsjo.LLVM-MinGW*\*\bin\x86_64-w64-mingw32-clang++.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $tool) { throw 'Add LLVM-MinGW bin to PATH.' }
    $env:PATH = "$($tool.Directory.FullName);$env:PATH"
}
Push-Location -LiteralPath $project
try {
    foreach ($script in 'test_translations.py','subset_font.py','cursor/build.py','superres.py','resources.py') {
        & $Python (Join-Path $PSScriptRoot $script)
        if ($LASTEXITCODE) { throw "Failed to run $script" }
    }
    cmake -S patch/native -B .work/native -G Ninja -DCMAKE_BUILD_TYPE=Release `
        -DCMAKE_C_COMPILER=x86_64-w64-mingw32-clang -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-clang++ `
        -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres
    if ($LASTEXITCODE) { throw 'Configuration failed' }
    cmake --build .work/native --target setup -j 6
    if ($LASTEXITCODE) { throw 'Native build failed' }
    & $Python patch/distribute.py
    if ($LASTEXITCODE) { throw 'Packaging failed' }
} finally {
    Pop-Location
}
