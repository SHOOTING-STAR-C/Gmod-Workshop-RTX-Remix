<#
.SYNOPSIS
Runs the checks a branch's changes need, and only those (tools\check.py, which takes the same arguments).

.EXAMPLE
tools\check.ps1
tools\check.ps1 --plan
tools\check.ps1 --only test_lights test_flashlight
#>
$ErrorActionPreference = 'Continue'
& python -I -B (Join-Path $PSScriptRoot 'check.py') @args
exit $LASTEXITCODE
