# Lets the port running in WSL2 (mirrored networking) receive its LAN traffic: UDP 3373 (lobby) and
# 4848 (match). Run in PowerShell as administrator. Remove the rule again with:
#   Remove-NetFirewallHyperVRule -Name 'Renegade-Port-LAN'
$ErrorActionPreference = 'Stop'
$name = 'Renegade-Port-LAN'
if (Get-NetFirewallHyperVRule -Name $name -ErrorAction SilentlyContinue) {
    Remove-NetFirewallHyperVRule -Name $name
}
# {40E0AC32-46A5-438A-A0B2-2B479E8F2E90} is the Hyper-V firewall's ID for WSL
New-NetFirewallHyperVRule -Name $name -DisplayName 'Renegade port in WSL (LAN, UDP 3373 and 4848)' `
    -Direction Inbound -VMCreatorId '{40E0AC32-46A5-438A-A0B2-2B479E8F2E90}' `
    -Protocol UDP -LocalPorts 3373,4848 -Action Allow | Out-Null
Get-NetFirewallHyperVRule -Name $name | Format-List Name,DisplayName,Direction,Protocol,LocalPorts,Action
