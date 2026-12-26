$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$publish = Join-Path $root 'dist/native'
$zip = Join-Path $root 'dist/PawCursor-Windows-x64.zip'
& "$PSScriptRoot/native/build.cmd"
if ($LASTEXITCODE -ne 0) { throw 'Native build failed' }
$test = Start-Process -FilePath "$publish/PawCursor.exe" -ArgumentList '--self-test' -PassThru -Wait -WindowStyle Hidden
if ($test.ExitCode -ne 0) { throw "PawCursor self-test failed ($($test.ExitCode))" }
Compress-Archive -LiteralPath "$publish/PawCursor.exe","$root/LICENSE","$PSScriptRoot/QuickStart.txt" -DestinationPath $zip -Force
Get-FileHash -LiteralPath $zip -Algorithm SHA256
