param([Parameter(Mandatory)][string]$GameRoot,[Parameter(Mandatory)][string]$QaRoot,[string]$LegacySlot,[string]$MarchSlot,[string]$PreviousSlot,[switch]$RealClock,
    [ValidateSet('rail-mobilize','rail-liberate','rail-homecoming','rail-legacy','rail-v122','rail-guard','rail-street','rail-deaths','rail-clock','rail-industry','rail-industry-return','rail-escort','rail-cast','rail-v123')][string[]]$Stages)
$ErrorActionPreference='Stop'
$exe=Join-Path ([IO.Path]::GetFullPath($GameRoot)) 'EARTHtotaled/Binaries/Win64/EARTHtotaled-Win64-Shipping.exe'
$root=[IO.Path]::GetFullPath($QaRoot)
if(Test-Path -LiteralPath $root){throw 'Use a fresh campaign test directory.'}
$phases=@('rail-mobilize','rail-liberate','rail-homecoming','rail-legacy','rail-v122','rail-guard','rail-street','rail-deaths','rail-industry','rail-industry-return','rail-escort','rail-cast','rail-v123')
if($RealClock){$phases+='rail-clock'}
if($Stages){$phases=$Stages}
foreach($phase in $phases){
    if($phase -eq 'rail-legacy' -and !$LegacySlot){continue}
    if($phase -eq 'rail-v122' -and !$MarchSlot){continue}
    if($phase -eq 'rail-v123' -and !$PreviousSlot){continue}
    $profileName=switch($phase){'rail-legacy'{'legacy'} 'rail-v122'{'old-column'} 'rail-v123'{'previous-watch'} 'rail-guard'{'slot-guard'} 'rail-street'{'street'} 'rail-deaths'{'death-poses'} 'rail-clock'{'half-hour'} 'rail-industry'{'industry'} 'rail-industry-return'{'industry'} 'rail-escort'{'road'} 'rail-cast'{'portraits'} default{'survivor'}}
    $profile=Join-Path $root $profileName
    $saved=Join-Path $profile 'Saved'
    [IO.Directory]::CreateDirectory((Join-Path $saved 'SaveGames')) | Out-Null
    if($phase -eq 'rail-legacy'){Copy-Item -LiteralPath $LegacySlot -Destination (Join-Path $saved 'SaveGames/EARTHtotaled-Unreal-01.sav')}
    if($phase -eq 'rail-v122'){Copy-Item -LiteralPath $MarchSlot -Destination (Join-Path $saved 'SaveGames/EARTHtotaled-Unreal-01.sav')}
    if($phase -eq 'rail-v123'){
        Copy-Item -LiteralPath $PreviousSlot -Destination (Join-Path $saved 'SaveGames/EARTHtotaled-Unreal-01.sav')
        Copy-Item -LiteralPath $PreviousSlot -Destination (Join-Path $saved 'previous-watch.sav')
    }
    $options=@(('-ETWakeTest='+$phase),('-UserDir="'+$profile+'"'),'-ETTestWorldSeed=84371','-unattended')
    $shots=switch($phase){
        'rail-mobilize'{'living-column.png'}
        'rail-deaths'{'supertech-detachment.png'}
        'rail-liberate'{'rail-command.png';'rail-victory.png'}
        'rail-homecoming'{'apex-liberated.png'}
        'rail-street'{'rail-street.png'}
        'rail-industry'{'cinder-city-works.png'}
        'rail-cast'{'shelter-volunteers.png'}
        'rail-escort'{'roadside-call.png'}
    }
    if($shots){$options+='-RenderOffscreen','-windowed','-ResX=1440','-ResY=900','-ForceRes','-AudioMixer'}
    else{$options+='-nullrhi','-nosound'}
    if($phase -eq 'rail-clock'){$options+='-ExecCmds="t.MaxFPS 15"'}
    $time=Get-Date
    $process=Start-Process -FilePath $exe -ArgumentList $options -PassThru -WindowStyle Hidden
    $limit=if($phase -eq 'rail-clock'){2220000}elseif($shots){240000}else{150000}
    if(!$process.WaitForExit($limit)){$process.Kill();throw "Timed out in $phase"}
    $report=Get-Item -LiteralPath (Join-Path $saved 'rail-command.txt')
    if($report.LastWriteTime -lt $time){throw "No new report for $phase"}
    $lines=Get-Content -LiteralPath $report.FullName
    Copy-Item -LiteralPath $report.FullName -Destination (Join-Path $root ($phase+'.txt'))
    $lines
    if($process.ExitCode -or $lines[-1] -ne 'TOTAL 0 failures'){throw "Failed $phase"}
    foreach($name in $shots){
        if((Get-Item -LiteralPath (Join-Path $saved $name)).Length -lt 2048){throw "Missing $name"}
    }
}
