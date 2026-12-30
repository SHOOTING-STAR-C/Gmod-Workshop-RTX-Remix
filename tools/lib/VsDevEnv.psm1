# Finds the MSVC x64 toolchain and imports its environment into the current PowerShell process.

function Find-VsInstallation {
    <# Returns the folder of a Visual Studio / Build Tools install that has the x64 C++ tools, or $null. #>
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $path = & $vswhere -latest -prerelease -products * `
            -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath |
            Select-Object -First 1
        if ($path -and (Test-Path (Join-Path $path 'VC\Auxiliary\Build\vcvars64.bat'))) { return $path }
    }
    # vswhere does not list every Build Tools install (it lists none on the main dev machine),
    # so also probe the standard install folders.
    foreach ($base in @(${env:ProgramFiles}, ${env:ProgramFiles(x86)})) {
        foreach ($version in '18', '2022') {
            foreach ($edition in 'Enterprise', 'Professional', 'Community', 'BuildTools') {
                $path = Join-Path $base "Microsoft Visual Studio\$version\$edition"
                if (Test-Path (Join-Path $path 'VC\Auxiliary\Build\vcvars64.bat')) { return $path }
            }
        }
    }
    return $null
}

function Get-VsDevEnvKey([string] $Vs) {
    # What the compiler's environment depends on: its scripts, the tools they choose, and the installed Windows SDKs.
    $parts = foreach ($name in 'VC\Auxiliary\Build\vcvars64.bat', 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt',
                             'Common7\Tools\VsDevCmd.bat', 'Common7\Tools\vsdevcmd\ext', 'VC\Tools\MSVC') {
        $item = Get-Item -LiteralPath (Join-Path $Vs $name) -ErrorAction SilentlyContinue
        if ($item) { "$name $($item.LastWriteTimeUtc.Ticks)" }
    }
    $kits = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\Include'
    $sdks = if (Test-Path -LiteralPath $kits) { (Get-ChildItem -LiteralPath $kits -Directory).Name -join ',' }
    (@("$Vs") + $parts + "$sdks") -join '|'
}

function Enter-VsDevEnv {
    <# Imports the vcvars64 environment (cl, link, Windows SDK, bundled CMake and Ninja). Safe to call twice. #>
    [CmdletBinding()]
    param()
    if ($env:VSCMD_ARG_TGT_ARCH -eq 'x64' -and (Get-Command cl.exe -ErrorAction SilentlyContinue)) { return }

    $vs = Find-VsInstallation
    if (-not $vs) { throw 'No Visual Studio or Build Tools install with the x64 C++ tools was found.' }
    # vcvars64.bat takes three to six seconds. What it added the last time is in out\cache, for the same Visual Studio.
    $key = Get-VsDevEnvKey $vs
    $cache = Join-Path $PSScriptRoot '..\..\out\cache\vcvars.json'
    try {
        $known = [IO.File]::ReadAllText($cache) | ConvertFrom-Json
        if ($known.key -ceq $key -and $known.path.Count -and (Test-Path -LiteralPath $known.compiler)) {
            foreach ($item in $known.set.PSObject.Properties) { [Environment]::SetEnvironmentVariable($item.Name, $item.Value, 'Process') }
            $have = $env:PATH -split ';'
            $env:PATH = (@($known.path | Where-Object { $have -notcontains $_ }) + $env:PATH) -join ';'
            Write-Verbose "MSVC environment remembered for $vs"
            return
        }
    } catch { }   # none yet, or damaged: ask again
    $before = @{}
    foreach ($entry in [Environment]::GetEnvironmentVariables('Process').GetEnumerator()) { $before[$entry.Key] = $entry.Value }
    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    $lines = & cmd.exe /d /s /c "`"$vcvars`" >nul 2>&1 && set"
    if ($LASTEXITCODE -ne 0) { throw "vcvars64.bat failed: $vcvars" }
    foreach ($line in $lines) {
        $i = $line.IndexOf('=')
        if ($i -gt 0) { [Environment]::SetEnvironmentVariable($line.Substring(0, $i), $line.Substring($i + 1), 'Process') }
    }

    # vcvars normally puts the bundled CMake and Ninja on PATH; add them if this install did not.
    foreach ($tool in 'CMake\CMake\bin', 'CMake\Ninja') {
        $dir = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\$tool"
        if ((Test-Path $dir) -and -not (($env:PATH -split ';') -contains $dir)) { $env:PATH = "$dir;$env:PATH" }
    }
    Write-Verbose "MSVC environment from $vcvars"
    try {
        $set = @{}
        foreach ($entry in [Environment]::GetEnvironmentVariables('Process').GetEnumerator()) {
            if ($entry.Key -ne 'PATH' -and $before[$entry.Key] -cne $entry.Value) { $set[$entry.Key] = $entry.Value }
        }
        $old = "$($before['PATH'])" -split ';'
        $new = @($env:PATH -split ';' | Where-Object { $_ -and $old -notcontains $_ } | Select-Object -Unique)
        $text = @{ key = $key; compiler = (Get-Command cl.exe).Source; path = $new; set = $set } | ConvertTo-Json -Depth 4 -Compress
        New-Item -ItemType Directory -Force -Path (Split-Path $cache) | Out-Null
        $temporary = "$cache.$PID"
        [IO.File]::WriteAllText($temporary, $text)
        Move-Item -LiteralPath $temporary -Destination $cache -Force
    } catch { Write-Verbose "MSVC environment not remembered: $_" }
}

Export-ModuleMember -Function Find-VsInstallation, Enter-VsDevEnv
