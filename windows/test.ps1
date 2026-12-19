$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot/.."
if ($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Disposable GitHub runner required' }
$setup = (Resolve-Path 'dist/KEYLESS-0.7.0-Windows-x64-Setup.exe').Path
$app = "$env:ProgramFiles\KEYLESS"
$vst = "$env:CommonProgramFiles\VST3\KEYLESS.vst3"
$link = "$env:ProgramData\Microsoft\Windows\Start Menu\Programs\KEYLESS\KEYLESS.lnk"
$root = "out-msvc/Keyless_artefacts/Release"
function RunSetup($file) {
  $p = Start-Process $file -ArgumentList '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-' -Wait -PassThru
  if ($p.ExitCode) { throw "Installer returned $($p.ExitCode)" }
}
if ((Test-Path $app) -or (Test-Path $vst)) { throw 'Runner is not clean' }
foreach ($phase in 'install','repair') {
  RunSetup $setup
  foreach ($path in @("$app\Source.zip","$app\QuickStart.txt",$link,"$app\KEYLESS.exe","$vst\Contents\x86_64-win\KEYLESS.vst3")) {
    if (!(Test-Path -LiteralPath $path)) { throw "Missing $path" }
  }
  if ((Get-FileHash "$root/Standalone/KEYLESS.exe").Hash -ne (Get-FileHash "$app/KEYLESS.exe").Hash) { throw 'App mismatch' }
  if ((Get-FileHash "$root/VST3/KEYLESS.vst3/Contents/x86_64-win/KEYLESS.vst3").Hash -ne (Get-FileHash "$vst/Contents/x86_64-win/KEYLESS.vst3").Hash) { throw 'VST mismatch' }
  Write-Host "PASS $phase and binary hashes"
}
if (Test-Path 'out-msvc/Release/keyless_host.exe') {
  & ./out-msvc/Release/keyless_host.exe "$vst\Contents\x86_64-win\KEYLESS.vst3"
  if ($LASTEXITCODE) { throw 'Installed VST3 failed native latency test' }
}
RunSetup "$app\unins000.exe"
foreach ($path in @("$app\KEYLESS.exe","$vst\Contents\x86_64-win\KEYLESS.vst3",$link)) {
  if (Test-Path $path) { throw "Still present $path" }
}
Write-Host 'PASS uninstall'
