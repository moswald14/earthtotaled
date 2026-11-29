param([Parameter(Mandatory)][string]$GameRoot,[Parameter(Mandatory)][string]$QaRoot,[string]$LegacySlot)
$ErrorActionPreference='Stop'
$exe=Join-Path ([IO.Path]::GetFullPath($GameRoot)) 'EARTHtotaled/Binaries/Win64/EARTHtotaled-Win64-Shipping.exe'
$root=[IO.Path]::GetFullPath($QaRoot)
$profile=Join-Path $root 'survivor'
if(Test-Path -LiteralPath $profile){throw 'Choose a fresh test folder for the first outing.'}
function Test-Outing([string]$route,[string]$profile,[switch]$Audio) {
    [IO.Directory]::CreateDirectory((Join-Path $profile 'Saved')) | Out-Null
    $arguments=@(('-ETWakeTest='+$route),('-UserDir="'+$profile+'"'),'-unattended')
    if($Audio){$arguments+='-RenderOffscreen','-windowed','-ResX=1280','-ResY=800','-ForceRes','-AudioMixer'}
    else {$arguments+='-nullrhi','-nosound'}
    $start=Get-Date
    $game=Start-Process -FilePath $exe -ArgumentList $arguments -WindowStyle Hidden -PassThru
    if(!$game.WaitForExit(180000)){$game.Kill();throw "Timed out on $route"}
    $report=Get-Item -LiteralPath (Join-Path $profile 'Saved/first-outing.txt')
    if($report.LastWriteTime -lt $start){throw "Missing fresh $route results"}
    Copy-Item -LiteralPath $report.FullName -Destination (Join-Path $root ($route+'.txt'))
    $result=Get-Content -LiteralPath $report.FullName
    $result
    if($game.ExitCode -ne 0 -or $result[-1] -ne 'TOTAL 0 failures'){throw "Failed $route"}
}
Test-Outing 'outing-first' $profile -Audio
foreach($image in 'first-field-upgrade.png','shelter-free-roam.png'){
    if((Get-Item -LiteralPath (Join-Path $profile ('Saved/'+$image))).Length -lt 2048){throw "Missing $image"}
}
Test-Outing 'outing-loaded' $profile
Test-Outing 'outing-handling' (Join-Path $root 'aim-and-reload') -Audio
foreach($image in 'sighting-warden.png','drifter-reload.png'){
    if((Get-Item -LiteralPath (Join-Path $root ('aim-and-reload/Saved/'+$image))).Length -lt 2048){throw "Missing $image"}
}
if($LegacySlot){
    $legacy=Join-Path $root 'legacy'
    $slots=Join-Path $legacy 'Saved/SaveGames'
    [IO.Directory]::CreateDirectory($slots)|Out-Null
    Copy-Item -LiteralPath $LegacySlot -Destination (Join-Path $slots 'EARTHtotaled-Unreal-01.sav')
    Test-Outing 'outing-legacy' $legacy
}
