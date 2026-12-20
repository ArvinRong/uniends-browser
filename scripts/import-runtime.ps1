# Extract only the seven shared runtime assets from a verified reference BAR.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Bar, [switch]$SupportOnly)
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$directory = Join-Path $repo 'out/runtime'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Bar).Path)
$staging = Join-Path $repo ('out/import-' + [guid]::NewGuid().ToString('N'))
try {
    New-Item -ItemType Directory -Path $staging | Out-Null
    foreach ($line in Get-Content -LiteralPath "$repo/packaging/runtime.sha256") {
        $checksum, $asset = $line -split '  ', 2
        $name = Split-Path $asset -Leaf
        if ($SupportOnly -and $name -notin 'libp11-kit.so.0','p11-kit-trust-qnx.so','test-ca.pem') { continue }
        $entry = $archive.GetEntry($asset)
        if (!$entry) { throw "Missing asset $asset" }
        $file = Join-Path $staging $name
        [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $file)
        if ((Get-FileHash -LiteralPath $file).Hash -ne $checksum) { throw "Unexpected asset $asset" }
    }
    New-Item -ItemType Directory -Force -Path $directory | Out-Null
    Get-ChildItem -LiteralPath $staging -File | Copy-Item -Destination $directory -Force
} finally {
    $archive.Dispose()
    if (Test-Path -LiteralPath $staging) {
        Get-ChildItem -LiteralPath $staging -File | Remove-Item
        Remove-Item -LiteralPath $staging
    }
}
