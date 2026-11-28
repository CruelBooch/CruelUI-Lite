param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug',
    [switch]$Clean,
    [switch]$Test
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$out = Join-Path $root "out\$Configuration"
$obj = Join-Path $root "out\obj"

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$msbuild = $null
if (Test-Path $vswhere) {
    $msbuild = & $vswhere -latest -prerelease -requires Microsoft.Component.MSBuild `
        -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
}
if (-not $msbuild) {
    $msbuild = 'C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe'
}
if (-not (Test-Path $msbuild)) {
    throw "MSBuild not found. Install Visual Studio 2026 C++ workload."
}

if ($Clean) {
    Remove-Item (Join-Path $out 'cruelui.lib') -Force -ErrorAction SilentlyContinue
    Remove-Item (Join-Path $obj "cruelui\$Configuration") -Recurse -Force -ErrorAction SilentlyContinue
}

Get-Process cruelui_gallery, cruelui_demo, cruelui_hello -ErrorAction SilentlyContinue | Stop-Process -Force

function Invoke-MSBuild([string[]]$arguments) {
    & $msbuild @arguments
    if ($LASTEXITCODE -ne 0) {
        throw "MSBuild failed with exit code $LASTEXITCODE"
    }
}

# Build the static library once before any executable links it. This avoids
# the intermittent LNK1235 corruption seen with parallel project builds.
$common = @(
    '/nologo', '/m:1', '/v:minimal',
    "/p:Configuration=$Configuration", '/p:Platform=x64'
)
try {
    Invoke-MSBuild ($common + @((Join-Path $root 'cruelui.vcxproj')))
    $projects = @('cruelui_tests.vcxproj', 'cruelui_hello.vcxproj',
                  'cruelui_demo.vcxproj', 'cruelui_gallery.vcxproj')
    foreach ($project in $projects) {
        Invoke-MSBuild ($common + @('/p:BuildProjectReferences=false',
                                    (Join-Path $root $project)))
    }
} catch {
    Write-Host 'Retrying after clearing the static library...' -ForegroundColor Yellow
    Remove-Item (Join-Path $out 'cruelui.lib') -Force -ErrorAction SilentlyContinue
    Remove-Item (Join-Path $obj "cruelui\$Configuration") -Recurse -Force -ErrorAction SilentlyContinue
    Invoke-MSBuild ($common + @((Join-Path $root 'cruelui.vcxproj')))
    $projects = @('cruelui_tests.vcxproj', 'cruelui_hello.vcxproj',
                  'cruelui_demo.vcxproj', 'cruelui_gallery.vcxproj')
    foreach ($project in $projects) {
        Invoke-MSBuild ($common + @('/p:BuildProjectReferences=false',
                                    (Join-Path $root $project)))
    }
}

if ($Test) {
    $tests = Join-Path $out 'cruelui_tests.exe'
    & $tests
    if ($LASTEXITCODE -ne 0) {
        throw "Tests failed with exit code $LASTEXITCODE"
    }
}

Write-Host "Build complete: $Configuration" -ForegroundColor Green
