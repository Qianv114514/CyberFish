param(
    [ValidateSet('waveshare_panel_check', 'waveshare_prism', 'waveshare_qmi8658_compile', 'waveshare_ecosystem', 'waveshare_prism_r3', 'waveshare_prism_tour', 'waveshare_living_tank')]
    [string]$Target = 'waveshare_prism'
)

$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$pio = Join-Path $project 'build/pio-venv/Scripts/pio.exe'
if (!(Test-Path -LiteralPath $pio)) {
    throw 'The project PlatformIO environment is missing. See docs/BUILD_GUIDE.md.'
}

$settings = @{
    PLATFORMIO_CORE_DIR = Join-Path $project 'build/pio-core'
    PLATFORMIO_SETTING_ENABLE_TELEMETRY = 'no'
    TMP = Join-Path $project 'build/pio-tmp'
    TEMP = Join-Path $project 'build/pio-tmp'
}
$previous = @{}
New-Item -ItemType Directory -Force -Path $settings.TEMP | Out-Null
try {
    if ($Target -in 'waveshare_prism_tour', 'waveshare_living_tank') {
        Push-Location $project
        try {
            & g++ -std=c++17 -O2 tools/pack_prism_tour.cpp -lgdiplus -o build/pack_prism_tour.exe
            if ($LASTEXITCODE) { throw 'Tour asset tool build failed' }
            & .\build\pack_prism_tour.exe
            if ($LASTEXITCODE) { throw 'Tour asset conversion failed' }
        } finally { Pop-Location }
    }
    foreach ($name in $settings.Keys) {
        $previous[$name] = [Environment]::GetEnvironmentVariable($name, 'Process')
        [Environment]::SetEnvironmentVariable($name, $settings[$name], 'Process')
    }
    & $pio run --project-dir $project --environment $Target --jobs 6
    exit $LASTEXITCODE
} finally {
    foreach ($name in $previous.Keys) {
        [Environment]::SetEnvironmentVariable($name, $previous[$name], 'Process')
    }
}
