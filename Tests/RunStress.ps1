param([int[]]$Counts=@(1,5,10,20))
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$e=(Resolve-Path "$root/Saved/ShippingChecks/Windows/UnrealStylizedTools/Binaries/Win64/UnrealStylizedTools-Win64-Shipping.exe").Path
$run=Join-Path $root ("Saved/Stress-"+(Get-Date -Format yyyyMMdd-HHmmss-fff))
Write-Output $run
foreach($n in $Counts){
 if($n -notin 1,5,10,20){throw 'Use 1, 5, 10 or 20'}
 $u=Join-Path $run "$n"
 $p=Start-Process -WindowStyle Hidden -FilePath $e -PassThru -ArgumentList ("-VRLStress=$n "+'-d3d12 -unattended -RenderOffscreen -NoSound -nosplash -windowed -ResX=1920 -ResY=1080 -NoVSync -UserDir="'+$u+'"')
 if(!$p.WaitForExit(600000)){throw "Timeout in $u"}
 $ev=Get-Content "$u/Saved/VRLValidation/events.txt"
 Write-Output "$n characters $($ev[-1])"
 if($p.ExitCode -or $ev[-1] -ne 'DONE'){throw "Invalid run in $u"}
}
& python "$PSScriptRoot/profile_stress.py" $run
if($LASTEXITCODE){throw 'Failed to validate stress results'}
