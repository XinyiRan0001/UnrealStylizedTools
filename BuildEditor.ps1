param([string]$Engine="$HOME\Epic Games\UE_5.9\Engine")
$ErrorActionPreference='Stop'
$plugin="$PSScriptRoot\Plugins\VRLStylized\VRLStylized.uplugin"
$build="$Engine\Build\BatchFiles\Build.bat"
if(!(Test-Path $build)){throw "Pass -Engine with your UE 5.9 Engine directory."}
$original=[IO.File]::ReadAllText($plugin)
$descriptor=$original | ConvertFrom-Json
$ok=$false
try {
    if(!$descriptor.Modules){
        $descriptor | Add-Member NoteProperty Modules @([ordered]@{Name="VRLStylizedEditor";Type="Editor";LoadingPhase="PostEngineInit"})
        [IO.File]::WriteAllText($plugin,($descriptor | ConvertTo-Json -Depth 8))
    }
    & $build UnrealEditor Win64 Development "-Project=$PSScriptRoot\UnrealStylizedTools.uproject" -WaitMutex -NoHotReloadFromIDE
    if($LASTEXITCODE -ne 0 -or !(Test-Path "$PSScriptRoot\Plugins\VRLStylized\Binaries\Win64\UnrealEditor-VRLStylizedEditor.dll")){
        throw "Slate build failed. Check UnrealBuildTool output."
    }
    $ok=$true
} finally {
    if(!$ok){[IO.File]::WriteAllText($plugin,$original)}
}
