$ErrorActionPreference = 'Stop'
$outputPath = Join-Path $PSScriptRoot 'inspect-ics.txt'
$sharing = New-Object -ComObject HNetCfg.HNetShare
$rows = foreach ($connection in @($sharing.EnumEveryConnection())) {
    $properties = $sharing.NetConnectionProps($connection)
    $configuration = $sharing.INetSharingConfigurationForINetConnection($connection)
    [pscustomobject]@{
        Name = $properties.Name
        Device = $properties.DeviceName
        SharingEnabled = [bool]$configuration.SharingEnabled
        SharingType = if ($configuration.SharingEnabled) {
            if ($configuration.SharingConnectionType -eq 0) { 'Public' } else { 'Private' }
        } else {
            ''
        }
    }
}
$rows | Sort-Object Name | Format-Table -AutoSize | Out-String -Width 240 | Set-Content -LiteralPath $outputPath
