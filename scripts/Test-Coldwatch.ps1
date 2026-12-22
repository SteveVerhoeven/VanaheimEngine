# Stage a clean x64 game-only distribution, then run a disposable copy.
$ErrorActionPreference = 'Stop'
$root = Join-Path $PWD 'dist/Vanaheim'
$game = Join-Path $PWD 'dist/Coldwatch'
$test = Join-Path $PWD 'dist/Standalone test'
$evidence = Join-Path $PWD 'dist/Smoke/Vanir'
# The editor ran first. Check actual ImGui hits in the packaged editor.
$hits = Get-Content "$evidence/smoke-ui01.txt"
foreach ($expected in 'Copy the selected branch disabled=1','Run a temporary copy of the scene disabled=0',
    'Minimize the editor disabled=0','Add a transform without a mesh disabled=0') {
    if (!($hits | Select-String -Quiet -SimpleMatch -Pattern $expected)) { throw "Missing UI hover: $expected" }
}
foreach ($n in 2,3,10,11,12,13,14,15) {
    if ((Get-Item "$evidence/smoke-ui01-$n.bmp").Length -lt 1024) { throw "Missing control frame $n" }
}
foreach ($n in 76..79) {
    if ((Get-Item "$evidence/smoke-qol03-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing VE-QOL-03 frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol03.txt" -Pattern '^VE-QOL-03 .*passed$')) {
    throw 'VE-QOL-03 verification incomplete'
}
foreach ($n in 80..83) {
    if ((Get-Item "$evidence/smoke-qol15-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing VE-QOL-15 frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol15.txt" -Pattern '^VE-QOL-15 .*passed$')) {
    throw 'VE-QOL-15 verification incomplete'
}
foreach ($n in 84..87) {
    if ((Get-Item "$evidence/smoke-qol16-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing VE-QOL-16 frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol16.txt" -Pattern '^VE-QOL-16 .*passed$')) {
    throw 'VE-QOL-16 verification incomplete'
}
foreach ($n in 88..91) {
    if ((Get-Item "$evidence/smoke-qol17-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing VE-QOL-17 frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol17.txt" -Pattern '^VE-QOL-17 .*passed$')) {
    throw 'VE-QOL-17 verification incomplete'
}
foreach ($n in 92..95) {
    if ((Get-Item "$evidence/smoke-qol18-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing VE-QOL-18 frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol18.txt" -Pattern '^VE-QOL-18 .*passed$')) {
    throw 'VE-QOL-18 verification incomplete'
}
foreach ($n in 96..99) {
    if ((Get-Item "$evidence/smoke-qol19-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing VE-QOL-19 frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol19.txt" -Pattern '^VE-QOL-19 .*passed$')) {
    throw 'VE-QOL-19 verification incomplete'
}
foreach ($n in 100..104) {
    if ((Get-Item "$evidence/smoke-qol14-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing VE-QOL-14 frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol14.txt" -Pattern '^VE-QOL-14 .*passed$')) {
    throw 'VE-QOL-14 verification incomplete'
}
foreach ($n in 24..26) {
    if ((Get-Item "$evidence/smoke-ui02-$n.bmp").Length -lt 1024) { throw "Missing grouped editor frame $n" }
}
if (!(Select-String -Quiet -SimpleMatch -Path "$evidence/smoke-ui02.txt" -Pattern 'Layout preferences round trip: 1')) {
    throw 'Editor layout did not persist'
}
foreach ($n in 17..23) {
    $feature = if ($n -le 20) { 'ui03' } else { 'ui04' }
    if ((Get-Item "$evidence/smoke-$feature-$n.bmp").Length -lt 1024) { throw "Missing $feature frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-ui03.txt" -Pattern '^18 matches=1[1-9]|^18 matches=[2-9][0-9]|^18 matches=[0-9]{3,}') -or
    !(Select-String -Quiet -Path "$evidence/smoke-ui03.txt" -Pattern '^19 matches=[1-9][0-9]* query=character')) {
    throw 'Component catalog or search did not render'
}
if (!(Select-String -Quiet -SimpleMatch -Path "$evidence/smoke-ui04.txt" -Pattern 'Inspector custom.character')) {
    throw 'Character Behaviour was not visible after keyboard attachment'
}
foreach ($n in 27..33) {
    $feature = if ($n -lt 30) { 'ui05' } else { 'ui06' }
    if ((Get-Item "$evidence/smoke-$feature-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing $feature frame $n" }
}
if (!(Select-String -Quiet -SimpleMatch -Path "$evidence/smoke-ui05.txt" -Pattern 'redo and reload passed') -or
    !(Select-String -Quiet -SimpleMatch -Path "$evidence/smoke-ui06.txt" -Pattern '33 preview=1 game=1')) {
    throw 'Primitive or camera verification incomplete'
}
foreach ($n in 34..37) {
    if ((Get-Item "$evidence/smoke-ui07-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing example frame $n" }
}
if (!(Select-String -Quiet -SimpleMatch -Path "$evidence/smoke-ui07.txt" -Pattern 'edited copy and pristine reopen passed')) {
    throw 'Example Scenes did not round-trip'
}
foreach ($n in 38..42) {
    if ((Get-Item "$evidence/smoke-qol09-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing history frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol09.txt" -Pattern '^VE-QOL-09 .*passed$')) {
    throw 'VE-QOL-09 verification incomplete'
}
foreach ($n in 43..48) {
    if ((Get-Item "$evidence/smoke-qol01-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing gizmo frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol01.txt" -Pattern '^VE-QOL-01 .*passed$')) {
    throw 'VE-QOL-01 verification incomplete'
}
foreach ($n in 49..52) {
    if ((Get-Item "$evidence/smoke-qol02-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing snap frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol02.txt" -Pattern '^VE-QOL-02 .*passed$')) {
    throw 'VE-QOL-02 verification incomplete'
}
foreach ($n in 53..59) {
    if ((Get-Item "$evidence/smoke-qol04-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing navigation frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol04.txt" -Pattern '^VE-QOL-04 .*passed$')) {
    throw 'VE-QOL-04 verification incomplete'
}
foreach ($n in 60..64) {
    if ((Get-Item "$evidence/smoke-qol11-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing shortcut frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol11.txt" -Pattern '^VE-QOL-11 .*passed$')) {
    throw 'VE-QOL-11 verification incomplete'
}
foreach ($n in 69..75) {
    if ((Get-Item "$evidence/smoke-qol12-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing palette frame $n" }
}
foreach ($n in 65..68) {
    if ((Get-Item "$evidence/smoke-qol10-$n.bmp" -ErrorAction Stop).Length -lt 1024) { throw "Missing recovery frame $n" }
}
if (!(Select-String -Quiet -Path "$evidence/smoke-qol10.txt" -Pattern '^VE-QOL-10 .*passed$') -or
    !(Select-String -Quiet -Path "$evidence/smoke-interruption.txt" -SimpleMatch -Pattern 'Writer exit 81')) {
    throw 'VE-QOL-10 verification incomplete'
}
$exe = Get-Item 'bin/Release-*/Coldwatch/Coldwatch.exe'
$bytes = [IO.File]::ReadAllBytes($exe.FullName)
$offset = [BitConverter]::ToInt32($bytes,0x3c)
if ([BitConverter]::ToUInt16($bytes,$offset+4) -ne 0x8664) { throw 'Expected an x64 game executable' }
New-Item -ItemType Directory "$root/Coldwatch",$game | Out-Null
Copy-Item $exe.FullName "$root/Coldwatch/"
Get-ChildItem "$($exe.Directory.FullName)/*.dll" | Copy-Item -Destination "$root/Coldwatch/"
$pack = "$root/Coldwatch/Coldwatch.pak"
python tests/test_pack_coldwatch.py
if ($LASTEXITCODE -ne 0) { throw 'Coldwatch pack preflight tests failed' }
python scripts/pack_coldwatch.py --root $root --manifest "$root/Coldwatch/assets.json" $pack
if ($LASTEXITCODE -ne 0) { throw 'Coldwatch asset packing failed' }
foreach ($item in 'Coldwatch','*.txt','Launch-Coldwatch.cmd') {
    Copy-Item "$root/$item" $game -Recurse
}
Copy-Item 'docs/COLDWATCH.md' $game
Copy-Item "$root/VanaheimEngine/Resources/Fonts/Roboto/LICENSE.txt" "$game/Roboto-LICENSE.txt"
Copy-Item "$root/VanaheimEngine/Resources/ThirdParty-cgltf.txt" $game
Copy-Item 'Libs/IMGUI/LICENSE.txt' "$game/ImGui-LICENSE.txt"
Copy-Item 'Libs/yaml_cpp/LICENSE' "$game/yaml-cpp-LICENSE.txt"
if ((Test-Path "$game/Game") -or (Test-Path "$game/VanaheimEngine")) { throw 'Unexpected loose assets' }
Copy-Item $game $test -Recurse
$dir = Join-Path $test 'Coldwatch'
if (Get-ChildItem $test -Filter Vanir.exe -Recurse) { throw 'Unexpected editor in runtime package' }
$env:VANAHEIM_SMOKE = '1'
function Confirm-RejectedPack([string]$reason) {
    $probe = Start-Process -FilePath "$dir/Coldwatch.exe" -WorkingDirectory $env:RUNNER_TEMP -PassThru
    if (!$probe.WaitForExit(30000)) {
        Stop-Process -Id $probe.Id -Force
        throw "Timed out checking $reason"
    }
    if ($probe.ExitCode -ne 5 -or !(Select-String -Quiet -SimpleMatch -Pattern $reason -Path "$dir/smoke-errors.txt")) {
        throw "Missing or incorrect rejection: $reason"
    }
    Add-Content "$evidence/smoke-pack-rejections.txt" (Get-Content "$dir/smoke-errors.txt")
    Remove-Item "$dir/smoke-errors.txt"
}
try {
    # Only alter the disposable test copy. Both staged distributions stay pristine.
    $testPack = "$dir/Coldwatch.pak"
    Remove-Item $testPack
    Confirm-RejectedPack 'Cannot open Coldwatch.pak'
    $bad = [IO.File]::ReadAllBytes($pack)
    $bad[-1] = $bad[-1] -bxor 1
    [IO.File]::WriteAllBytes($testPack, $bad)
    Confirm-RejectedPack 'Damaged packed asset'
    Copy-Item $pack $testPack -Force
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
    if ($rows.Count -ne 35 -or ($rows | Where-Object { $_.mode -ne 'play' -or [int]$_.draws -lt 1 })) {
        throw 'Invalid standalone frame profile'
    }
    $mix = @(Import-Csv "$dir/smoke-stereo.txt")
    if ($mix.Count -ne 7) { throw 'Missing stereo gain samples' }
    foreach ($n in 17..23) {
        if ([int]$mix[$n-17].frame -ne $n -or
            (Get-Item "$dir/smoke-v093-stereo-$n.bmp" -ErrorAction Stop).Length -lt 1024) {
            throw "Missing stereo turn frame $n"
        }
    }
    $route = @(Import-Csv "$dir/smoke-route.txt")
    if ($route.Count -ne 12 -or [int]$route[0].secured -ne 0 -or [int]$route[-1].secured -ne 1 -or
        $route[0].target -eq $route[-1].target) { throw 'Expected a route change after pickup' }
    foreach ($n in 24..35) {
        if ([int]$route[$n-24].frame -ne $n -or
            (Get-Item "$dir/smoke-v094-route-$n.bmp" -ErrorAction Stop).Length -lt 1024) {
            throw "Missing route frame $n"
        }
    }
    foreach ($n in 2..7) {
        if ((Get-Item "$dir/smoke-v097-runtime-0$n.bmp").Length -lt 1024) { throw "Missing runtime frame $n" }
    }
    foreach ($n in '08','09','10') {
        if ((Get-Item "$dir/smoke-v098-pack-$n.bmp").Length -lt 1024) { throw "Missing pack frame $n" }
    }
    $baseline = $rows[10]
    $optimized = $rows[11]
    $skipped = [int]$optimized.shadow_culled
    if ([int]$baseline.frame -ne 11 -or [int]$optimized.frame -ne 12 -or
        [int]$baseline.shadow_culled -ne 0 -or $skipped -lt 1 -or [int]$optimized.shadow_draws -lt 1 -or
        ([int]$baseline.shadow_draws - [int]$optimized.shadow_draws) -ne $skipped -or
        ([int]$baseline.draws - [int]$optimized.draws) -ne $skipped -or
        [long]$optimized.indices -ge [long]$baseline.indices) {
        throw 'Shadow submissions did not decrease as expected'
    }
    $before = (Get-FileHash "$dir/smoke-v099-reference.bmp" -Algorithm SHA256).Hash
    $after = (Get-FileHash "$dir/smoke-v099-optimized.bmp" -Algorithm SHA256).Hash
    if ($before -ne $after) { throw 'Shadow optimization changed the resolved game frame' }
    foreach ($n in 12..16) {
        if ((Get-Item "$dir/smoke-v099-shadows-$n.bmp").Length -lt 1024) { throw "Missing shadow frame $n" }
    }
    @(
        "Signal 07 | x64 DX11 WARP | same simulation tick, frames 11 and 12"
        "shadow draws $($baseline.shadow_draws) -> $($optimized.shadow_draws) | skipped $skipped"
        "total draws $($baseline.draws) -> $($optimized.draws) | indices $($baseline.indices) -> $($optimized.indices)"
        "identicalFrameSHA256=$after"
    ) | Set-Content "$dir/smoke-shadow-comparison.txt"
    Get-Content "$dir/smoke-shadow-comparison.txt"
    Get-Content "$dir/smoke-pack.txt"
    Copy-Item "$dir/smoke-play.bmp" "$evidence/smoke-standalone-scene.bmp"
} finally {
    if ($proc -and !$proc.HasExited) { Stop-Process -Id $proc.Id -Force }
    Remove-Item Env:VANAHEIM_SMOKE -ErrorAction SilentlyContinue
    Get-ChildItem "$dir/smoke-v*.bmp","$dir/smoke-*.txt" | Copy-Item -Destination $evidence
}
