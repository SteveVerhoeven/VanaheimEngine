# Prepare the native x64 libraries. The Win32 fallback uses the original binaries.
param([ValidateSet('Debug','Release')][string[]]$Configuration = @('Debug','Release'))
$ErrorActionPreference = 'Stop'
$root = Join-Path (Split-Path $PSScriptRoot) '.deps'
New-Item $root -ItemType Directory -Force | Out-Null
function Invoke-Checked($tool, [string[]]$arguments) {
    & $tool @arguments
    if ($LASTEXITCODE -ne 0) { throw "$tool failed with exit code $LASTEXITCODE" }
}
function Build-Library($name, $tag, $commit, [string[]]$options) {
    $source = Join-Path $root $name
    $build = Join-Path $root "$name-build"
    if (!(Test-Path $source)) {
        Invoke-Checked git @('clone','--depth','1','--branch',$tag,"https://github.com/microsoft/$name.git",$source)
    }
    $revision = git -C $source rev-parse HEAD
    if ($LASTEXITCODE -ne 0 -or $revision -ne $commit) {
        throw "Unexpected revision in $source. Expected $commit."
    }
    Invoke-Checked cmake (@('-S',$source,'-B',$build,'-G','Visual Studio 17 2022','-A','x64') + $options)
    foreach ($cfg in $Configuration) {
        Invoke-Checked cmake @('--build',$build,'--config',$cfg,'--parallel','4')
    }
}
Build-Library FX11 aug2024 f4c33640ae6dd562568bf383e6cdb4344549fd6f @()
Build-Library DirectXTex oct2024 9260384a375e0b39e7b22c8c67fd0d060f0c948a @(
    '-DBUILD_TOOLS=OFF','-DBUILD_SAMPLE=OFF','-DBUILD_DX12=OFF','-DBC_USE_OPENMP=OFF')
