# Incremental PlatformIO build helper.
# Use -Clean only when the selected build cache is damaged or build flags changed.
param(
    [ValidateSet('esp32', 'esp32_diag', 'esp32_ota', 'esp32_staging', 'esp32_staging_ota', 'esp32_production', 'esp32_production_ota', 'native')]
    [string]$Environment = 'esp32',
    [switch]$Clean,
    [ValidateRange(1, 16)]
    [int]$Jobs = 1
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot

if ($Environment -eq 'esp32_ota') {
    $effectiveEnvironment = 'esp32_ota'
} else {
    $effectiveEnvironment = $Environment
}
$buildDir = Join-Path $projectRoot (Join-Path '.pio\build' $effectiveEnvironment)

if ($effectiveEnvironment -eq 'native') {
    $portableMingw = Join-Path $projectRoot '.tools\mingw\mingw64\bin'
    if (Test-Path -LiteralPath $portableMingw) {
        $env:PATH = "$portableMingw;$env:PATH"
    }
}

if ($Clean -and (Test-Path -LiteralPath $buildDir)) {
    Write-Host "Cleaning $buildDir" -ForegroundColor Yellow
    Remove-Item -LiteralPath $buildDir -Recurse -Force
}

Push-Location -LiteralPath $projectRoot
try {
    & pio run -e $effectiveEnvironment -j $Jobs
    if ($LASTEXITCODE -ne 0) {
        throw "Build failed for $effectiveEnvironment (exit code $LASTEXITCODE)."
    }
} finally {
    Pop-Location
}