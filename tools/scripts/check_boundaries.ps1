$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$srcRoot = Join-Path $repoRoot "src"

$protectedDirs = @(
    (Join-Path $srcRoot "ui"),
    (Join-Path $srcRoot "app"),
    (Join-Path $srcRoot "domain"),
    (Join-Path $srcRoot "platform"),
    (Join-Path $srcRoot "persistence")
)

$playbackRoot = Join-Path $srcRoot "playback"
$mpvRoot = Join-Path $playbackRoot "mpv"

$violations = @()

$codeExtensions = @(".h", ".hpp", ".hh", ".c", ".cpp", ".cc", ".cxx", ".qml")

function Test-MpvReferences {
    param(
        [string]$Directory,
        [string]$ExcludeSubdir = ""
    )
    if (-not (Test-Path $Directory)) {
        return
    }
    $files = Get-ChildItem -Path $Directory -Recurse -File | Where-Object {
        $codeExtensions -contains $_.Extension.ToLowerInvariant()
    }
    foreach ($file in $files) {
        if ($ExcludeSubdir -and $file.FullName.StartsWith($ExcludeSubdir, [System.StringComparison]::OrdinalIgnoreCase)) {
            continue
        }
        $matches = Select-String -Path $file.FullName -Pattern '(#\s*include\s*[<"]mpv/|\bmpv_[a-zA-Z0-9_]+\s*\()' -AllMatches
        foreach ($m in $matches) {
            $script:violations += "$($file.FullName):$($m.LineNumber): $($m.Line.Trim())"
        }
    }
}

foreach ($dir in $protectedDirs) {
    Test-MpvReferences -Directory $dir
}
Test-MpvReferences -Directory $playbackRoot -ExcludeSubdir $mpvRoot

$appIncludeRoot = Join-Path (Join-Path $srcRoot "app") "include"
if (Test-Path $appIncludeRoot) {
    $appFiles = Get-ChildItem -Path $appIncludeRoot -Recurse -File | Where-Object {
        $codeExtensions -contains $_.Extension.ToLowerInvariant()
    }
    foreach ($file in $appFiles) {
        $matches = Select-String -Path $file.FullName -Pattern '#\s*include\s*[<"](aurora/playback/|mpv/|Q|Qt)' -AllMatches
        foreach ($m in $matches) {
            $violations += "$($file.FullName):$($m.LineNumber): $($m.Line.Trim())"
        }
    }
}

$appRoot = Join-Path $srcRoot "app"
if (Test-Path $appRoot) {
    $allAppFiles = Get-ChildItem -Path $appRoot -Recurse -File | Where-Object {
        $codeExtensions -contains $_.Extension.ToLowerInvariant()
    }
    foreach ($file in $allAppFiles) {
        $singletonMatches = Select-String -Path $file.FullName -Pattern '(\bstatic\s+[A-Za-z_][A-Za-z0-9_:<>]*\s*\*?\s*instance\s*\(|\bthread_local\b)' -AllMatches
        foreach ($m in $singletonMatches) {
            $violations += "$($file.FullName):$($m.LineNumber): [singleton-forbidden] $($m.Line.Trim())"
        }
    }
}

$uiRoot = Join-Path $srcRoot "ui"
if (Test-Path $uiRoot) {
    $uiFiles = Get-ChildItem -Path $uiRoot -Recurse -File | Where-Object {
        $codeExtensions -contains $_.Extension.ToLowerInvariant()
    }
    foreach ($file in $uiFiles) {
        $uiBad = Select-String -Path $file.FullName -Pattern '(#\s*include\s*[<"]aurora/playback/|\bIPlaybackEngine\b|\bmpv)' -AllMatches
        foreach ($m in $uiBad) {
            $violations += "$($file.FullName):$($m.LineNumber): [ui-engine-forbidden] $($m.Line.Trim())"
        }
    }
}

if ($violations.Count -gt 0) {
    Write-Error ("Architectural boundary violation(s) detected:`n" + ($violations -join "`n"))
    exit 1
}

Write-Output "Boundary check PASSED: zero libmpv references outside src/playback/mpv/."
exit 0
