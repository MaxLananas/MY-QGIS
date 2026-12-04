# Install to a clean directory, relocate, smoke-test and archive the runtime.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$repo = (Resolve-Path "$PSScriptRoot/../..").Path
Set-Location $repo
Start-Transcript -Path "$repo/package.log"
try {
    & cmake --install build --config Release
    if ($LASTEXITCODE -ne 0) { throw 'cmake --install failed' }

    # Testing at a different path (including spaces) catches build-path leakage.
    $bundle = Join-Path $env:RUNNER_TEMP 'QGIS test portable/QGIS'
    if (Test-Path $bundle) { throw "Refusing to overwrite existing bundle: $bundle" }
    New-Item -ItemType Directory -Force (Split-Path $bundle) | Out-Null
    Move-Item "$repo/stage/QGIS" $bundle
    foreach ($file in @('env-qgis.cmd', 'qgis-test.cmd', 'python-qgis.cmd', 'smoke-test.py')) {
        Copy-Item "$PSScriptRoot/$file" $bundle
    }
    Copy-Item "$repo/COPYING" "$bundle/COPYING.txt"
    $vcpkgShare = "$repo/build/vcpkg_installed/x64-windows-release/share"
    foreach ($license in Get-ChildItem "$vcpkgShare/*/copyright" -File) {
        $target = New-Item -ItemType Directory -Force "$bundle/share/$($license.Directory.Name)"
        Copy-Item $license.FullName $target
    }
    Copy-Item "$PSScriptRoot/README-test.md" "$bundle/README-test.md"
    @"
Commit: $env:GITHUB_SHA
Repository: $env:GITHUB_REPOSITORY
Run: $env:GITHUB_SERVER_URL/$env:GITHUB_REPOSITORY/actions/runs/$env:GITHUB_RUN_ID
Configuration: Windows x64, MSVC, Release, Qt6, 3D and Python bindings ON
Limitations: unsigned experimental build; automated tests OFF; no GRASS, Server or QtWebEngine
"@ | Set-Content "$bundle/BUILD-INFO.txt" -Encoding utf8

    foreach ($file in @('bin/qgis.exe', 'bin/python.exe', 'bin/Qt6/plugins/platforms/qwindows.dll', 'share/proj/proj.db')) {
        if (!(Test-Path "$bundle/$file")) { throw "Missing runtime file: $file" }
    }
    # Avoid a build-tree environment file overriding the portable launchers.
    Remove-Item "$bundle/bin/qgis.env" -ErrorAction SilentlyContinue
    @"
[Paths]
Prefix=Qt6
Plugins=plugins
QmlImports=qml
"@ | Set-Content "$bundle/bin/qt.conf" -Encoding ascii

    # Run through the shipped launcher, which strips the runner's PATH and Python paths.
    $smoke = Start-Process -FilePath $env:ComSpec -ArgumentList @('/d', '/c', "`"`"$bundle/python-qgis.cmd`" `"$bundle/smoke-test.py`"`"") -PassThru -RedirectStandardOutput "$repo/smoke-stdout.log" -RedirectStandardError "$repo/smoke-stderr.log"
    if (!$smoke.WaitForExit(120000)) {
        & taskkill /PID $smoke.Id /T /F
        throw 'Portable smoke test timed out after 120 seconds'
    }
    Get-Content "$repo/smoke-stdout.log"
    Get-Content "$repo/smoke-stderr.log"
    if ($smoke.ExitCode -ne 0) { throw "Portable smoke test failed: $($smoke.ExitCode)" }
    if (!(Select-String -Path "$repo/smoke-stdout.log" -Pattern '^PORTABLE_SMOKE_OK$' -Quiet)) {
        throw 'Smoke test did not confirm success'
    }
    Copy-Item "$repo/smoke-stdout.log" "$bundle/SMOKE-TEST.txt"

    $dist = New-Item -ItemType Directory -Force "$repo/dist/windows"
    # Volumes stay below GitHub's 2 GiB per-asset limit; 7-Zip joins them on extract.
    Push-Location (Split-Path $bundle)
    try {
        & 7z a -t7z -mx=3 -v1800m "$dist/MY-QGIS-windows-x64.7z" QGIS
        if ($LASTEXITCODE -ne 0) { throw '7-Zip packaging failed' }
    } finally { Pop-Location }
    Copy-Item "$bundle/README-test.md" $dist
    Copy-Item "$bundle/BUILD-INFO.txt" $dist
    Copy-Item "$bundle/SMOKE-TEST.txt" $dist
    $checksums = Get-ChildItem "$dist/MY-QGIS-windows-x64.7z.*" | Sort-Object Name | ForEach-Object {
        $hash = (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        "$hash  $($_.Name)"
    }
    if (!$checksums) { throw 'No release archive generated' }
    $checksums | Set-Content "$dist/SHA256SUMS.txt" -Encoding ascii
} finally {
    Stop-Transcript
}
