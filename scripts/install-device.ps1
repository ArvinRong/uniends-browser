#requires -Version 7.0
[CmdletBinding(SupportsShouldProcess, ConfirmImpact='High')]
param(
    [Parameter(Mandatory)][ipaddress] $Device,
    [Parameter(Mandatory)][string] $Bar,
    [Parameter(Mandatory)][ValidatePattern('^[a-fA-F0-9]{64}$')][string] $Sha256
)
$ErrorActionPreference = 'Stop'
$path = (Resolve-Path -LiteralPath $Bar).Path
if ((Get-FileHash -Algorithm SHA256 -LiteralPath $path).Hash -ne $Sha256) {
    throw 'BAR checksum mismatch. Check the build and the expected digest.'
}
# Multiple SDK or Java installs can match. Use the first executable on PATH.
$bin = Split-Path (Get-Command blackberry-deploy.bat -CommandType Application -TotalCount 1).Source
$jar = (Resolve-Path -LiteralPath (Join-Path $bin '../lib/BarDeploy.jar')).Path
$java = (Get-Command java.exe -CommandType Application -TotalCount 1).Source
if ($WhatIfPreference) {
    & $java -version
    if ($LASTEXITCODE -ne 0) { throw 'Java failed the local startup check.' }
    [void]$PSCmdlet.ShouldProcess($Device.ToString(), "Install and launch $path")
    return
}
function Invoke-DeviceTool([string[]] $Operation) {
    # Match the BB10 SDK wrapper. ArgumentList keeps shell metacharacters literal.
    $info = [Diagnostics.ProcessStartInfo]::new()
    $info.FileName = $java
    $info.UseShellExecute = $false
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    foreach ($arg in (@('-Djava.awt.headless=true','-Xmx512M','-jar',$jar) + $Operation + @('-device',$Device.ToString(),'-password'))) {
        $info.ArgumentList.Add($arg)
    }
    $info.ArgumentList.Add([Net.NetworkCredential]::new('', $secret).Password)
    try { $proc = [Diagnostics.Process]::Start($info) }
    finally { $info.ArgumentList.Clear() }
    try {
        $output = $proc.StandardOutput.ReadToEndAsync()
        $errors = $proc.StandardError.ReadToEndAsync()
        $proc.WaitForExit()
        $data = $output.Result + $errors.Result
        if ($proc.ExitCode -ne 0) {
            throw 'Deployment tool failed. Check the device address, development mode, credentials and signing requirements.'
        }
        return $data -split '[\r\n]+'
    } finally { $proc.Dispose() }
}
$secret = Read-Host 'Device development password' -AsSecureString
try {
    if (!$secret.Length) { throw 'Empty password' }
    $model = @(Invoke-DeviceTool @('-listDeviceInfo') | Where-Object { $_ -match '^model(name|number)::[\w -]+$' })
    if (!$model.Count) { throw 'Device model unavailable' }
    if ($PSCmdlet.ShouldProcess("$Device ($($model -join ', '))", "Install and launch $path")) {
        if ((Get-FileHash -LiteralPath $path).Hash -ne $Sha256) { throw 'Package changed' }
        $result = @(Invoke-DeviceTool @('-installApp','-launchApp','-package',$path))
        if ($result -notcontains 'result::success') { throw 'Installation was not confirmed by the device' }
        $result | Where-Object { $_ -match '^result::(success|[0-9]+)$' }
        if (!($result -match '^result::[1-9][0-9]*$')) { Write-Warning 'Launch not confirmed. Open the app manually.' }
    }
} finally { $secret.Dispose() }
