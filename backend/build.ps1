param([switch]$Test)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $toolchainBin = 'C:\msys64\ucrt64\bin'
    if (Test-Path $toolchainBin) { $env:Path = "$toolchainBin;$env:Path" }
    $sources = @('main.cpp','news.cpp','comments.cpp','interactions.cpp','database.cpp','collector.cpp','summarizer.cpp')
    New-Item -ItemType Directory -Force -Path '.\build\obj' | Out-Null
    $headers = @(Get-ChildItem -Recurse -File -Include '*.h','*.hpp')
    $latestHeader = ($headers | Measure-Object -Property LastWriteTime -Maximum).Maximum
    $objects = @()
    foreach ($source in $sources) {
        $object = ".\build\obj\$([IO.Path]::GetFileNameWithoutExtension($source)).o"
        $sourceTime = (Get-Item $source).LastWriteTime
        $needsBuild = -not (Test-Path $object)
        if (-not $needsBuild) {
            $objectTime = (Get-Item $object).LastWriteTime
            $needsBuild = $sourceTime -gt $objectTime -or $latestHeader -gt $objectTime
        }
        if ($needsBuild) {
            & g++ -std=c++17 -O0 -Wall -Wextra -pedantic -c $source -o $object
            if ($LASTEXITCODE -ne 0) { throw "Compilation failed: $source (exit $LASTEXITCODE)" }
        }
        $objects += $object
    }
    & g++ @objects -pthread -lws2_32 -lcurl -ltinyxml2 -lsqlite3 -o newstok_backend.exe
    if ($LASTEXITCODE -ne 0) { throw "Backend build failed with exit code $LASTEXITCODE" }
    if ($Test) {
        $testObject = '.\build\obj\rss_collector_test.o'
        if (-not (Test-Path $testObject) -or (Get-Item '..\tests\rss_collector_test.cpp').LastWriteTime -gt (Get-Item $testObject -ErrorAction SilentlyContinue).LastWriteTime -or $latestHeader -gt (Get-Item $testObject -ErrorAction SilentlyContinue).LastWriteTime) {
            & g++ -std=c++17 -O0 -Wall -Wextra -pedantic -c ..\tests\rss_collector_test.cpp -o $testObject
            if ($LASTEXITCODE -ne 0) { throw "RSS test compilation failed with exit code $LASTEXITCODE" }
        }
        $unitObjects = @($objects | Where-Object { $_ -notmatch 'main\.o$' }) + $testObject
        & g++ @unitObjects -pthread -lws2_32 -lcurl -ltinyxml2 -lsqlite3 -o rss_collector_test.exe
        if ($LASTEXITCODE -ne 0) { throw "RSS test build failed with exit code $LASTEXITCODE" }
        & .\rss_collector_test.exe
        if ($LASTEXITCODE -ne 0) { throw "RSS tests failed with exit code $LASTEXITCODE" }
        & python ..\tests\e2e_news_lifecycle.py .\newstok_backend.exe
        if ($LASTEXITCODE -ne 0) { throw "HTTP E2E tests failed with exit code $LASTEXITCODE" }
    }
} finally { Pop-Location }
