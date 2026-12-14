$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $toolchainBin = 'C:\msys64\ucrt64\bin'
    if (Test-Path $toolchainBin) { $env:Path = "$toolchainBin;$env:Path" }
    if (-not (Test-Path '.\newstok_backend.exe')) { throw 'Build first with .\build.ps1' }
    & .\newstok_backend.exe @args
    exit $LASTEXITCODE
} finally { Pop-Location }
