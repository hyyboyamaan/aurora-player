<#
.SYNOPSIS
    Interactive manual test script for Slice 050 (native Open File & Open Folder dialogs).
.DESCRIPTION
    Prepares a temporary test directory with naturally-numbered media files and an
    unsupported file, prints the manual verification checklist, and launches aurora_desktop.exe.
#>
[CmdletBinding()]
param(
    [string]$BuildDir = "build/dev-debug"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$exe = Join-Path $BuildDir "aurora_desktop.exe"
if (-not (Test-Path $exe)) {
    throw "Desktop binary not found at $exe. Build dev-debug first."
}

$fixtureRoot = Join-Path $env:TEMP "aurora_manual_open_dialog"
New-Item -ItemType Directory -Force -Path $fixtureRoot | Out-Null
Set-Content -Path (Join-Path $fixtureRoot "notes.txt") -Value "unsupported" -Encoding UTF8

Write-Host "=== Aurora Player Manual Open Dialog Checklist ==="
Write-Host "1. Click 'Open File': verify native dialog shows Video, Audio, Playlists, Subtitles, All files filters."
Write-Host "2. Multi-select 2+ media files: verify first plays and remaining items enqueue."
Write-Host "3. Select '$fixtureRoot\notes.txt' (with 'All files' filter): verify recoverable inline banner states unknown/unsupported format."
Write-Host "4. Click 'Open Folder': select a folder with numbered clips (e.g. ep1, ep2, ep10) and verify natural sort order."
Write-Host "5. With history OFF (default), reopen dialog and confirm last-used directory is NOT remembered."
Write-Host ""
Write-Host "Launching $exe ..."
& $exe
