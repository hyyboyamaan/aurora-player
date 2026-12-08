param(
    [string]$Executable = "",
    [string]$BuildDir = "",
    [int]$TimeoutSeconds = 60,
    [Parameter()] [string]$InjectStderr = ""
)

$ErrorActionPreference = "Stop"

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
if ([string]::IsNullOrWhiteSpace($BuildDir)) {
    $BuildDir = Join-Path $repoRoot "build\dev-debug"
}
if ([string]::IsNullOrWhiteSpace($Executable)) {
    $Executable = Join-Path $BuildDir "aurora_desktop.exe"
}

if (-not (Test-Path $Executable)) {
    Write-Error "Executable not found: $Executable"
    exit 1
}

$msysBin = "C:\msys64\ucrt64\bin"
if ((Test-Path $msysBin) -and (-not $env:PATH.StartsWith("$msysBin;", [System.StringComparison]::OrdinalIgnoreCase))) {
    $env:PATH = "$msysBin;$env:PATH"
}

$fixturesDir = Join-Path $BuildDir "fixtures"
$generator = Join-Path $repoRoot "tools\fixtures\generate.py"
$pythonExe = Join-Path $msysBin "python.exe"
if (-not (Test-Path $pythonExe)) {
    $pythonExe = (Get-Command python3 -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source)
}
if ([string]::IsNullOrWhiteSpace($pythonExe)) {
    $pythonExe = (Get-Command python -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source)
}
if ([string]::IsNullOrWhiteSpace($pythonExe)) {
    Write-Error "python/python3 not found on PATH."
    exit 1
}

& $pythonExe $generator --out $fixturesDir --require-ffmpeg
if ($LASTEXITCODE -ne 0) {
    Write-Error "Fixture generation failed with exit code $LASTEXITCODE"
    exit $LASTEXITCODE
}

$fixture = Join-Path $fixturesDir "chapters.mkv"
if (-not (Test-Path $fixture)) {
    Write-Error "Expected fixture not found: $fixture"
    exit 1
}

$stdoutLog = [System.IO.Path]::GetTempFileName()
$stderrLog = [System.IO.Path]::GetTempFileName()

try {
    $env:QT_QPA_PLATFORM = "windows"
    $env:AURORA_E2E_SMOKE = "1"

    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $Executable
    $psi.Arguments = "--e2e-smoke `"$fixture`""
    $psi.WorkingDirectory = $repoRoot
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true

    $proc = New-Object System.Diagnostics.Process
    $proc.StartInfo = $psi
    [void]$proc.Start()

    $stdoutTask = $proc.StandardOutput.ReadToEndAsync()
    $stderrTask = $proc.StandardError.ReadToEndAsync()

    $effectiveTimeoutMs = [Math]::Min($TimeoutSeconds, 60) * 1000
    if (-not $proc.WaitForExit($effectiveTimeoutMs)) {
        try { $proc.Kill() } catch {}
        Write-Error "FAIL: aurora_desktop timed out after $TimeoutSeconds seconds."
        exit 1
    }
    $proc.WaitForExit()

    $stdoutText = $stdoutTask.GetAwaiter().GetResult()
    $stderrText = $stderrTask.GetAwaiter().GetResult()
    # Test hook: inject simulated stderr to exercise the filter below without a real app crash.
    # Passed explicitly as -InjectStderr; empty in production/CI runs.
    if (-not [string]::IsNullOrWhiteSpace($InjectStderr)) {
        $stderrText = $InjectStderr
    }
    if (-not [string]::IsNullOrWhiteSpace($stdoutText)) {
        Write-Output $stdoutText.TrimEnd()
    }

    # Filter known-irrelevant Windows environment warnings so the smoke test fails only on real
    # errors. On this PC GLib emits GLib-WindowsApps / AppxManifest warnings to stderr during Qt
    # init (unrelated to the smoke test); those are logged as warnings but not fatal. Any stderr
    # line containing "error"/"fatal"/"exception" still fails UNLESS that same line matches the
    # GLib-WindowsApps pattern. Do not silence stderr wholesale.
    $glibWarningPattern = 'GLib-WindowsApps|Microsoft\.UI\.Xaml|AppxManifest|0x5'
    if (-not [string]::IsNullOrWhiteSpace($stderrText)) {
        $stderrLines = @($stderrText.TrimEnd() -split "`r?`n")
        $realErrors = @()
        $glibWarnings = @()
        foreach ($line in $stderrLines) {
            if ([string]::IsNullOrWhiteSpace($line)) {
                continue
            }
            $hasErrorKeyword = ($line -match '(?i)error' -or $line -match 'fatal' -or $line -match 'exception')
            if ($hasErrorKeyword -and ($line -notmatch $glibWarningPattern)) {
                $realErrors += $line
            } else {
                $glibWarnings += $line
            }
        }
        if ($glibWarnings.Count -gt 0) {
            Write-Warning ("GLib-WindowsApps warning(s) in stderr (filtered, not fatal): " + ($glibWarnings -join " | "))
        }
        if ($realErrors.Count -gt 0) {
            Write-Error ($realErrors -join "`n")
        }
    }

    if ($proc.ExitCode -ne 0) {
        Write-Error "FAIL: aurora_desktop exited with code $($proc.ExitCode)."
        exit $proc.ExitCode
    }
    if ($stdoutText -notmatch "PASS:\s+e2e-smoke\s+frames=\d+") {
        Write-Error "FAIL: Expected PASS: e2e-smoke output was not observed."
        exit 1
    }
    exit 0
} finally {
    Remove-Item -Force -ErrorAction SilentlyContinue $stdoutLog, $stderrLog
}
