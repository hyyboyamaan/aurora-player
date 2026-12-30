$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Push-Location $repoRoot
try {
    if (-not (Get-Command clang-format -ErrorAction SilentlyContinue)) {
        Write-Error "clang-format is not installed."
        exit 1
    }

    $cppFiles = Get-ChildItem -Path src, tests -Recurse -File -ErrorAction SilentlyContinue |
        Where-Object { $_.Extension -in @(".cpp", ".hpp", ".h", ".cc") } |
        Select-Object -ExpandProperty FullName

    for ($i = 0; $i -lt $cppFiles.Count; $i += 50) {
        $end = [Math]::Min($i + 49, $cppFiles.Count - 1)
        $batch = $cppFiles[$i..$end]
        & clang-format --dry-run --Werror @batch
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }

    if (Get-Command qmlformat -ErrorAction SilentlyContinue) {
        $qmlFiles = Get-ChildItem -Path src, ui -Recurse -File -Filter *.qml -ErrorAction SilentlyContinue |
            Select-Object -ExpandProperty FullName
        foreach ($qml in $qmlFiles) {
            & qmlformat -n $qml
            if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        }
    } else {
        Write-Output "INFO: qmlformat not found (Qt not installed); skipping QML format check."
    }

    if ((Test-Path "Cargo.toml") -and (Get-Command cargo -ErrorAction SilentlyContinue)) {
        & cargo fmt --all -- --check
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }

    Write-Output "format-check PASSED."
} finally {
    Pop-Location
}
