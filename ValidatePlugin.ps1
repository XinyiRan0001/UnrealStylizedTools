# Launch only in a new, content-only project. Keep logs for review.
param(
    [Parameter(Mandatory=$true)][string]$Package,
    [string]$Engine="$HOME\Epic Games\UE_5.9\Engine",
    [string]$Output=(Join-Path $env:TEMP ("VRL-" + [guid]::NewGuid().ToString('N').Substring(0,10))),
    [switch]$TemplateCharacters
)
$ErrorActionPreference='Stop'
$Package=(Resolve-Path -LiteralPath $Package).Path
$editor=Join-Path $Engine 'Binaries/Win64/UnrealEditor-Cmd.exe'
foreach($f in @($editor,"$Package/VRLStylized.uplugin","$Package/Binaries/Win64/UnrealEditor-VRLStylizedEditor.dll","$Package/Binaries/Win64/UnrealEditor-VRLStylizedRuntime.dll")){
    if(!(Test-Path -LiteralPath $f -PathType Leaf)){throw "Missing $f"}
}
if(Test-Path -LiteralPath $Output){throw 'Choose a new output directory.'}
$root=(New-Item -ItemType Directory -Path $Output).FullName
Write-Host "Standalone host: $root"
New-Item -ItemType Directory -Path "$root/Plugins","$root/Config","$root/Content" | Out-Null
$project="$root/Blank.uproject"
'{"FileVersion":3,"EngineAssociation":"5.9","Plugins":[{"Name":"VRLStylized","Enabled":true}]}' | Set-Content -LiteralPath $project -Encoding ascii
Copy-Item -LiteralPath $Package -Destination "$root/Plugins/VRLStylized" -Recurse
foreach($stage in @('Create','Reopen','Automation')){
    $log="$root/$stage.txt"
    $options=@('-NoCompile','-NoLoadStartupPackages','-unattended','-nosplash','-RenderOffscreen','-NoSound','-nop4','-stdout','-FullStdOutLogOutput',"-log=$stage.log")
    if($stage -eq 'Automation'){
        $options+=@('/Game/StandaloneCheck','-ExecCmds=Automation RunTests VRL.Editor.','-TestExit=Automation Test Queue Empty')
        if($TemplateCharacters){$options+='-VRLTemplateTest'}
    }else{
        $options+=@("-ExecutePythonScript=$PSScriptRoot/Tests/standalone.py",'-VRLNavigationTest')
        if($stage -eq 'Create'){$options+='-VRLBodyTest'}else{$options+='-VRLReopen'}
    }
    & $editor $project @options *> $log
    if($LASTEXITCODE -ne 0 -or (Select-String -Path $log -Pattern 'LogPython: Error:|Failed to compile Material .*VRL|Fatal error:|VRL navigation and favorites FAIL|Test Completed.*Result=\{Fail')){throw "$stage failed. See $log"}
    if($stage -eq 'Automation'){
        $results=Select-String -Path $log -Pattern 'Test Completed.*Result=\{Success\}.*Path=\{VRL.Editor\.'
        if(@($results).Count -lt 10){throw "Incomplete automation. See $log"}
        if($TemplateCharacters -and @(Select-String -Path $log -Pattern 'VRLTemplate SKM_.*converted=[1-9]').Count -lt 2){throw "Missing character results. See $log"}
    }else{
        foreach($mark in @('VRLPortable PASS','VRLPortable panel PASS','VRL navigation and favorites PASS','LogPython: Standalone .*PASS')){
            if(!(Select-String -Path $log -Pattern $mark -Quiet)){throw "Missing $mark in $log"}
        }
    }
    Write-Host "$stage passed"
}
