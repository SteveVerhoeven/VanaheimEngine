# The solver is compiled as a static library for the selected VS platform.
$ErrorActionPreference = 'Stop'
$root = Join-Path (Split-Path $PSScriptRoot) '.deps'
$source = Join-Path $root 'reactphysics3d'
$commit = 'cd958bbc0c6e84a869388cba6613f10cc645b3cb'
New-Item $root -ItemType Directory -Force | Out-Null
if (!(Test-Path $source)) {
    git clone --depth 1 --branch v0.10.2 https://github.com/DanielChappuis/reactphysics3d.git $source
    if ($LASTEXITCODE -ne 0) { throw 'Failed to fetch ReactPhysics3D.' }
}
$revision = git -C $source rev-parse HEAD
if ($LASTEXITCODE -ne 0 -or $revision -ne $commit) {
    throw "Unexpected revision in $source. Expected $commit."
}
