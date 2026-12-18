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

# Keep the checkout intact. Both the solver and our adapter include this generated
# compatibility header first, so their inline logger definitions remain identical.
$overrides = Join-Path $root 'physics-compat/reactphysics3d/utils'
New-Item $overrides -ItemType Directory -Force | Out-Null
$logger = Get-Content -Raw (Join-Path $source 'include/reactphysics3d/utils/DefaultLogger.h')
$pattern = 'textLower.begin(), ::tolower);'
if (!$logger.Contains($pattern)) { throw 'Unexpected ReactPhysics3D logger implementation.' }
$replacement = 'textLower.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });'
$prefix = "// Modified by Vanaheim for MSVC. Explicit clock headers and safe byte conversion.`n#include <chrono>`n#include <cctype>`n"
Set-Content -Encoding utf8 -NoNewline -Path (Join-Path $overrides 'DefaultLogger.h') -Value ($prefix + $logger.Replace($pattern, $replacement))
