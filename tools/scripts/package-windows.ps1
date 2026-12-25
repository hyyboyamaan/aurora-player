param(
    [string]$BuildDir = "build/dev-debug",
    [string]$StageDir = "build/windows-staging",
    [string]$ZipOut = "build/aurora-player-windows-x64-portable.zip"
)

$ErrorActionPreference = "Stop"
$exe = Join-Path $BuildDir "aurora_desktop.exe"
if (-not (Test-Path $exe)) {
    $exe = Join-Path $BuildDir "apps/desktop/aurora_desktop.exe"
}
if (-not (Test-Path $exe)) {
    throw "Missing executable in $BuildDir"
}

if (Test-Path $StageDir) {
    Remove-Item -Recurse -Force $StageDir
}
New-Item -ItemType Directory -Force -Path $StageDir | Out-Null
Copy-Item $exe -Destination (Join-Path $StageDir "aurora_desktop.exe")
Copy-Item "packaging/windows/THIRD_PARTY_NOTICES.txt" -Destination (Join-Path $StageDir "THIRD_PARTY_NOTICES.txt")
Copy-Item "docs/LICENSING.md" -Destination (Join-Path $StageDir "LICENSING.md")

$windeploy = Get-Command windeployqt6.exe -ErrorAction SilentlyContinue
if (-not $windeploy) {
    $windeploy = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
}
if (-not $windeploy) {
    throw "windeployqt6.exe / windeployqt.exe not found in PATH"
}

& $windeploy.Source --qmldir "src/ui/qml" --no-translations --no-system-d3d-compiler --no-opengl-sw (Join-Path $StageDir "aurora_desktop.exe")
if ($LASTEXITCODE -ne 0) {
    throw "windeployqt failed with exit code $LASTEXITCODE"
}

$qtConf = @"
[Paths]
Prefix = .
Plugins = plugins
Imports = qml
QmlImports = qml
"@
Set-Content -Path (Join-Path $StageDir "qt.conf") -Value $qtConf -Encoding ASCII

# Bundle libmpv and non-system runtime DLLs from MSYS2 UCRT64 if present.
$binDir = Split-Path $windeploy.Source -Parent
$ldd = Get-Command ldd -ErrorAction SilentlyContinue
if ($ldd) {
    $deps = & $ldd.Source $exe | ForEach-Object {
        if ($_ -match "=>\s+([^\s]+)\s+\(") { $matches[1] }
    } | Where-Object { $_ -like "/ucrt64/*" -or $_ -like "C:\msys64\ucrt64*" }
    foreach ($d in $deps) {
        $winPath = $d -replace "^/ucrt64/", "C:/msys64/ucrt64/"
        if (Test-Path $winPath) {
            Copy-Item $winPath -Destination $StageDir -Force
        }
    }
}

$zipParent = Split-Path $ZipOut -Parent
if ($zipParent -and -not (Test-Path $zipParent)) {
    New-Item -ItemType Directory -Force -Path $zipParent | Out-Null
}
if (Test-Path $ZipOut) {
    Remove-Item -Force $ZipOut
}
Compress-Archive -Path (Join-Path $StageDir "*") -DestinationPath $ZipOut

$iscc = Get-Command iscc.exe -ErrorAction SilentlyContinue
if ($iscc) {
    & $iscc.Source "packaging/windows/aurora-setup.iss"
    if ($LASTEXITCODE -ne 0) { throw "iscc failed with exit code $LASTEXITCODE" }
} else {
    Write-Output "INFO: iscc.exe not installed locally; skipped Inno Setup compilation (CI builds installer)."
}

Write-Output "Windows staging and portable zip ready: $ZipOut"
