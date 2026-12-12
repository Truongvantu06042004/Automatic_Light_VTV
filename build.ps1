param(
    [string]$IdfPath = $env:IDF_PATH,
    [Parameter(ValueFromRemainingArguments=$true)] [string[]]$IdfArguments
)
$ErrorActionPreference = 'Stop'
if (-not $IdfPath) { $IdfPath = 'D:/App/ESP-IDF/Espressif/frameworks/esp-idf-v5.4.4' }
if (-not (Test-Path -LiteralPath (Join-Path $IdfPath 'export.ps1'))) {
    throw 'Pass -IdfPath with your ESP-IDF 5.4.x installation, or open an ESP-IDF terminal.'
}
$env:IDF_PATH = $IdfPath
if ($env:IDF_TOOLS_PATH) {
    $taskPython = Join-Path $env:IDF_TOOLS_PATH 'python_env/idf5.4_py3.11_env/Scripts'
    if (Test-Path -LiteralPath $taskPython) { $env:Path = $taskPython + ';' + $env:Path }
}
. (Join-Path $IdfPath 'export.ps1')
if (-not $IdfArguments) { $IdfArguments = @('build') }
& idf.py -C $PSScriptRoot @IdfArguments
exit $LASTEXITCODE
