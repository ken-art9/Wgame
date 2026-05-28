param(
    [Parameter(Mandatory = $false)]
    [string]$UE4Project,

    [Parameter(Mandatory = $false)]
    [string]$UE4Content,

    [Parameter(Mandatory = $false)]
    [string]$UE58Project,

    [Parameter(Mandatory = $false)]
    [string]$UE58EditorCmd = "D:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe",

    [Parameter(Mandatory = $false)]
    [string[]]$Roots = @("/Game"),

    [Parameter(Mandatory = $false)]
    [string]$ReportDir,

    [switch]$CopyContent,
    [switch]$DryRun,
    [switch]$IncludeMaps,
    [switch]$NoSave,
    [switch]$NoFixRedirectors
)

$ErrorActionPreference = "Stop"

$ProjectRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
if ([string]::IsNullOrWhiteSpace($UE58Project)) {
    $UE58Project = Join-Path $ProjectRoot "AAA58.uproject"
}
if ([string]::IsNullOrWhiteSpace($ReportDir)) {
    $ReportDir = Join-Path $ProjectRoot "Saved\UE4ToUE58Transcode"
}

function Resolve-OptionalPath([string]$Path) {
    if ([string]::IsNullOrWhiteSpace($Path)) {
        return $null
    }

    return (Resolve-Path $Path).Path
}

$ProjectPath = Resolve-OptionalPath $UE58Project
if (-not $ProjectPath) {
    throw "UE5.8 project path is required."
}

if (-not (Test-Path $UE58EditorCmd)) {
    throw "UE5.8 command-line editor was not found: $UE58EditorCmd. Install UE 5.8 or pass -UE58EditorCmd with the correct UnrealEditor-Cmd.exe path."
}

$SourceContent = $null
if ($UE4Content) {
    $SourceContent = Resolve-OptionalPath $UE4Content
} elseif ($UE4Project) {
    $UE4ProjectPath = Resolve-OptionalPath $UE4Project
    $SourceContent = Join-Path (Split-Path $UE4ProjectPath -Parent) "Content"
}

if ($CopyContent) {
    if (-not $SourceContent -or -not (Test-Path $SourceContent)) {
        throw "CopyContent was requested, but no valid UE4 Content directory was found. Pass -UE4Project or -UE4Content."
    }

    $DestContent = Join-Path (Split-Path $ProjectPath -Parent) "Content"
    New-Item -ItemType Directory -Force -Path $DestContent | Out-Null
    Write-Host "Copying UE4 content from '$SourceContent' to '$DestContent'..."
    robocopy $SourceContent $DestContent /E /COPY:DAT /DCOPY:DAT /NFL /NDL /NP /R:2 /W:2
    $RoboCode = $LASTEXITCODE
    if ($RoboCode -ge 8) {
        throw "robocopy failed with exit code $RoboCode."
    }
}

New-Item -ItemType Directory -Force -Path $ReportDir | Out-Null

$env:UE4_TO_UE58_ROOTS = ($Roots -join ";")
$env:UE4_TO_UE58_REPORT_DIR = (Resolve-Path $ReportDir).Path
$env:UE4_TO_UE58_DRY_RUN = [int]$DryRun.IsPresent
$env:UE4_TO_UE58_INCLUDE_MAPS = [int]$IncludeMaps.IsPresent
$env:UE4_TO_UE58_SAVE = [int](-not $NoSave.IsPresent)
$env:UE4_TO_UE58_FIX_REDIRECTORS = [int](-not $NoFixRedirectors.IsPresent)

$ScriptPath = Join-Path $PSScriptRoot "transcode_assets.py"
$LogPath = Join-Path (Resolve-Path $ReportDir).Path "UE4ToUE58Transcode.log"

Write-Host "Running UE5.8 asset transcode pass..."
& $UE58EditorCmd $ProjectPath -run=pythonscript -script="$ScriptPath" -unattended -nop4 -nosplash -log="$LogPath"
$ExitCode = $LASTEXITCODE

if ($ExitCode -ne 0) {
    $LatestReport = Get-ChildItem -Path (Resolve-Path $ReportDir).Path -Filter "asset_transcode_*.json" |
        Sort-Object LastWriteTime -Descending |
        Select-Object -First 1

    if ($LatestReport) {
        $Report = Get-Content $LatestReport.FullName -Raw | ConvertFrom-Json
        if ($Report.summary.totals.failed -eq 0) {
            Write-Warning "UnrealEditor-Cmd returned exit code $ExitCode, but the latest transcode report has 0 failed assets: $($LatestReport.FullName)"
            Write-Host "Done. Reports are in: $ReportDir"
            exit 0
        }
    }

    throw "UnrealEditor-Cmd failed with exit code $ExitCode. See log: $LogPath"
}

Write-Host "Done. Reports are in: $ReportDir"
