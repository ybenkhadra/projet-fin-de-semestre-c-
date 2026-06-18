# PowerShell wrapper to run the compiled app in demo mode with auto-learn enabled
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Definition
$bin = Join-Path $scriptDir '..\bin\app.exe' | Resolve-Path -Relative
if (-not (Test-Path $bin)) {
  Write-Host "Binary not found. Build first using the provided Tasks or Makefile."
  exit 1
}
$env:TRANSLATION_API_MODE = 'demo'
$env:AUTO_LEARN = '1'
& $bin
