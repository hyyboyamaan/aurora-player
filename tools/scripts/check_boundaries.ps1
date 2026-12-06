$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$scriptPath = Join-Path $PSScriptRoot "check_boundaries.py"

$pythonExe = $null
if (Test-Path "C:\msys64\ucrt64\bin\python3.exe") {
    $pythonExe = "C:\msys64\ucrt64\bin\python3.exe"
} else {
    foreach ($candidate in @("python3", "python")) {
        $cmd = Get-Command $candidate -ErrorAction SilentlyContinue
        if ($cmd -and $cmd.Source -notlike "*\WindowsApps\*") {
            $pythonExe = $cmd.Source
            break
        }
    }
}

if (-not $pythonExe) {
    Write-Error "Python 3 is required to run tools/scripts/check_boundaries.py"
    exit 1
}

Push-Location $repoRoot
try {
    & $pythonExe $scriptPath
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
