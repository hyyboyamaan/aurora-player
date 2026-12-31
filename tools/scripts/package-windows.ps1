param(
    [string]$BuildDir = "build/dev-debug",
    [string]$StageDir = "build/windows-staging",
    [string]$ZipOut = "build/aurora-player-windows-x64-portable.zip",
    [switch]$RequireInstaller,
    [switch]$RequireSigned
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
if (Test-Path "LICENSE") {
    Copy-Item "LICENSE" -Destination (Join-Path $StageDir "LICENSE")
}

$windeploy = Get-Command windeployqt6.exe -ErrorAction SilentlyContinue
if (-not $windeploy) {
    $windeploy = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
}
if (-not $windeploy) {
    throw "windeployqt6.exe / windeployqt.exe not found in PATH"
}

& $windeploy.Source --qmldir "src/ui/qml" --plugindir (Join-Path $StageDir "plugins") --no-translations --no-system-d3d-compiler --no-opengl-sw (Join-Path $StageDir "aurora_desktop.exe")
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
$ucrtRoot = Split-Path $binDir -Parent
$offscreenSrc = Join-Path $ucrtRoot "share\qt6\plugins\platforms\qoffscreen.dll"
$platformsDst = Join-Path $StageDir "plugins\platforms"
if ((Test-Path $offscreenSrc) -and (Test-Path $platformsDst)) {
    Copy-Item $offscreenSrc -Destination $platformsDst -Force
}

$ldd = Get-Command ldd -ErrorAction SilentlyContinue
if (-not $ldd -and (Test-Path "C:\msys64\usr\bin\ldd.exe")) {
    $ldd = Get-Command "C:\msys64\usr\bin\ldd.exe"
}
if ($ldd) {
    $deps = & $ldd.Source $exe | ForEach-Object {
        if ($_ -match "=>\s+([^\s]+)\s+\(") { $matches[1] }
    } | Where-Object { $_ -like "/ucrt64/*" -or $_ -like "C:\msys64\ucrt64*" -or $_ -like "C:/msys64/ucrt64*" }
    $ucrtPrefix = ($ucrtRoot -replace "\\", "/") + "/"
    foreach ($d in $deps) {
        $winPath = $d -replace "^/ucrt64/", $ucrtPrefix
        if (Test-Path $winPath) {
            Copy-Item $winPath -Destination $StageDir -Force
        }
    }
} else {
    Write-Warning "ldd not found; transitive MSYS2 DLLs may not be bundled."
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
if (-not $iscc) {
    $innoDefault = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
    if (Test-Path $innoDefault) {
        $iscc = Get-Command $innoDefault
    }
}

if ($iscc) {
    & $iscc.Source "packaging/windows/aurora-setup.iss"
    if ($LASTEXITCODE -ne 0) { throw "iscc failed with exit code $LASTEXITCODE" }
    $installerExe = Get-ChildItem "build/windows-installer" -Filter "*.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $installerExe) {
        throw "Inno Setup completed but no .exe installer was found in build/windows-installer"
    }
    if ($env:WINDOWS_CERT_PFX_PATH -and $env:WINDOWS_CERT_PASSWORD) {
        $signtool = Get-Command signtool.exe -ErrorAction SilentlyContinue
        if (-not $signtool) {
            $signtool = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\*\x64\signtool.exe" -ErrorAction SilentlyContinue | Select-Object -Last 1
        }
        if (-not $signtool) {
            throw "signtool.exe not found; cannot Authenticode-sign installer."
        }
        & $signtool.Source sign /f $env:WINDOWS_CERT_PFX_PATH /p $env:WINDOWS_CERT_PASSWORD /fd SHA256 /tr "http://timestamp.digicert.com" /td SHA256 $installerExe.FullName
        if ($LASTEXITCODE -ne 0) { throw "signtool failed with exit code $LASTEXITCODE" }
    } elseif ($RequireSigned) {
        throw "WINDOWS_CERT_PFX_PATH / WINDOWS_CERT_PASSWORD not set while -RequireSigned was requested."
    }
} else {
    if ($RequireInstaller) {
        throw "iscc.exe (Inno Setup 6) not found while -RequireInstaller was requested."
    }
    Write-Output "INFO: iscc.exe not installed locally; skipped Inno Setup compilation (CI builds installer)."
}

Write-Output "Windows staging and portable zip ready: $ZipOut"
