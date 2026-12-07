#requires -Version 7.0
#requires -Modules Microsoft.PowerShell.Security

param(
    [string]$RobotIP,
    [switch]$Configure,
    [switch]$SetupOnly
)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$runtime = Join-Path $root 'work'
$settingsPath = Join-Path $runtime 'trax-remote-settings.json'
$agentConfig = Join-Path $runtime 'trax-ngrok.yml'
$ngrok = Join-Path $runtime 'ngrok-agent/ngrok.exe'
if (!(Test-Path -LiteralPath $ngrok)) { $ngrok = (Get-Command ngrok.exe).Source }
$node = (Get-Command node.exe).Source
$gatewayEntry = Join-Path $PSScriptRoot 'gateway.mjs'

function Start-PrivateProcess([string]$Executable, [string[]]$Arguments, [hashtable]$Settings) {
    $info = [System.Diagnostics.ProcessStartInfo]::new($Executable)
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    foreach ($item in $Arguments) { $info.ArgumentList.Add($item) }
    [void]$info.Environment.Remove('TRAX_GATEWAY_PASSWORD')
    [void]$info.Environment.Remove('NGROK_AUTHTOKEN')
    foreach ($key in $Settings.Keys) { $info.Environment[$key] = $Settings[$key] }
    [System.Diagnostics.Process]::Start($info)
}

function ConvertTo-PlainText([securestring]$Value) {
    $pointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($Value)
    try { [Runtime.InteropServices.Marshal]::PtrToStringBSTR($pointer) }
    finally { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($pointer) }
}

New-Item -ItemType Directory -Path $runtime -Force | Out-Null
if ($Configure -or !(Test-Path -LiteralPath $settingsPath)) {
    Write-Host 'TRAX remote setup' -ForegroundColor Cyan
    Write-Host 'Use your assigned HTTPS address and authtoken from the ngrok dashboard.'
    $siteOrigin = (Read-Host 'Assigned HTTPS address').Trim().TrimEnd('/')
    $siteUri = $siteOrigin -as [uri]
    if ($null -eq $siteUri -or !$siteUri.IsAbsoluteUri -or $siteUri.Scheme -ne 'https' -or
        $siteUri.Authority -notmatch '\.(ngrok-free\.(app|dev)|ngrok\.app|ngrok\.io)$' -or
        $siteOrigin -ne $siteUri.GetLeftPart([UriPartial]::Authority)) {
        throw 'Enter the HTTPS address shown for your ngrok domain, with no path.'
    }
    $authtoken = Read-Host 'ngrok authtoken' -AsSecureString
    if ($authtoken.Length -eq 0) { throw 'An ngrok authtoken is required.' }
    $sitePassword = Read-Host 'Choose a TRAX site password (at least 14 characters)' -AsSecureString
    if ($sitePassword.Length -lt 14) { throw 'Use a TRAX site password of at least 14 characters.' }
    if (!$RobotIP) { $RobotIP = (Read-Host 'TRAX local IPv4 address').Trim() }
    [pscustomobject]@{
        SiteOrigin = $siteOrigin
        RobotIP = $RobotIP
        Token = ConvertFrom-SecureString $authtoken
        Password = ConvertFrom-SecureString $sitePassword
    } | ConvertTo-Json | Set-Content -LiteralPath $settingsPath -Encoding UTF8
}
if ($SetupOnly) {
    Write-Host 'TRAX remote settings saved for this Windows account.' -ForegroundColor Green
    return
}

$settings = Get-Content -LiteralPath $settingsPath -Raw | ConvertFrom-Json
if (!$RobotIP) { $RobotIP = $settings.RobotIP }
$address = $null
if (![ipaddress]::TryParse($RobotIP, [ref]$address) -or $address.AddressFamily -ne 'InterNetwork' -or
    $address.ToString() -ne $RobotIP -or $RobotIP -notmatch '^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.)') {
    throw 'Enter the private IPv4 address for TRAX.'
}
$probe = $null
try { $probe = Invoke-RestMethod -Uri "http://$RobotIP/api/status" -TimeoutSec 5 -NoProxy }
catch { Write-Host "TRAX is currently unreachable at $RobotIP. Its site can start while the robot reconnects." }
if ($null -ne $probe -and ($probe.ip -ne $RobotIP -or $probe.version -lt 82 -or !$probe.carPoseLink)) {
    throw 'The selected address must be TRAX running the camera and Car connection update.'
}
if ($settings.RobotIP -ne $RobotIP) {
    $settings.RobotIP = $RobotIP
    $settings | ConvertTo-Json | Set-Content -LiteralPath $settingsPath -Encoding UTF8
}

@'
version: "3"
agent:
  web_addr: false
'@ | Set-Content -LiteralPath $agentConfig -Encoding UTF8

$port = 3080
$origin = [uri]$settings.SiteOrigin
$gateway = $tunnel = $null
try {
    $gateway = Start-PrivateProcess $node @($gatewayEntry) @{
        TRAX_SITE_ORIGIN = $settings.SiteOrigin
        TRAX_ROBOT_IP = $RobotIP
        TRAX_GATEWAY_PORT = "$port"
        TRAX_GATEWAY_PASSWORD = ConvertTo-PlainText (ConvertTo-SecureString $settings.Password)
    }
    $ready = $false
    for ($i = 0; $i -lt 12; $i++) {
        if ($gateway.HasExited) { throw 'The TRAX gateway did not start.' }
        try {
            $local = Invoke-WebRequest -Uri "http://127.0.0.1:$port/api/status" -Headers @{ Host = $origin.Host } -TimeoutSec 2 -SkipHttpErrorCheck -NoProxy
            if ($local.StatusCode -eq 401) { $ready = $true; break }
        } catch { Start-Sleep -Milliseconds 250 }
    }
    if (!$ready) { throw 'The local login protection could not be verified.' }
    $tunnel = Start-PrivateProcess $ngrok @('http', "http://127.0.0.1:$port", "--url=$($settings.SiteOrigin)",
        '--config', $agentConfig, '--inspect=false', '--log=stdout', '--log-level=warn') @{
        NGROK_AUTHTOKEN = ConvertTo-PlainText (ConvertTo-SecureString $settings.Token)
    }
    $published = $false
    for ($i = 0; $i -lt 12; $i++) {
        if ($tunnel.HasExited) { throw 'ngrok could not start the HTTPS endpoint.' }
        try {
            $public = Invoke-WebRequest -Uri "$($settings.SiteOrigin)/api/status" -Headers @{ 'ngrok-skip-browser-warning' = 'trax-setup'; Accept = 'application/json' } -TimeoutSec 4 -SkipHttpErrorCheck
            if ($public.StatusCode -eq 401 -and $public.Content -match 'Sign in to TRAX') { $published = $true; break }
        } catch { }
        Start-Sleep -Milliseconds 650
    }
    if (!$published) { throw 'The HTTPS endpoint did not pass the login protection check.' }
    Write-Host "TRAX is online at $($settings.SiteOrigin)" -ForegroundColor Green
    Write-Host 'Keep this window open while you use the remote controller. Ctrl+C stops it.'
    while (!$gateway.HasExited -and !$tunnel.HasExited) { Start-Sleep -Seconds 2 }
} finally {
    foreach ($process in @($tunnel, $gateway)) {
        if ($null -ne $process -and !$process.HasExited) { $process.Kill() }
    }
}
