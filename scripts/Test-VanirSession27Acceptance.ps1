# Guided local verification for the exact Session 27 x64 Vanir editor kit.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Package,
    [switch]$Launch,
    [string]$Report,
    [switch]$Rehearsal
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if ($Rehearsal -and (!$Report -or $Launch)) {
    throw 'Rehearsal requires a new report path and cannot launch the editor.'
}
if ($Report -and ([IO.Path]::GetExtension($Report) -ne '.json' -or
                  (Test-Path -LiteralPath $Report))) {
    throw 'Choose a new local .json report path; existing files are not changed.'
}

$source = '5b1c5c3160413afd713b73bb3e181783493ef44e'
$workflow = '878f34bb2dc6e08db6b776b09f295a4d074ec89c'
$digest = '1ffcf21b2bab8696743d1ec9bf1049408c9e4f2803a125bdbd0e90baf2a5bb45'
$artifact = 17560073271
$run = 51090922334
$work = $null
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

function Assert-PackageText($Zip, [string]$Entry, [string]$Value) {
    $record = $Zip.GetEntry($Entry)
    if (!$record -or $record.Length -gt 256) { throw 'Embedded package identity is missing or invalid.' }
    $reader = [IO.StreamReader]::new($record.Open())
    try {
        if ($reader.ReadToEnd().Trim() -cne $Value) { throw 'Embedded package identity mismatch.' }
    } finally { $reader.Dispose() }
}

# Hash, inspect, and extract the same open stream, not a path reopened after verification.
$file = [IO.File]::Open((Get-Item -LiteralPath $Package).FullName, 'Open', 'Read', 'Read')
try {
    $sha256 = [Security.Cryptography.SHA256]::Create()
    try { $actualDigest = [BitConverter]::ToString($sha256.ComputeHash($file)).Replace('-', '').ToLowerInvariant() }
    finally { $sha256.Dispose() }
    if ($actualDigest -cne $digest) {
        throw 'Not the original Session 27 x64 inner ZIP. Unwrap the GitHub download once and select the untouched inner ZIP.'
    }
    $file.Position = 0
    $zip = [IO.Compression.ZipArchive]::new($file, [IO.Compression.ZipArchiveMode]::Read, $true)
    try {
        Assert-PackageText $zip 'BUILD-COMMIT.txt' $source
        Assert-PackageText $zip 'BUILD-WORKFLOW-COMMIT.txt' $workflow
        Assert-PackageText $zip 'BUILD-ARCH.txt' 'x64'
        $launcher = $zip.GetEntry('Launch-Vanir.cmd')
        $exe = $zip.GetEntry('Vanir/Vanir.exe')
        if (!$launcher -or !$exe -or $exe.Length -lt 128 -or $exe.Length -gt 64MB) {
            throw 'The verified portable editor entry point is not present.'
        }
        $contents = [IO.MemoryStream]::new()
        try {
            $inputExe = $exe.Open()
            try { $inputExe.CopyTo($contents) } finally { $inputExe.Dispose() }
            $binary = [IO.BinaryReader]::new($contents)
            try {
                $contents.Position = 0
                if ($binary.ReadUInt16() -ne 0x5a4d) { throw 'The editor is not a PE executable.' }
                $contents.Position = 0x3c
                $offset = $binary.ReadInt32()
                if ($offset -lt 64 -or $offset -gt ($contents.Length - 6)) { throw 'Invalid PE offset.' }
                $contents.Position = $offset
                if ($binary.ReadUInt32() -ne 0x4550 -or $binary.ReadUInt16() -ne 0x8664) {
                    throw 'The package is not the expected x64 editor.'
                }
            } finally { $binary.Dispose() }
        } finally { $contents.Dispose() }
        if ($Launch) {
            if (![Environment]::Is64BitOperatingSystem -or [Environment]::OSVersion.Platform -ne 'Win32NT') {
                throw 'Launching this package requires x64-capable Windows.'
            }
            $work = Join-Path ([IO.Path]::GetTempPath()) ('Vanir-S27-' + [guid]::NewGuid().ToString('N'))
            [IO.Compression.ZipFileExtensions]::ExtractToDirectory($zip, $work)
        }
    } finally { $zip.Dispose() }
} finally { $file.Dispose() }
Write-Host "Verified exact Session 27 x64 editor ZIP (artifact $artifact; source $source)."

