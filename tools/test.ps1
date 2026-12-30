<#
.SYNOPSIS
Runs every check in the repo: documentation conventions, Python tool tests, C++ build and tests.

.DESCRIPTION
For uploads and releases. A pull request needs only what its files can break: tools\check.ps1.
The C++ build comes first (some Python tests use nlctl and the bootstrap), then the conventions, CTest and every
Python test file side by side (tools\check.py --all), as many as the computer has room for beside a person.
Each pass is remembered for check.ps1; what is remembered counts here only with -Reuse.

.EXAMPLE
tools\test.ps1
tools\test.ps1 -SkipNative         # Python and convention checks only
tools\test.ps1 -Config Release
tools\test.ps1 -VisibleDesktop     # tests' windows on the screen (NL_TESTS_VISIBLE_DESKTOP=1)
tools\test.ps1 -Config Release -ReleaseTrust   # the gate a v* tag's build runs, with release signing trust (a rehearsal)
tools\test.ps1 -Config Release -Reuse          # leave out what passed before with the same inputs
tools\test.ps1 -Config Release -Jobs 12        # so many at once, whoever is at the computer
#>
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')] [string] $Config = 'Debug',
    [switch] $SkipNative,
    [switch] $VisibleDesktop,
    # Builds with tools\build.ps1 -ReleaseTrust, then runs every check against that build: the gate of a v* tag's
    # GitHub build, rehearsed locally. Its build is never bundled; the next ordinary run builds the development tier.
    [switch] $ReleaseTrust,
    # Count passes remembered from the same inputs (tools\check.py). Not for a release: its gate runs everything.
    [switch] $Reuse,
    # How many at once (default: tools\lib\courtesy.py, 4 while somebody is at the computer, else 12).
    [ValidateRange(0, 64)] [int] $Jobs = 0
)
$ErrorActionPreference = 'Stop'
if ($ReleaseTrust -and $SkipNative) { throw '-ReleaseTrust rehearses the release build: it cannot be combined with -SkipNative.' }
if ($ReleaseTrust -and $Reuse) { throw '-ReleaseTrust rehearses the release gate, which runs everything: it cannot be combined with -Reuse.' }
$repo = Split-Path -Parent $PSScriptRoot
# Test programs run on a desktop that is never shown (lib\hidden_desktop.py), so no window or console they open
# reaches the screen or takes the keyboard focus. -VisibleDesktop runs them on the screen's desktop instead.
$savedVisible = $env:NL_TESTS_VISIBLE_DESKTOP
if ($VisibleDesktop) { $env:NL_TESTS_VISIBLE_DESKTOP = '1' }
$failed = [System.Collections.Generic.List[string]]::new()
# Test scratch stays inside the repo (AGENTS.md rule 9); tempfile and child processes use TEMP/TMP.
$scratch = Join-Path $repo 'out\tmp'
New-Item -ItemType Directory -Force -Path $scratch | Out-Null

function Invoke-Step([string] $Name, [scriptblock] $Body) {
    Write-Host "==> $Name" -ForegroundColor Cyan
    $ErrorActionPreference = 'Continue'   # native tools signal failure through exit codes
    $global:LASTEXITCODE = 0
    $savedTemp, $savedTmp = $env:TEMP, $env:TMP
    $env:TEMP = $scratch
    $env:TMP = $scratch
    try {
        & $Body
        if ($LASTEXITCODE -ne 0) { throw "exit code $LASTEXITCODE" }
    } catch {
        Write-Host "FAILED: $Name ($_)" -ForegroundColor Red
        $failed.Add($Name)
    } finally {
        $env:TEMP = $savedTemp
        $env:TMP = $savedTmp
    }
}

$arguments = @('--all')
if ($Jobs) { $arguments += '--jobs', $Jobs }
if ($Reuse) { $arguments += '--reuse' }
$native = ''
if (-not $SkipNative) {
    Invoke-Step "C++ build ($Config)" {
        & (Join-Path $PSScriptRoot 'build.ps1') -Config $Config -NoTests -ReleaseTrust:$ReleaseTrust -Jobs $Jobs
    }
    if (-not $failed.Count) {
        $arguments += '--ctest', "win64-$($Config.ToLowerInvariant())"
        $native = ', C++ tests'
    }
}
Invoke-Step "conventions$native, Python tests (tools\check.py --all)" {
    python -I -B (Join-Path $PSScriptRoot 'check.py') @arguments
}
$env:NL_TESTS_VISIBLE_DESKTOP = $savedVisible

if ($failed.Count) {
    Write-Host ("{0} step(s) failed: {1}" -f $failed.Count, ($failed -join '; ')) -ForegroundColor Red
    exit 1
}
Write-Host 'All checks passed.' -ForegroundColor Green
