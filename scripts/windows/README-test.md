# MY-QGIS — Windows x64 test bundle

This is an **experimental, unsigned** build of the fork, not an official QGIS
release or a production installer. Use copies of your projects and data.

## Download and start

1. Download **all** `MY-QGIS-windows-x64.7z.*` parts from the same GitHub Release
   into one folder. Optionally check their SHA-256 against `SHA256SUMS.txt` using
   PowerShell's `Get-FileHash -Algorithm SHA256 <filename>`.
2. With **7-Zip**, extract the first part (`.7z.001`). 7-Zip reads the other parts
   automatically. Do not extract each part separately.
3. Open the extracted `QGIS` folder and double-click **`qgis-test.cmd`**. Keep the
   whole folder together; do not move only the executable or launch it from the archive.
4. No administrator rights are required. Windows may warn about unsigned software.

The launcher supplies the bundled Qt/Python/GDAL/PROJ paths and uses a separate
profile directory at `%LOCALAPPDATA%\MY-QGIS-test\profiles`. It does not modify
PATH globally or intentionally reuse your normal QGIS settings. Avoid installing
third-party plugins until you have tested the clean profile.

## Scope

Windows x64, MSVC Release, Qt6, QGIS desktop, Python bindings and 3D are included.
GRASS, QGIS Server and QtWebEngine are not included. This is a portable archive,
not an MSI/EXE installer. It is not code-signed.

The workflow relocates the installed bundle to a path containing spaces, then
runs `smoke-test.py` through the shipped Python launcher with a stripped PATH.
It verifies QGIS/Python/3D imports, a Qt map canvas, GDAL/OGR/memory providers and
the EPSG database. This is **not** an interactive desktop/3D rendering test or a
run of the full QGIS test suite. Publication is blocked if this smoke test fails.

See `BUILD-INFO.txt` for the exact source commit and build URL and `SMOKE-TEST.txt`
for test output. Report startup problems with these details and the Windows
version. Running `qgis-test.cmd` from a Command Prompt can show useful errors.

## Source and licensing

QGIS is free software under the GNU General Public License; see `COPYING.txt`.
Bundled third-party components retain their own licenses, installed under
`share/<package>/copyright` where supplied by vcpkg. Exact source and dependency
versions are recorded by the source commit linked in `BUILD-INFO.txt`, including
`vcpkg/vcpkg.json` and its pinned registry baselines.