if ($Launch) {
    $start = [Diagnostics.ProcessStartInfo]::new('cmd.exe', '/d /c Launch-Vanir.cmd')
    $start.WorkingDirectory = $work
    $start.UseShellExecute = $false
    $start.EnvironmentVariables.Remove('VANAHEIM_SMOKE')
    $process = [Diagnostics.Process]::Start($start)
    try {
        if (!$process.WaitForExit(15000) -or $process.ExitCode -ne 0) { throw 'The portable launcher did not complete successfully.' }
    } finally { $process.Dispose() }
    Write-Host "Editor launched in disposable folder: $work"
    Write-Host 'Use only new disposable scenes and close the editor after checking them. The launcher request does not verify the editor window.'
}

$tasks = [ordered]@{
    inspectorHelp = 'Select a harmless scene object. Open offline Component Help in Inspector and confirm a component overview and example appear.'
    empty = 'Open the Empty starter; verify it opens a blank independent tab.'
    firstPerson = 'Open the First-person starter; briefly Play, move, then Stop.'
    thirdPerson = 'Open the Third-person starter; briefly Play and check the visible avatar and following camera.'
    lighting = 'Open Lighting Showcase; use Save As inside the disposable folder, then close and reopen that copy.'
    changelog = 'Open the offline Development changelog; distinguish Test, Review and Planned entries.'
}
if (!$Report) {
    if ($Launch) { foreach ($task in $tasks.Values) { Write-Host ('  ' + $task) } }
    Write-Host 'No report written. Select -Report with a new local .json path to record observations.'
    return
}

function Read-Status([string]$Prompt, [string[]]$Allowed) {
    do {
        $answer = (Read-Host ($Prompt + ' [' + ($Allowed -join '/') + '; blank=unrun]')).Trim().ToLowerInvariant()
        if (!$answer) { $answer = 'unrun' }
    } until ($answer -in $Allowed)
    return $answer
}

$observations = [ordered]@{}
if ($Rehearsal) {
    $fixture = @('pass','fail','unrun','pass','unrun','fail')
    $i = 0
    foreach ($key in $tasks.Keys) { $observations[$key] = $fixture[$i]; $i++ }
    $renderer = 'unrun'
    $origin = 'synthetic-rehearsal'
} else {
    Write-Host 'Enter only what you personally observed. Leave anything untested blank.'
    foreach ($key in $tasks.Keys) { $observations[$key] = Read-Status $tasks[$key] @('pass','fail','unrun') }
    $renderer = Read-Status 'What adapter class did you separately observe? Use unrun if unsure.' @('hardware','software','unrun')
    $origin = 'operator-reported'
}
$record = [ordered]@{
    schemaVersion = 1
    session = 27
    candidate = [ordered]@{ sourceCommit = $source; workflowCommit = $workflow; run = $run; artifact = $artifact; architecture = 'x64'; innerZipSha256 = $digest }
    automated = [ordered]@{ exactPackageIdentity = 'matched'; priorExtractedSmoke = 'passed-in-windows-ci'; priorRenderer = 'software-warp' }
    observations = [ordered]@{ origin = $origin; editor = $observations; rendererClassReported = $renderer; rendererIdentityVerifiedHere = $false }
    releaseApproval = 'not-issued-by-this-tool'
}
$json = ($record | ConvertTo-Json -Depth 6) + [Environment]::NewLine
$output = [IO.File]::Open($Report, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
try {
    $bytes = [Text.UTF8Encoding]::new($false).GetBytes($json)
    $output.Write($bytes, 0, $bytes.Length)
} finally { $output.Dispose() }
Write-Host 'Local status-only JSON report saved; nothing uploaded and no release approval issued.'
