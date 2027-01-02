param([switch]$DX11,[switch]$Speech)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$exe=Get-Item "$root/Saved/ShippingChecks/Windows/UnrealStylizedTools/Binaries/Win64/UnrealStylizedTools-Win64-Shipping.exe"
$api=if($DX11){'d3d11'}else{'d3d12'}
$mode=if($Speech){'Speech'}else{'Main'}
$dir="$root/Saved/Run-$mode-$api-$(Get-Date -Format yyyyMMdd-HHmmss-fff)"
$options="-RenderOffscreen -unattended -nosplash -windowed -ResX=800 -ResY=600 -NoSound -NoVSync -$api -UserDir=`"$dir`""
if($Speech){$options="-VRLSpeech "+$options.Replace('-NoVSync','-VSync')}
Write-Host "Testing $dir"
$p=Start-Process -WindowStyle Hidden -FilePath $exe.FullName -PassThru -ArgumentList $options
if(!$p.WaitForExit(300000)){
    $p.Kill()
    throw "Test process exceeded five minutes. See $dir"
}
if($p.ExitCode){throw "Shipping exited with $($p.ExitCode)"}
$check=if($Speech){'compare_speech.py'}else{'compare_shipping.py'}
& python "$PSScriptRoot/$check" "$dir/Saved/VRLValidation"
if($LASTEXITCODE){throw "Validation failed in $dir"}
