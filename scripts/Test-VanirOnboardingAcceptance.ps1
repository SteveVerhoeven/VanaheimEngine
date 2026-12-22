# Run from the repository root with Windows PowerShell 5.1+ or PowerShell 7.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Package,
    [ValidateSet('x64','x86')][string]$ExpectedArchitecture,
    [ValidateSet('20','23')][string]$ExpectedSession,
    [switch]$VerifyOnly
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if ($env:OS -ne 'Windows_NT') { throw 'This Vanir package requires Windows.' }
$packages = @{
    '8FCABE1533C8E846095E0C5513AB105BAE7641DBC483D3D898D8A0C93FC86BA0' = @{ Arch='x64'; Machine=0x8664; Artifact=17547897970; Session=23; Commit='e6d2d36a38c28ed6dec0c2dad0005323f5dfddea'; Workflow=51061978052; WorkflowCommit='40e377d3a2f38c6d4af38eeb73b9cce372df73ec' }
    'FE6E907DC9E19D067111D5681BE3E6C8AE9CEDDDCC6FC2CBCEF7CA272822C705' = @{ Arch='x86'; Machine=0x014c; Artifact=17548588319; Session=23; Commit='e6d2d36a38c28ed6dec0c2dad0005323f5dfddea'; Workflow=51061978052; WorkflowCommit='40e377d3a2f38c6d4af38eeb73b9cce372df73ec' }
    '1242D7AD06DA01C3E688F837D2BC1C4B17E7E3679F83BE9CA6D672D3654DD446' = @{ Arch='x64'; Machine=0x8664; Artifact=17543832667; Session=20; Commit='5c443bf8d6e3920f216a089d7cca1e568bf01c85'; Workflow=51051209212; WorkflowCommit='5c443bf8d6e3920f216a089d7cca1e568bf01c85' }
    '30F595B32A031F52BCCB071ABE1AD44A35D3743503B973CA77375E870A859115' = @{ Arch='x86'; Machine=0x014c; Artifact=17544770405; Session=20; Commit='5c443bf8d6e3920f216a089d7cca1e568bf01c85'; Workflow=51051209212; WorkflowCommit='5c443bf8d6e3920f216a089d7cca1e568bf01c85' }
}
$zip = Get-Item -LiteralPath $Package
if ($zip.PSIsContainer -or $zip.Extension -ne '.zip') { throw 'Provide the original GitHub Actions artifact ZIP.' }
$digest = (Get-FileHash -LiteralPath $zip.FullName -Algorithm SHA256).Hash
if (!$packages.ContainsKey($digest)) { throw "ZIP SHA-256 does not match a pinned candidate package: $digest" }
$expected = $packages[$digest]
if ($ExpectedArchitecture -and $ExpectedArchitecture -cne $expected.Arch) { throw "Package architecture mismatch: expected $ExpectedArchitecture, got $($expected.Arch)." }
if ($ExpectedSession -and [int]$ExpectedSession -ne $expected.Session) { throw "Package session mismatch: expected $ExpectedSession, got $($expected.Session)." }
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead($zip.FullName)

