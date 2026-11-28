# dev.ps1 - one entry for Windows development.
# setup: install toolchain; build: configure and compile; test: build then ctest;
# run: build then start the GUI; doctor: environment check; clean: remove build dir.
# MSVC variables are loaded in this process so cmake and ninja can find cl.exe.
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [ValidateSet('setup', 'build', 'test', 'run', 'doctor', 'clean', 'help')]
    [string]$Command = 'help',

    [ValidateSet('default', 'debug', 'fast')]
    [string]$Preset = 'default',

    [switch]$Force
)

$ErrorActionPreference = 'Stop'
$RepoRoot = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$DepsRoot = if ($env:PS_DEPS_ROOT) { $env:PS_DEPS_ROOT } else { Join-Path $env:USERPROFILE '.ps-deps' }
$SetupBat = Join-Path $RepoRoot 'tools\ps-setup.bat'

function Write-Step($Message) {
    Write-Host "[dev] $Message"
}

function Get-BuildDir {
    switch ($Preset) {
        'debug' { Join-Path $RepoRoot 'build-debug' }
        'fast' { Join-Path $RepoRoot 'build-fast' }
        default { Join-Path $RepoRoot 'build' }
    }
}

function Invoke-Setup {
    Write-Step 'installing toolchain (git, python, cmake, ninja, ccache, msvc, qt, rust)'
    & $SetupBat bootstrap
    if ($LASTEXITCODE -ne 0) {
        throw "setup failed with exit code $LASTEXITCODE"
    }
}

function Resolve-Cmake {
    $cmd = Get-Command cmake.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd) { return $cmd.Source }
    $managed = Join-Path $DepsRoot 'bin\cmake.exe'
    if (Test-Path $managed) { return $managed }
    return $null
}

function Get-VsRoot {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { return $null }
    $root = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($LASTEXITCODE -ne 0 -or -not $root) { return $null }
    return $root.Trim()
}

function Import-MsvcEnv {
    $vsRoot = Get-VsRoot
    if (-not $vsRoot) {
        throw 'Visual Studio C++ tools not found; run: tools\dev.bat setup'
    }
    $vcvars = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'
    if (-not (Test-Path $vcvars)) {
        throw "vcvars64.bat not found under $vsRoot"
    }
    Write-Step 'loading MSVC environment'
    $lines = & $env:ComSpec /c "call `"$vcvars`" >nul 2>&1 && set"
    if ($LASTEXITCODE -ne 0) {
        throw 'vcvars64.bat failed'
    }
    foreach ($line in $lines) {
        if ($line -match '^([^=]+)=(.*)$') {
            $name = $Matches[1]
            if (-not $name.StartsWith('=')) {
                Set-Item -Path "Env:$name" -Value $Matches[2]
            }
        }
    }
    if (-not (Get-Command cl.exe -CommandType Application -ErrorAction SilentlyContinue)) {
        throw 'cl.exe still not in PATH after loading MSVC environment'
    }
}

function Initialize-Toolchain {
    $cmake = Resolve-Cmake
    if (-not $cmake -or -not (Get-VsRoot)) {
        Invoke-Setup
        $cmake = Resolve-Cmake
    }
    if (-not $cmake) {
        throw 'cmake not found after setup; run: tools\dev.bat doctor'
    }
    return $cmake
}

function Invoke-Configure($Cmake) {
    Write-Step "configure preset $Preset"
    & $Cmake --preset $Preset
    if ($LASTEXITCODE -ne 0) {
        throw "configure failed with exit code $LASTEXITCODE"
    }
}

function Invoke-Build {
    $cmake = Initialize-Toolchain
    Import-MsvcEnv
    $buildDir = Get-BuildDir
    if (-not (Test-Path (Join-Path $buildDir 'CMakeCache.txt'))) {
        Invoke-Configure $cmake
    }
    Write-Step "building preset $Preset"
    & $cmake --build --preset $Preset --parallel
    if ($LASTEXITCODE -ne 0) {
        throw "build failed with exit code $LASTEXITCODE"
    }
    Write-Step "build done: $buildDir"
}

function Find-GuiExe {
    $buildDir = Get-BuildDir
    $candidates = @(
        (Join-Path $buildDir 'src\application\assembly\plotscope-gui.exe'),
        (Join-Path $buildDir 'plotscope-gui.exe'),
        (Join-Path $buildDir 'bin\plotscope-gui.exe')
    )
    foreach ($candidate in $candidates) {
        if (Test-Path $candidate) { return $candidate }
    }
    $found = Get-ChildItem $buildDir -Filter 'plotscope-gui.exe' -File -Recurse -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($found) { return $found.FullName }
    throw "plotscope-gui.exe not found under $buildDir; build may have failed"
}

function Invoke-Test {
    Invoke-Build
    $buildDir = Get-BuildDir
    Write-Step 'running ctest'
    & ctest --test-dir $buildDir --output-on-failure
    if ($LASTEXITCODE -ne 0) {
        throw "ctest failed with exit code $LASTEXITCODE"
    }
    Write-Step 'ctest passed'
}

function Invoke-Run {
    Invoke-Build
    $exe = Find-GuiExe
    Write-Step "starting $exe"
    Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe)
}

function Invoke-Clean {
    $buildDir = Get-BuildDir
    if (-not (Test-Path $buildDir)) {
        Write-Step "nothing to clean: $buildDir"
        return
    }
    if (-not $Force) {
        $answer = Read-Host "remove $buildDir? [y/N]"
        if ($answer -notmatch '^(y|yes)$') {
            Write-Step 'canceled'
            return
        }
    }
    Remove-Item -LiteralPath $buildDir -Recurse -Force
    Write-Step "removed $buildDir"
}

function Show-Help {
    @'
Usage: tools\dev.bat <command> [-Preset default|debug|fast] [-Force]

  setup    install the managed toolchain (git, python, cmake, ninja, ccache,
           msvc, qt, rust)
  build    load MSVC, configure if needed, then compile
  test     build, then run ctest
  run      build, then start plotscope-gui
  doctor   print the environment check
  clean    remove the build directory for the selected preset

Examples:
  tools\dev.bat setup
  tools\dev.bat build
  tools\dev.bat test
  tools\dev.bat run
'@ | Write-Host
}

Push-Location $RepoRoot
try {
    switch ($Command) {
        'setup' { Invoke-Setup }
        'build' { Invoke-Build }
        'test' { Invoke-Test }
        'run' { Invoke-Run }
        'doctor' {
            if (-not (Resolve-Cmake)) {
                Write-Step 'cmake not found; run: tools\dev.bat setup'
            }
            & $SetupBat check
            if ($LASTEXITCODE -ne 0) {
                throw "check failed with exit code $LASTEXITCODE"
            }
        }
        'clean' { Invoke-Clean }
        default { Show-Help }
    }
}
finally {
    Pop-Location
}
