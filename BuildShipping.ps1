param([string]$Engine="$HOME\Epic Games\UE_5.9\Engine",[switch]$Probe,[switch]$DX11,[switch]$Profile,[switch]$Speech,[switch]$Stress)
if($Profile -or $Stress){$Probe=$true}
$cookOptions=@()
if($Stress){$cookOptions+=("-AdditionalCookerOptions=-CookDir="+(Join-Path $PSScriptRoot "Content/Character/final-repaired/SkeletalMeshes"))}
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
$previous=$env:VRL_SHIPPING_PROBE
try {
    $project=Join-Path $PSScriptRoot 'UnrealStylizedTools.uproject'
    $name=if($Probe){'ShippingChecks'}else{'ShippingGame'}
    $out=Join-Path $PSScriptRoot "Saved/$name"
    $env:VRL_SHIPPING_PROBE=if($Probe){'1'}else{'0'}
    & "$PSScriptRoot/BuildEditor.ps1" -Engine $Engine
    # UBT can reuse the previous environment-dependent rules even with -gather.
    (Get-Item 'Source/UnrealStylizedTools/UnrealStylizedTools.Build.cs').LastWriteTime=Get-Date
    & "$Engine/Build/BatchFiles/Build.bat" UnrealStylizedTools Win64 Shipping "-Project=$project" -gather -NoUBTMakefiles -WaitMutex -NoHotReloadFromIDE
    if($LASTEXITCODE){throw 'Game build failed'}
    $defines='Intermediate/Build/Win64/x64/UnrealGame/Shipping/UnrealStylizedTools/Definitions.UnrealStylizedTools.h'
    if(!(Select-String -LiteralPath $defines -SimpleMatch "#define VRL_SHIPPING_PROBE $env:VRL_SHIPPING_PROBE" -Quiet)){throw 'Unexpected validation configuration'}
    $maps=if($Speech -and $Probe){'-map=/Game/NewMap+/Game/VRoidTest/Regression/ShippingFace'}else{'-map=/Game/NewMap'}
    & "$Engine/Build/BatchFiles/RunUAT.bat" BuildCookRun "-project=$project" -noP4 -unattended -platform=Win64 -clientconfig=Shipping -skipbuild -nocompileeditor -cook $maps @cookOptions -stage -pak -iostore -package -archive "-archivedirectory=$out" -utf8output
    if($LASTEXITCODE){throw 'Packaging failed'}
    $exe=Get-Item "$out/Windows/UnrealStylizedTools/Binaries/Win64/UnrealStylizedTools-Win64-Shipping.exe"
    if((Get-FileHash $exe.FullName).Hash -ne (Get-FileHash "Binaries/Win64/$($exe.Name)").Hash){throw 'Staged executable mismatch'}
    if($Stress){return}
    if($Probe){
        $user=Join-Path $PSScriptRoot ("Saved/Run-"+(Get-Date -Format yyyyMMdd-HHmmss))
        $rhi=if($DX11){'-d3d11'}else{'-d3d12'}
        $arguments='-RenderOffscreen -unattended -nosplash -windowed -ResX=800 -ResY=600 -NoSound -NoVSync '+$rhi+' -UserDir="'+$user+'"'
        if($Profile){$arguments='-VRLProfile '+$arguments.Replace('800 -ResY=600','1920 -ResY=1080')}
        $process=Start-Process -FilePath $exe.FullName -WindowStyle Hidden -PassThru -Wait -ArgumentList $arguments
        if($process.ExitCode){throw "Runtime exit $($process.ExitCode)"}
        if($Profile){
            & python Tests/profile_shipping.py "$user/Saved/VRLValidation"
            if($LASTEXITCODE){throw 'Incomplete profile'}
            Write-Output "$user/Saved/VRLValidation/profile.csv"
            return
        }
        & python Tests/compare_shipping.py "$user/Saved/VRLValidation"
        if($LASTEXITCODE){throw 'Incomplete captures or missing dependencies'}
        Write-Output "Compare images and changes.csv in $user/Saved/VRLValidation"
        if($Speech){& "$PSScriptRoot/Tests/RunShippingProbe.ps1" -Speech -DX11:$DX11}
    }
} finally {
    $env:VRL_SHIPPING_PROBE=$previous
    Pop-Location
}
