# Builds the mod from source\: compiled\plugins\rtc.asi, and release\RTC-<version>.zip with it, ready to share.
#   powershell -ExecutionPolicy Bypass -File build.ps1
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
New-Item -ItemType Directory -Force "$here\build", "$here\release" | Out-Null

& "$here\source\plugin\build.cmd"
if ($LASTEXITCODE) { Write-Host 'The plugin was not built.'; exit 1 }

# The zip is laid out like the title's folder. The licences have to go with it.
$version = [regex]::Match((Get-Content -Raw "$here\source\plugin\rtc.cpp"), '#define RTC_VERSION "([^"]+)"').Groups[1].Value
$zip = "$here\release\RTC-$version.zip"
$pack = "$here\build\pack"
if (Test-Path $pack) { Remove-Item $pack -Recurse }
New-Item -ItemType Directory "$pack\plugins" | Out-Null
Copy-Item "$here\compiled\plugins\rtc.asi" "$pack\plugins"
@('RTC', '', (Get-Content -Raw "$here\LICENSE"), 'VISE, whose plugin interface RTC uses', '', (Get-Content -Raw "$here\licenses\VISE.txt")) |
  Set-Content "$pack\RTC licences.txt" -Encoding UTF8
Compress-Archive "$pack\*" $zip -Force
Write-Host "Built compiled\plugins\rtc.asi and release\RTC-$version.zip."
