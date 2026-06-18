# Package Windows build artifacts into a zip for distribution
$exe = "bin\app.exe"
if (-Not (Test-Path $exe)) { Write-Error "Build not found. Run mingw32-make first."; exit 1 }
$zip = "release\translation-windows.zip"
if (-Not (Test-Path "release")) { New-Item -ItemType Directory -Path "release" | Out-Null }
Remove-Item -Force -ErrorAction SilentlyContinue $zip
Compress-Archive -Path bin\* -DestinationPath $zip
Write-Host "Packaged: $zip"
