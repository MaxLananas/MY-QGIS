# Catch PowerShell parse errors before spending hours building dependencies.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$invalid = $false
foreach ($script in Get-ChildItem "$PSScriptRoot/*.ps1" -File) {
    $tokens = $null
    $parseErrors = $null
    $null = [System.Management.Automation.Language.Parser]::ParseFile($script.FullName, [ref]$tokens, [ref]$parseErrors)
    foreach ($parseError in $parseErrors) {
        Write-Output "$($script.Name):$($parseError.Extent.StartLineNumber): $($parseError.Message)"
        $invalid = $true
    }
}
if ($invalid) { throw 'Windows release scripts contain syntax errors' }
Write-Output 'All Windows release PowerShell scripts parsed successfully.'
