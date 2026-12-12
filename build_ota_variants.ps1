<#
.SYNOPSIS
Builds all three RainMaker OTA demonstration images into ota_images/.

.DESCRIPTION
Run this script from an ESP-IDF PowerShell terminal. Each version uses an
independent CMake build directory so its embedded firmware version and
RainMaker device schema cannot leak into another variant.
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$projectRoot = $PSScriptRoot
$outputDirectory = Join-Path $projectRoot 'ota_images'
$versions = '1.1.6', '1.1.7', '1.1.8'
# A full ESP-IDF build can launch hundreds of compiler processes. Build one at
# a time by default so the script remains reliable on the classroom PC.
$buildJobs = if ($env:SL_OTA_BUILD_JOBS) { $env:SL_OTA_BUILD_JOBS } else { '1' }

function Assert-OtaTlsConfig([string]$buildDirectory)
{
    $header = Join-Path $projectRoot "$buildDirectory\config\sdkconfig.h"
    if (-not (Test-Path $header)) {
        throw "ESP-IDF did not generate $header"
    }
    $content = Get-Content -Raw $header
    foreach ($line in @(
        '#define CONFIG_MBEDTLS_SSL_IN_CONTENT_LEN 16384',
        '#define CONFIG_MBEDTLS_DYNAMIC_BUFFER 1',
        '#define CONFIG_MBEDTLS_DYNAMIC_FREE_CONFIG_DATA 1'
    )) {
        if (-not $content.Contains($line)) {
            throw "TLS OTA configuration is stale in $buildDirectory. Run idf.py reconfigure again. Missing: $line"
        }
    }
}

if (-not (Get-Command idf.py -ErrorAction SilentlyContinue)) {
    throw 'idf.py was not found. Open ESP-IDF PowerShell, then run .\build_ota_variants.ps1 again.'
}

New-Item -ItemType Directory -Force -Path $outputDirectory | Out-Null

Push-Location $projectRoot
try {
    foreach ($version in $versions) {
        $tag = $version.Replace('.', '_')
        $buildDirectory = "build_ota_$tag"
        Write-Host "`n=== Building Smart Light OTA $version ===" -ForegroundColor Cyan
        # idf.py itself calls Ninja without a job limit. Configure with idf.py,
        # then invoke Ninja explicitly with a bounded number of workers.
        & idf.py -B $buildDirectory -D "SL_OTA_DEMO_VERSION=$version" reconfigure
        if ($LASTEXITCODE -ne 0) {
            throw "Configuration failed for OTA version $version."
        }
        Assert-OtaTlsConfig $buildDirectory
        & ninja -C $buildDirectory -j $buildJobs all
        if ($LASTEXITCODE -ne 0) {
            throw "Build failed for OTA version $version."
        }

        $source = Join-Path $projectRoot "$buildDirectory\smart_light_project.bin"
        $destination = Join-Path $outputDirectory "smart_light_project-$version.bin"
        if (-not (Test-Path $source)) {
            throw "Expected firmware binary was not produced: $source"
        }
        Copy-Item -LiteralPath $source -Destination $destination -Force
        Write-Host "Created $destination" -ForegroundColor Green
    }
}
finally {
    Pop-Location
}

Write-Host "`nUpload the .bin files in ota_images to ESP RainMaker Dashboard > Firmware images." -ForegroundColor Yellow
