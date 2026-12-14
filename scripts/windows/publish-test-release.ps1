# Publish only the successfully smoke-tested runtime, not the build tree or SDK.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$repo = (Resolve-Path "$PSScriptRoot/../..").Path
$dist = Join-Path $repo 'dist/windows'
$assets = @(Get-ChildItem $dist -File | Sort-Object Name)
if (!($assets.Name -contains 'SHA256SUMS.txt') -or !($assets.Name -contains 'SMOKE-TEST.txt')) {
    throw 'Missing checksums or successful smoke-test evidence'
}
if (!(Select-String -Path "$dist/SMOKE-TEST.txt" -Pattern '^PORTABLE_SMOKE_OK$' -Quiet)) {
    throw 'Refusing to release an unvalidated bundle'
}
$tag = "windows-test-$env:GITHUB_RUN_ID-$env:GITHUB_RUN_ATTEMPT"
$shortSha = $env:GITHUB_SHA.Substring(0, 8)
$notes = @"
## MY-QGIS — Windows x64 test build ($shortSha)

Experimental, unsigned portable build from commit $env:GITHUB_SHA.
Not an official QGIS release. Do not use as your production installation.

### Download and run
1. Download **all** MY-QGIS-windows-x64.7z.* parts from Assets into the same folder.
2. Use **7-Zip** to extract the first part (.7z.001). Do not extract each part separately.
3. Open the extracted QGIS folder and run **qgis-test.cmd** (not bin/qgis.exe directly).
4. Use copies of your projects. This launcher uses a separate MY-QGIS-test profile.

SHA-256 checksums, build information and smoke-test output are attached.
Windows may warn because this test build is not code-signed. No installer or admin rights are required.

### Contents and validation
- Windows x64 / MSVC / Release / Qt6, desktop, Python and 3D enabled.
- Runtime dependencies included; no GRASS, Server or QtWebEngine.
- Relocated-bundle smoke test passed: Python imports, Qt canvas, EPSG database,
  GDAL/OGR/memory providers and 3D bindings. Interactive desktop/3D rendering
  and the complete QGIS test suite have **not** been validated by this workflow.
- Source: https://github.com/$env:GITHUB_REPOSITORY/tree/$env:GITHUB_SHA
- Build: $env:GITHUB_SERVER_URL/$env:GITHUB_REPOSITORY/actions/runs/$env:GITHUB_RUN_ID
"@
$notesPath = Join-Path $env:RUNNER_TEMP 'windows-release-notes.md'
$notes | Set-Content $notesPath -Encoding utf8
# Keep the release hidden until every asset has uploaded successfully.
& gh release create $tag --repo $env:GITHUB_REPOSITORY --target $env:GITHUB_SHA --title "MY-QGIS Windows x64 — test $shortSha" --notes-file $notesPath --draft --prerelease
if ($LASTEXITCODE -ne 0) { throw 'Cannot create draft prerelease' }
$paths = @($assets | ForEach-Object { $_.FullName })
& gh release upload $tag @paths --repo $env:GITHUB_REPOSITORY
if ($LASTEXITCODE -ne 0) { throw "Upload failed; release $tag remains a draft" }
& gh release edit $tag --repo $env:GITHUB_REPOSITORY --draft=false --prerelease --latest=false
if ($LASTEXITCODE -ne 0) { throw 'Cannot publish prerelease' }
$url = & gh release view $tag --repo $env:GITHUB_REPOSITORY --json url --jq .url
if ($LASTEXITCODE -ne 0) { throw 'Cannot read published release URL' }
"Windows test download: $url" | Add-Content $env:GITHUB_STEP_SUMMARY
Write-Output $url
