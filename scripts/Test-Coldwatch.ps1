# Stage a clean x64 game-only distribution, then run a disposable copy.
$ErrorActionPreference = 'Stop'
$root = Join-Path $PWD 'dist/Vanaheim'
$game = Join-Path $PWD 'dist/Coldwatch'
$test = Join-Path $PWD 'dist/Standalone test'
$evidence = Join-Path $PWD 'dist/Smoke/Vanir'
$exe = Get-Item 'bin/Release-*/Coldwatch/Coldwatch.exe'
$bytes = [IO.File]::ReadAllBytes($exe.FullName)
$offset = [BitConverter]::ToInt32($bytes,0x3c)
if ([BitConverter]::ToUInt16($bytes,$offset+4) -ne 0x8664) { throw 'Expected an x64 game executable' }
New-Item -ItemType Directory "$root/Coldwatch",$game | Out-Null
Copy-Item $exe.FullName "$root/Coldwatch/"
Get-ChildItem "$($exe.Directory.FullName)/*.dll" | Copy-Item -Destination "$root/Coldwatch/"
foreach ($item in 'Coldwatch','Game','VanaheimEngine','*.txt','Launch-Coldwatch.cmd') {
    Copy-Item "$root/$item" $game -Recurse
}
Copy-Item 'docs/COLDWATCH.md' $game
Copy-Item $game $test -Recurse
$dir = Join-Path $test 'Coldwatch'
if (Get-ChildItem $test -Filter Vanir.exe -Recurse) { throw 'Unexpected editor in runtime package' }
$env:VANAHEIM_SMOKE = '1'
try {
    $proc = Start-Process -FilePath "$dir/Coldwatch.exe" -WorkingDirectory $env:RUNNER_TEMP -PassThru
    if (!$proc.WaitForExit(120000)) { throw 'Standalone WARP run timed out' }
    if (Test-Path "$dir/smoke-errors.txt") {
        Get-Content "$dir/smoke-errors.txt"
        throw 'Standalone runtime errors'
    }
    if ($proc.ExitCode -ne 0) { throw "Standalone exit code $($proc.ExitCode)" }
    if ((Test-Path "$dir/imgui.ini") -or (Test-Path "$dir/Recovery")) { throw 'Editor settings in standalone' }
    Get-Content "$dir/smoke-standalone.txt"
    $rows = @(Import-Csv "$dir/smoke-runtime-profile.txt")
    if ($rows.Count -ne 10 -or ($rows | Where-Object { $_.mode -ne 'play' -or [int]$_.draws -lt 1 })) {
        throw 'Invalid standalone frame profile'
    }
    foreach ($n in 2..7) {
        if ((Get-Item "$dir/smoke-v097-runtime-0$n.bmp").Length -lt 1024) { throw "Missing runtime frame $n" }
    }
    Copy-Item "$dir/smoke-play.bmp" "$evidence/smoke-standalone-scene.bmp"
} finally {
    if ($proc -and !$proc.HasExited) { Stop-Process -Id $proc.Id -Force }
    Remove-Item Env:VANAHEIM_SMOKE -ErrorAction SilentlyContinue
    Get-ChildItem "$dir/smoke-v*.bmp","$dir/smoke-*.txt" | Copy-Item -Destination $evidence
}
