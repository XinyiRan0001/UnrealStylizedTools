$ErrorActionPreference='Stop'
$e=(Resolve-Path "$PSScriptRoot/../Saved/ShippingChecks/Windows/UnrealStylizedTools/Binaries/Win64/UnrealStylizedTools-Win64-Shipping.exe").Path
$u=Join-Path (Split-Path $PSScriptRoot -Parent) ("Saved/Quality-"+(Get-Date -Format yyyyMMdd-HHmmss-fff))
$p=Start-Process -WindowStyle Hidden -FilePath $e -PassThru -ArgumentList ('-VRLQualityTest -d3d12 -unattended -RenderOffscreen -NoSound -nosplash -windowed -ResX=800 -ResY=600 -NoVSync -UserDir="'+$u+'"')
if(!$p.WaitForExit(300000)){throw "Quality timeout in $u"}
$lines=Get-Content "$u/Saved/VRLValidation/events.txt"
$checks=@($lines | Where-Object {$_ -match '^quality='})
$checks
if($p.ExitCode -or $checks.Count -ne 5 -or $lines[-1] -ne 'DONE'){throw "Quality test failed in $u"}
