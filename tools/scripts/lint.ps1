param(
    [string]$BuildDir = "build"
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Push-Location $repoRoot
try {
    & powershell -ExecutionPolicy Bypass -File tools/scripts/check_boundaries.ps1
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    $pythonExe = $null
    foreach ($candidate in @("python3", "python", "C:\msys64\ucrt64\bin\python.exe")) {
        $cmd = Get-Command $candidate -ErrorAction SilentlyContinue
        if ($cmd -and ($cmd.Source -notlike "*\WindowsApps\*")) {
            $pythonExe = $cmd.Source
            break
        }
    }
    if ($pythonExe) {
        & $pythonExe tools/scripts/check-pins.py
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    } else {
        Write-Warning "Python not found; skipping check-pins.py."
    }

    if (-not (Get-Command clang-tidy -ErrorAction SilentlyContinue)) {
        Write-Error "clang-tidy is not installed."
        exit 1
    }

    if (-not (Test-Path (Join-Path $BuildDir "compile_commands.json"))) {
        Write-Error "$BuildDir/compile_commands.json not found. Run CMake configure first."
        exit 1
    }

    $cppSources = Get-ChildItem -Path src -Recurse -File -Filter *.cpp | Select-Object -ExpandProperty FullName
    if ($cppSources.Count -gt 0) {
        & clang-tidy -p $BuildDir @cppSources
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }

    if (Get-Command qmllint -ErrorAction SilentlyContinue) {
        $qmlFiles = Get-ChildItem -Path src, ui -Recurse -File -Filter *.qml -ErrorAction SilentlyContinue |
            Select-Object -ExpandProperty FullName
        if ($qmlFiles.Count -gt 0) {
            & qmllint @qmlFiles
            if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        }
    } else {
        Write-Output "INFO: qmllint not found (Qt not installed); skipping QML lint."
    }

    if ((Test-Path "Cargo.toml") -and (Get-Command cargo -ErrorAction SilentlyContinue)) {
        & cargo clippy --all-targets -- -D warnings
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }

    Write-Output "lint PASSED."
} finally {
    Pop-Location
}
