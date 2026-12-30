# HEM Unleashed. GPL-3.0-or-later. FOR THROW-AWAY TEST MACHINES ONLY: puts two free virtual cables on this computer.
# One is the cable the equalizer uses, the other stands in for real speakers. Both come from their maker's own site, unchanged.
# Virtual cables by VB-Audio, www.vb-cable.com. They are donationware, all participations are welcome.
param([switch]$OnlyOurs, [int]$Wait = 0)
$ErrorActionPreference = 'Stop'
$t = Join-Path $env:RUNNER_TEMP 'cables'; New-Item -ItemType Directory -Force $t | Out-Null
function Fetch($url, $sha, $dir) {
  $zip = "$t\$dir.zip"; Invoke-WebRequest $url -OutFile $zip
  if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne $sha) { throw "$dir is not the file that was checked" }
  Expand-Archive $zip "$t\$dir" -Force
}
Fetch 'https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack45.zip' 'b950e39f01af1d04ea623c8f6d8eb9b6ea5c477c637295fabf20631c85116bfb' 'cable'
if (-not $OnlyOurs) { Fetch 'https://download.vb-audio.com/Download_CABLE/HiFiCableAsioBridgeSetup_v1007.zip' '3ecf204bfd8579d36bb918f9856eb1eaddd49c75146f5e8a8f59dcb8375ae89a' 'hifi' }
# Nobody is here to answer Windows' "do you trust this maker" question, so answer it beforehand.
$store = New-Object Security.Cryptography.X509Certificates.X509Store 'TrustedPublisher', 'LocalMachine'; $store.Open('ReadWrite')
Get-ChildItem $t -Recurse -Include *.exe, *.sys, *.cat | ForEach-Object { $s = Get-AuthenticodeSignature $_; "$($_.Name): $($s.Status), $($s.SignerCertificate.Subject)"; if ($s.SignerCertificate) { $store.Add($s.SignerCertificate) } }
$store.Close()
# One of the measurements uses the cable's exit, which Windows counts as a microphone. The app itself does not need this.
foreach ($r in 'HKLM:', 'HKCU:') { foreach ($k in '', '\NonPackaged') { $p = "$r\SOFTWARE\Microsoft\Windows\CurrentVersion\CapabilityAccessManager\ConsentStore\microphone$k"; New-Item $p -Force | Out-Null; Set-ItemProperty $p Value Allow } }
Set-Service audiosrv -StartupType Automatic; Start-Service audiosrv
$setups = @("$t\cable\VBCABLE_Setup_x64.exe"); if (-not $OnlyOurs) { $setups += "$t\hifi\HiFiCableAsioBridgeSetup.exe" }
foreach ($e in $setups) {
  $p = Start-Process $e -ArgumentList '-i', '-h' -PassThru -WorkingDirectory (Split-Path $e)
  if (-not $p.WaitForExit(90000)) { "$e is still busy after 90 s"; $p.Kill() } else { "$e ended with $($p.ExitCode)" }
}
# The cable's own setting for how much sound it holds back, in samples. 0 leaves it as its maker set it (7168). Read when the driver starts, so start it again.
if ($Wait) {
  Set-ItemProperty 'HKLM:\SOFTWARE\VB-Audio\Cable' VBAudioCableWDM_Latency $Wait
  Stop-Service audiosrv -Force
  Get-PnpDevice -Class MEDIA | Where-Object FriendlyName -eq 'VB-Audio Virtual Cable' | ForEach-Object { pnputil /restart-device $_.InstanceId }
}
Restart-Service audiosrv -Force -ErrorAction SilentlyContinue; Start-Service audiosrv; Start-Sleep 3
Get-CimInstance Win32_SoundDevice | Format-Table Name, Status -AutoSize | Out-String
Get-PnpDevice -Class AudioEndpoint -ErrorAction SilentlyContinue | Format-Table FriendlyName, Status -AutoSize | Out-String
Get-ItemProperty 'HKLM:\SOFTWARE\VB-Audio\Cable' -ErrorAction SilentlyContinue | Select-Object VBAudio* | Format-List | Out-String
$g = Get-CimInstance -Namespace root\Microsoft\Windows\DeviceGuard -ClassName Win32_DeviceGuard -ErrorAction SilentlyContinue
(Get-CimInstance Win32_OperatingSystem).Caption + ' ' + [Environment]::OSVersion.Version
"Memory Integrity running: $($g.SecurityServicesRunning -contains 2)   Secure Boot: $(try { Confirm-SecureBootUEFI } catch { 'unknown' })"
