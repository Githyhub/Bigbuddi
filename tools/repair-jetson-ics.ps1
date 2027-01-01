param(
    [string]$PublicConnection = 'Wi-Fi',
    [string]$PrivateConnection = 'Ethernet 5'
)

$ErrorActionPreference = 'Stop'
$logPath = Join-Path $PSScriptRoot 'repair-jetson-ics.log'
Start-Transcript -Path $logPath -Force | Out-Null
trap {
    Write-Error $_
    Stop-Transcript | Out-Null
    exit 1
}

$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
$principal = [Security.Principal.WindowsPrincipal]::new($identity)
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw 'This script must run as Administrator.'
}

$sharing = New-Object -ComObject HNetCfg.HNetShare
$connections = @($sharing.EnumEveryConnection())

function Find-Connection([string]$name) {
    foreach ($connection in $connections) {
        if ($sharing.NetConnectionProps($connection).Name -eq $name) {
            return $connection
        }
    }
    throw "Network connection '$name' was not found."
}

$public = Find-Connection $PublicConnection
$private = Find-Connection $PrivateConnection
$publicConfig = $sharing.INetSharingConfigurationForINetConnection($public)
$privateConfig = $sharing.INetSharingConfigurationForINetConnection($private)

# ICS supports one public and one private connection. Remove stale sharing
# assignments first; otherwise Windows can silently keep 192.168.137.1 on a
# previously shared adapter instead of the requested Jetson USB interface.
foreach ($connection in $connections) {
    $properties = $sharing.NetConnectionProps($connection)
    $configuration = $sharing.INetSharingConfigurationForINetConnection($connection)
    if ($configuration.SharingEnabled -and
        $properties.Name -ne $PublicConnection -and
        $properties.Name -ne $PrivateConnection) {
        $configuration.DisableSharing()
    }
}

if ($publicConfig.SharingEnabled) {
    $publicConfig.DisableSharing()
}
if ($privateConfig.SharingEnabled) {
    $privateConfig.DisableSharing()
}

Start-Sleep -Seconds 1
$publicConfig = $sharing.INetSharingConfigurationForINetConnection($public)
$privateConfig = $sharing.INetSharingConfigurationForINetConnection($private)
$publicConfig.EnableSharing(0)  # Public/uplink connection
$privateConfig.EnableSharing(1) # Private/Jetson connection

Write-Output "Internet Connection Sharing enabled: '$PublicConnection' -> '$PrivateConnection'."
Stop-Transcript | Out-Null
