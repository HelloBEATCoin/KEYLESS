$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot/.."
$compiler = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (!(Test-Path $compiler)) {
  choco install innosetup --yes --no-progress
  if (!(Test-Path $compiler)) { throw 'Install Inno Setup 6 first.' }
}
New-Item dist -ItemType Directory -Force | Out-Null
git archive -o dist/Source.zip HEAD
if ($LASTEXITCODE) { throw 'Source archive failed' }
& $compiler windows/setup.iss
if ($LASTEXITCODE) { throw 'Setup compilation failed' }