function Get-Entry([string]$name) {
    $found = @($archive.Entries | Where-Object { $_.FullName.Replace('\','/') -ceq $name })
    if ($found.Count -ne 1 -or $found[0].Length -le 0) { throw "Package entry missing, empty, or duplicated: $name" }
    return $found[0]
}
function Get-Metadata([string]$name) {
    $entry = Get-Entry $name
    if ($entry.Length -gt 1024) { throw "Invalid package metadata length: $name" }
    $reader = [IO.StreamReader]::new($entry.Open())
    try { return $reader.ReadToEnd().Trim() } finally { $reader.Dispose() }
}
try {
    $commit = Get-Metadata 'BUILD-COMMIT.txt'
    $arch = Get-Metadata 'BUILD-ARCH.txt'
    if ($commit -cne $expected.Commit -or $arch -cne $expected.Arch) { throw 'Embedded build provenance did not match the pinned candidate.' }
    $null = Get-Entry 'Launch-Vanir.cmd'
    $exe = Get-Entry 'Vanir/Vanir.exe'
    $memory = [IO.MemoryStream]::new()
    $stream = $exe.Open()
    try { $stream.CopyTo($memory) } finally { $stream.Dispose() }
    $reader = [IO.BinaryReader]::new($memory)
    try {
        $memory.Position = 0
        if ($memory.Length -lt 64 -or $reader.ReadUInt16() -ne 0x5a4d) { throw 'Vanir.exe lacks a valid DOS header.' }
        $memory.Position = 0x3c
        $pe = $reader.ReadInt32()
        if ($pe -lt 64 -or $pe -gt ($memory.Length - 6)) { throw 'Vanir.exe PE header offset is invalid.' }
        $memory.Position = $pe
        if ($reader.ReadUInt32() -ne 0x4550) { throw 'Vanir.exe lacks its PE signature.' }
        $machine = $reader.ReadUInt16()
        if ($machine -ne $expected.Machine) { throw "Vanir.exe machine type does not match $arch." }
    } finally { $reader.Dispose() }
} finally { $archive.Dispose() }

Write-Host "Verified Session $($expected.Session) $arch ZIP: candidate $commit, artifact $($expected.Artifact), PE machine $machine."
if ($VerifyOnly) { return }
if ($arch -eq 'x64' -and ![Environment]::Is64BitOperatingSystem) { throw 'This Windows installation needs the x86 artifact.' }

$work = Join-Path ([IO.Path]::GetTempPath()) ('Vanir-S' + $expected.Session + '-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $work
$report = Join-Path $work 'onboarding-acceptance.json'
$checks = [ordered]@{
  inspectorHelp = @{ Status='pending'; Detail='Inspector > Component help (offline): expand a selectable component and read its overview and example.'; Notes='' }
  emptyScene = @{ Status='pending'; Detail='New from template > Empty scene: opens a blank independent tab.'; Notes='' }
  firstPerson = @{ Status='pending'; Detail='New from template > First-person course: open a new tab; Play, move, then Stop.'; Notes='' }
  thirdPerson = @{ Status='pending'; Detail='New from template > Third-person movement: Play and move; visible avatar and following camera.'; Notes='' }
  lighting = @{ Status='pending'; Detail='New from template > Lighting showcase: verify the lit view, Save As under the printed temp folder, close and reopen.'; Notes='' }
  changelog = @{ Status='pending'; Detail='Open the offline changelog and distinguish Test, Review and Planned entries without relying on network.'; Notes='' }
}
if ($expected.Session -eq 23) {
    $checks.screenshot = @{ Status='pending'; Detail='Play > Ctrl+Shift+F12: save a 640 x 360 BMP and verify unobstructed game image, no overlay, no overwrite.'; Notes='' }
    $checks.recording = @{ Status='pending'; Detail='Play third-person > Ctrl+Shift+F11: move the avatar, record and stop; play the silent moving AVI and check its matching CSV.'; Notes='' }
}
$result = [ordered]@{
  Candidate=$commit; Architecture=$arch; Artifact=$expected.Artifact; ArchiveSha256=$digest
  Session=$expected.Session; SourceWorkflow=$expected.Workflow; WorkflowCommit=$expected.WorkflowCommit; CreatedUtc=[DateTime]::UtcNow.ToString('o')
  Launch='not started'; Checks=$checks; Operator=''; SignedOff=$false
}
function Save-Report { $result | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath $report -Encoding UTF8 }
Save-Report
[IO.Compression.ZipFile]::ExtractToDirectory($zip.FullName, (Join-Path $work 'package'))
$editor = Join-Path $work 'package/Vanir'
Write-Host "Disposable workspace: $work"
Write-Host "Acceptance report: $report"
Write-Host 'Open and save only scenes within this folder. Close Vanir when you are ready to record results.'
foreach ($key in $checks.Keys) { Write-Host ('  ' + $checks[$key].Detail) }
$start = [Diagnostics.ProcessStartInfo]::new((Join-Path $editor 'Vanir.exe'))
$start.WorkingDirectory = $editor
$start.UseShellExecute = $false
foreach ($key in @('VANAHEIM_SMOKE','VANAHEIM_SMOKE_PLAY','VANAHEIM_CINEMATIC_PROBE','VANAHEIM_SESSION23_THIRD_PERSON')) { $start.EnvironmentVariables.Remove($key) }
try {
    $process = [Diagnostics.Process]::Start($start)
    $result.Launch = 'started'
    Save-Report
    $process.WaitForExit()
    $result.Launch = "exited $($process.ExitCode)"
} catch {
    $result.Launch = 'launch or process error: ' + $_.Exception.Message
    Save-Report
    throw
} finally {
    if ($null -ne (Get-Variable -Name process -ValueOnly -ErrorAction SilentlyContinue)) { $process.Dispose() }
}
Save-Report
foreach ($key in $checks.Keys) {
    $check = $checks[$key]
    do { $answer = (Read-Host ($check.Detail + ' [pass/fail/pending; blank=pending]')).Trim().ToLowerInvariant() }
    until ($answer -in @('','pass','fail','pending'))
    if ($answer) { $check.Status=$answer }
    if ($answer -in @('pass','fail')) { $check.Notes = Read-Host 'Optional observation or screenshot filename' }
    Save-Report
}
$result.Operator = (Read-Host 'Tester name or initials (blank leaves report unsigned)').Trim()
if ($result.Operator -and $result.Launch -eq 'exited 0' -and @($checks.Values | Where-Object { $_.Status -ne 'pass' }).Count -eq 0) {
    $result.SignedOff = ((Read-Host 'Type SIGN OFF to attest all listed observations yourself').Trim() -ceq 'SIGN OFF')
}
Save-Report
Write-Host "Recorded (signed off: $($result.SignedOff)): $report"
