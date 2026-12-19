$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
function Invoke-KeylessBuild {
  & cmake @args
  if ($LASTEXITCODE -ne 0) { throw "CMake failed ($LASTEXITCODE)" }
}
Invoke-KeylessBuild -S . -B out-msvc -G 'Visual Studio 17 2022' -A x64 -T ClangCL -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded
Invoke-KeylessBuild --build out-msvc --config Release --target Keyless_VST3 Keyless_Standalone --parallel 2
$root = Join-Path $PSScriptRoot 'out-msvc/Keyless_artefacts/Release'
foreach ($name in @('Standalone/KEYLESS.exe','VST3/KEYLESS.vst3')) {
 $path = Join-Path $root $name
 if (!(Test-Path $path)) { throw "Missing $path" }
 Write-Output $path
}
