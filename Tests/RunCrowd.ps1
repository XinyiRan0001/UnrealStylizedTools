param([int]$Runs=3)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$e=(Resolve-Path "$root/Saved/ShippingChecks/Windows/UnrealStylizedTools/Binaries/Win64/UnrealStylizedTools-Win64-Shipping.exe").Path
for($i=0;$i -lt $Runs;$i++){
 $u=Join-Path $root ("Saved/Crowd-"+(Get-Date -Format yyyyMMdd-HHmmss-fff))
 $p=Start-Process -WindowStyle Hidden -FilePath $e -PassThru -ArgumentList ('-VRLCrowd -d3d12 -unattended -RenderOffscreen -NoSound -nosplash -windowed -ResX=1920 -ResY=1080 -NoVSync -UserDir="'+$u+'"')
 if(!$p.WaitForExit(360000)){throw "Timeout in $u"}
 if($p.ExitCode){throw "Game failed in $u"}
 & python "$PSScriptRoot/profile_crowd.py" "$u/Saved/VRLValidation"
 if($LASTEXITCODE){throw "Incomplete benchmark $u"}
}
