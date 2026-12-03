$ErrorActionPreference = 'Stop'
$cli = Join-Path $env:LOCALAPPDATA 'Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
$config = Join-Path $env:USERPROFILE '.arduinoIDE\arduino-cli.yaml'
$sketch = Join-Path $PSScriptRoot 'TRAX_HTTP_Starter'
$build = Join-Path $PSScriptRoot '..\work\build'
& $cli compile --config-file $config --fqbn 'esp32:esp32:esp32cam:PartitionScheme=default' --build-path $build --output-dir (Join-Path $PSScriptRoot 'firmware') $sketch
if ($LASTEXITCODE -ne 0) { throw 'Firmware compilation failed' }
$image = Get-Item -LiteralPath (Join-Path $PSScriptRoot 'firmware\TRAX_HTTP_Starter.ino.bin')
# esp32cam leaves upload.maximum_size at 3 MB even for its 'default' menu item.
# Validate against the actual default.csv OTA slot (0x140000), not CLI percentage.
if ($image.Length -gt 0x140000) { throw 'Image exceeds the selected 1,310,720-byte OTA slot' }
Write-Output ("OTA image: {0} bytes; slot: 1,310,720 bytes; free: {1} bytes" -f $image.Length,(0x140000-$image.Length))
