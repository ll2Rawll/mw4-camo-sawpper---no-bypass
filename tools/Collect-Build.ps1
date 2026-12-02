[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$ExecutablePath,
    [Parameter(Mandatory=$true)][ValidateSet('Steam', 'XboxPC')][string]$Launcher,
    [string]$SteamBuildId,
    [string]$OutputPath = './mw4-build.json'
)

$ErrorActionPreference = 'Stop'
$exe = Get-Item -LiteralPath $ExecutablePath
if ($exe.PSIsContainer -or $exe.Extension -ine '.exe') {
    throw 'ExecutablePath must identify the game executable, not a folder or launcher.'
}
# Only read the named file. No process access, game modifications, or uploads.
$hash = Get-FileHash -LiteralPath $exe.FullName -Algorithm SHA256
$report = [ordered]@{
    schemaVersion = 1
    launcher = $Launcher
    fileName = $exe.Name
    fileVersion = $exe.VersionInfo.FileVersion
    productVersion = $exe.VersionInfo.ProductVersion
    productName = $exe.VersionInfo.ProductName
    sizeBytes = $exe.Length
    sha256 = $hash.Hash
    steamBuildId = $SteamBuildId
    collectedUtc = [DateTime]::UtcNow.ToString('o')
}
$report | ConvertTo-Json | Set-Content -LiteralPath $OutputPath -Encoding UTF8
Write-Host "Saved build identity to $OutputPath"
Write-Host 'This report identifies the file. It does not contain function addresses or validate a port.'
