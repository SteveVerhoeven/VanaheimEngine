# Build and stage the standalone Windows x64 game without the editor.
[CmdletBinding()]
param([string]$OutputDirectory = 'dist/Coldwatch-OneClick')
$ErrorActionPreference = 'Stop'

function Invoke-Checked([string]$Executable, [string[]]$Arguments) {
    & $Executable @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Executable failed (exit $LASTEXITCODE). See the output above." }
}

$repo = Split-Path -Parent $PSScriptRoot
$stage = $null
Push-Location $repo
try {
    if (!$IsWindows) { throw 'Coldwatch standalone builds require Windows x64 and PowerShell 7.' }
    $output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDirectory)
    if (Test-Path -LiteralPath $output) { throw "Output already exists: $output. Choose a new -OutputDirectory; existing builds are not replaced." }

    foreach ($tool in 'git', 'cmake', 'python') {
        if (!(Get-Command $tool -CommandType Application -ErrorAction SilentlyContinue)) {
            throw "$tool is not on PATH. Install it before building Coldwatch."
        }
    }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    if (!(Test-Path -LiteralPath $vswhere -PathType Leaf)) {
        throw 'Visual Studio 2022 Build Tools were not found. Install Desktop development with C++ and the Windows SDK.'
    }
    $msbuild = & $vswhere -latest -products '*' -requires Microsoft.Component.MSBuild Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
    if (!$msbuild) { throw 'MSBuild with Windows C++ x64 tools not found. Install the Visual Studio 2022 C++ desktop workload.' }

    $revision = & git rev-parse --verify HEAD
    if ($LASTEXITCODE -ne 0 -or $revision -notmatch '^[0-9a-f]{40}$') { throw 'Could not identify the source commit. Run from a complete Git checkout.' }
    $changes = & git status --porcelain --untracked-files=no
    if ($LASTEXITCODE -ne 0) { throw 'Could not inspect tracked source changes.' }
    $sourceState = if ($changes) { 'tracked changes present; build is not a clean commit' } else { 'tracked files clean before build' }

    Write-Host 'Preparing the pinned DX11 and physics dependencies…'
    & "$PSScriptRoot/Build-Graphics.ps1" -Configuration Release
    & "$PSScriptRoot/Fetch-Physics.ps1"
    Invoke-Checked "$repo/Libs/Premake/premake5.exe" @('vs2022')
    Write-Host 'Building Coldwatch Release x64…'
    Invoke-Checked $msbuild @('VanaheimEngine.sln','/m','/t:Coldwatch','/p:Configuration=Release','/p:Platform=x64')

    $exe = Get-Item -LiteralPath 'bin/Release-windows.x86_64/Coldwatch/Coldwatch.exe'
    $bytes = [IO.File]::ReadAllBytes($exe.FullName)
    if ($bytes.Length -lt 64 -or [BitConverter]::ToUInt16($bytes, 0) -ne 0x5a4d) { throw 'Coldwatch build did not produce a Windows executable.' }
    $pe = [BitConverter]::ToInt32($bytes, 0x3c)
    if ($pe -lt 64 -or $pe -gt $bytes.Length - 6 -or
        [BitConverter]::ToUInt32($bytes, $pe) -ne 0x00004550 -or
        [BitConverter]::ToUInt16($bytes, $pe + 4) -ne 0x8664) {
        throw 'Coldwatch build did not produce an x64 PE executable.'
    }

    $parent = Split-Path -Parent $output
    $stage = Join-Path $parent ('.coldwatch-stage-' + [Guid]::NewGuid().ToString('N'))
    $runtime = Join-Path $stage 'Coldwatch'
    New-Item -ItemType Directory -Force $runtime | Out-Null
    Copy-Item -LiteralPath $exe.FullName -Destination "$runtime/"
    Get-ChildItem -LiteralPath $exe.Directory.FullName -Filter '*.dll' -File |
        Copy-Item -Destination "$runtime/"
    Invoke-Checked 'python' @('scripts/pack_coldwatch.py', "$runtime/Coldwatch.pak", '--manifest', "$runtime/assets.json")

    $copy = @{
        'scripts/Launch-Coldwatch.cmd' = 'Launch-Coldwatch.cmd'
        'docs/COLDWATCH.md' = 'COLDWATCH.md'
        '.deps/FX11/LICENSE' = 'FX11-LICENSE.txt'
        '.deps/DirectXTex/LICENSE' = 'DirectXTex-LICENSE.txt'
        '.deps/reactphysics3d/LICENSE' = 'ReactPhysics3D-LICENSE.txt'
        'VanaheimEngine/Resources/Fonts/Roboto/LICENSE.txt' = 'Roboto-LICENSE.txt'
        'VanaheimEngine/Resources/ThirdParty-cgltf.txt' = 'ThirdParty-cgltf.txt'
        'Libs/IMGUI/LICENSE.txt' = 'ImGui-LICENSE.txt'
        'Libs/yaml_cpp/LICENSE' = 'yaml-cpp-LICENSE.txt'
    }
    foreach ($file in $copy.GetEnumerator()) {
        Copy-Item -LiteralPath $file.Key -Destination (Join-Path $stage $file.Value)
    }
    Set-Content -LiteralPath "$stage/BUILD-COMMIT.txt" -Value $revision
    Set-Content -LiteralPath "$stage/BUILD-ARCH.txt" -Value 'x64'
    Set-Content -LiteralPath "$stage/BUILD-WORKTREE.txt" -Value $sourceState
    # The stage is a sibling, so a failed copy cannot expose a partial output.
    [IO.Directory]::Move($stage, $output)
    Write-Host "Coldwatch x64 is ready: $output"
    Write-Host "Run $output\Launch-Coldwatch.cmd"
} catch {
    [Console]::Error.WriteLine("Coldwatch build failed: $($_.Exception.Message)")
    exit 1
} finally {
    if ($stage -and (Test-Path -LiteralPath $stage)) {
        Remove-Item -LiteralPath $stage -Recurse -Force
    }
    Pop-Location
}
