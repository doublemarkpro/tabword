# Compile and validate only. This script never opens a serial port.
[CmdletBinding()]
param(
    [ValidateRange(1, 64)][int] $Jobs = 8,
    [string] $Pio,
    [string] $PackagesDir = $env:PLATFORMIO_PACKAGES_DIR
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$oldPackages = $env:PLATFORMIO_PACKAGES_DIR
$oldUtf8 = $env:PYTHONUTF8
Push-Location -LiteralPath $root
try {
    if (-not (Test-Path -LiteralPath 'data\book.bin' -PathType Leaf)) {
        throw 'Missing data\book.bin. Build the word pack first.'
    }
    if (-not $Pio) {
        $Pio = Join-Path $HOME '.platformio\penv\Scripts\pio.exe'
        if (-not (Test-Path -LiteralPath $Pio)) {
            $Pio = (Get-Command pio -CommandType Application -ErrorAction Stop).Source
        }
    }
    $Pio = (Get-Command $Pio -CommandType Application -ErrorAction Stop).Source
    if ($PackagesDir) {
        $env:PLATFORMIO_PACKAGES_DIR = (Resolve-Path -LiteralPath $PackagesDir).Path
    }
    $env:PYTHONUTF8 = '1'
    & $Pio run -e tab5 -j $Jobs
    if ($LASTEXITCODE -ne 0) { throw "PlatformIO build failed ($LASTEXITCODE)." }
    $python = Join-Path (Split-Path -Parent $Pio) 'python.exe'
    if (-not (Test-Path -LiteralPath $python)) {
        $python = (Get-Command python -CommandType Application -ErrorAction Stop).Source
    }
    & $python 'tools\package.py'
    if ($LASTEXITCODE -ne 0) { throw "Firmware validation failed ($LASTEXITCODE)." }
} finally {
    Pop-Location
    $env:PLATFORMIO_PACKAGES_DIR = $oldPackages
    $env:PYTHONUTF8 = $oldUtf8
}
