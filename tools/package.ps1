[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$output = Join-Path $root 'dist'
$files = [ordered]@{
    'PartyExpanded.asi' = 'build\PartyExpanded.asi'
    'PartyExpandedLauncher.exe' = 'build\PartyExpandedLauncher.exe'
    'README.md' = 'README.md'
    'licenses/MinHook.txt' = 'third_party\minhook\LICENSE.txt'
}
if (-not (Test-Path -LiteralPath (Join-Path $root $files['PartyExpanded.asi']) -PathType Leaf) -or
    -not (Test-Path -LiteralPath (Join-Path $root $files['PartyExpandedLauncher.exe']) -PathType Leaf)) {
    throw 'Run build.cmd before packaging.'
}
$suffix = '-plugin'
$loader = Join-Path $root 'third_party\ual\version.dll'
if (Test-Path -LiteralPath $loader -PathType Leaf) {
    if ((Get-FileHash -LiteralPath $loader).Hash -ne '500EF6A6FAAC49B79FFD116045720452ADC8A40E4EE641A25E7CD1B4D1F07269') {
        throw 'Expected the Ultimate ASI Loader v10.1.3 x64 release'
    }
    $files['version.dll'] = 'third_party\ual\version.dll'
    $files['licenses/Ultimate-ASI-Loader.txt'] = 'third_party\ual\LICENSE.txt'
    $suffix = ''
}
if (Test-Path -LiteralPath (Join-Path $root 'assets\PartyExpanded-Haru.wav') -PathType Leaf) {
    $files['PartyExpanded-Haru.wav'] = 'assets\PartyExpanded-Haru.wav'
}
if (Test-Path -LiteralPath (Join-Path $root 'assets\Haru_Urara_Umamusume.png') -PathType Leaf) {
    $files['PartyExpanded-Haru.png'] = 'assets\Haru_Urara_Umamusume.png'
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
New-Item -ItemType Directory -Force -Path $output | Out-Null
$archive = Join-Path $output "VampirePartyCoopExpanded-1.1.2$suffix.zip"
$stream = [IO.File]::Open($archive, [IO.FileMode]::Create)
try {
    $zip = [IO.Compression.ZipArchive]::new($stream, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($item in $files.GetEnumerator()) {
            $source = Join-Path $root $item.Value
            [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $source, $item.Key) | Out-Null
        }
    } finally { $zip.Dispose() }
} finally { $stream.Dispose() }
$zip = [IO.Compression.ZipFile]::OpenRead($archive)
try {
    if ($zip.Entries.Count -ne $files.Count) { throw 'Unexpected release contents' }
    foreach ($entry in $zip.Entries) {
        $source = Join-Path $root $files[$entry.FullName]
        $inputStream = $entry.Open()
        try {
            $digest = (Get-FileHash -InputStream $inputStream -Algorithm SHA256).Hash
            if ($digest -ne (Get-FileHash -LiteralPath $source).Hash) { throw "Bad copy of $source" }
            Write-Output "Verified $($entry.FullName) $digest"
        } finally { $inputStream.Dispose() }
    }
} finally { $zip.Dispose() }
Get-FileHash -LiteralPath $archive
