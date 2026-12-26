# Windows helper for the original Tab5. -CheckOnly never opens a serial port.
[CmdletBinding()]
param(
    [string] $Port,
    [switch] $Update,
    [switch] $FirstInstall,
    [switch] $CheckOnly,
    [ValidateRange(115200,1500000)][int] $Baud = 921600
)
$ErrorActionPreference = 'Stop'
$env:PYTHONUTF8 = '1'
$env:PYTHONIOENCODING = 'utf-8'
$root = Split-Path -Parent $PSScriptRoot
$firmware = Join-Path $root 'firmware'
if ($FirstInstall -and $Update) { throw 'Choose either -FirstInstall or -Update.' }
if ($Update) {
    $python = Join-Path $HOME '.platformio\penv\Scripts\python.exe'
    if (-not (Test-Path -LiteralPath $python)) {
        $python = (Get-Command python -CommandType Application -ErrorAction Stop).Source
    }
    $options = @()
    if ($Port) { $options += @('--port', $Port) }
    if ($CheckOnly) { $options += '--check-only' }
    & $python -B (Join-Path $PSScriptRoot 'apply_update.py') @options
    if ($LASTEXITCODE -ne 0) { throw 'Signed update failed. Check the displayed error and device status.' }
    return
} else {
    if (!$FirstInstall -and !$CheckOnly) {
        Write-Host 'Use flash.bat -Update to install a newer signed Word Isle 3 release.'
        Write-Host 'Only for a new device: flash.bat -FirstInstall clears firmware and NVS progress.'
        return
    }
    $name = 'Tab5-Word-Isle.factory.bin'
    $offset = '0x0'
    $notice = 'First install. This replaces existing firmware and clears NVS, including saved progress.'
}
$file = Join-Path $firmware $name
$expected = Get-Content -LiteralPath (Join-Path $firmware 'SHA256SUMS.txt') | Where-Object {
    $_.EndsWith('  ' + $name)
}
$hash = [Security.Cryptography.SHA256]::Create()
try {
    $digest = [BitConverter]::ToString($hash.ComputeHash([IO.File]::ReadAllBytes($file))).Replace('-', '')
} finally { $hash.Dispose() }
if (!$expected -or $expected -ne ($digest + '  ' + $name)) {
    throw "Missing or incorrect SHA256 checksum: $file"
}
Write-Host "Verified $name at $offset"
if ($CheckOnly) { return }

$tool = Join-Path $HOME '.platformio\penv\Scripts\esptool.exe'
if (-not (Test-Path -LiteralPath $tool)) {
    $tool = (Get-Command esptool.exe -CommandType Application -ErrorAction SilentlyContinue).Source
}
if (!$tool) { throw 'Install esptool 5.x or build the project first. See docs\build-notes.md.' }
$ports = @([IO.Ports.SerialPort]::GetPortNames() | Sort-Object)
if (!$ports.Count) { throw 'No COM port. Check the USB-C data cable and Tab5 download mode.' }
if (!$Port) {
    if ($ports.Count -eq 1) { $Port = $ports[0] }
    else { $Port = Read-Host "Enter the Tab5 COM port ($($ports -join ', '))" }
}
if ($Port -notmatch '^COM[0-9]+$' -or $Port -notin $ports) { throw "Port unavailable: $Port" }
Write-Host "M5Stack Tab5 (original ESP32-P4 ES, not Tab5X), $Port" -ForegroundColor Yellow
Write-Host $notice -ForegroundColor Yellow
if ((Read-Host 'Type YES to continue') -cne 'YES') { Write-Host 'Cancelled.'; return }

# Stay in the loader after identifying the hardware. Never force a mismatch.
$probe = & $tool --chip esp32p4 --port $Port --after no-reset flash-id
$status = $LASTEXITCODE
$probe | Out-Host
$info = $probe -join ' '
if ($status -ne 0 -or $info -notmatch 'ESP32-P4 \(revision v([0-9]+)\.([0-9]+)\)') {
    throw 'Cannot identify ESP32-P4 revision. No flash write attempted.'
}
$revision = 100 * [int]$Matches[1] + [int]$Matches[2]
if ($revision -lt 1 -or $revision -gt 199 -or $info -notmatch 'Detected flash size:\s*16\s*MB\b') {
    throw 'Incompatible device. Requires ESP32-P4 v0.1 to v1.99 and 16 MB flash. No flash write attempted.'
}
# Clear stale boot selection only during an explicit fresh installation.
$selector = [IO.Path]::GetTempFileName()
try {
    [byte[]]$blank = [IO.File]::ReadAllBytes($file)[0x9000..0xafff]
    if ($blank.Length -ne 8192 -or ($blank | Where-Object { $_ -ne 255 })) { throw 'Invalid factory image.' }
    [IO.File]::WriteAllBytes($selector, $blank)
    & $tool --chip esp32p4 --port $Port --before no-reset --after hard-reset --baud $Baud write-flash --flash-size keep $offset $file 0xfd0000 $selector
    if ($LASTEXITCODE -ne 0) { throw "Write failed. Check the cable, re-enter download mode and retry with -Baud 460800." }
} finally {
    Remove-Item -LiteralPath $selector -ErrorAction SilentlyContinue
}
Write-Host 'Write completed. If the screen stays blank, restart the Tab5.'
