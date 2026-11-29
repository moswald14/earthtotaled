param(
    [Parameter(Mandatory)][string]$GameRoot,
    [Parameter(Mandatory)][string]$QaRoot,
    [string]$LegacySlot
)
$ErrorActionPreference='Stop'
$exe=(Resolve-Path -LiteralPath (Join-Path $GameRoot 'EARTHtotaled/Binaries/Win64/EARTHtotaled-Win64-Shipping.exe')).Path
$root=[IO.Path]::GetFullPath($QaRoot)
if(Test-Path -LiteralPath $root){throw 'Use a new folder for the test survivors.'}
function Run-Nature([string]$Route,[string]$Subfolder,[string]$ReportName){
    $profile=Join-Path $root $Subfolder
    $saved=Join-Path $profile 'Saved'
    [IO.Directory]::CreateDirectory($saved) | Out-Null
    $argsList=@(('-ETWakeTest='+$Route),('-UserDir="'+$profile+'"'),'-nullrhi','-nosound','-unattended')
    $start=Get-Date
    $run=Start-Process -FilePath $exe -ArgumentList $argsList -WindowStyle Hidden -PassThru
    if(!$run.WaitForExit(240000)){$run.Kill();throw "Timed out on $Route"}
    $report=Get-Item -LiteralPath (Join-Path $saved $ReportName)
    if($report.LastWriteTime -lt $start){throw "Missing fresh report for $Route"}
    $lines=@(Get-Content -LiteralPath $report.FullName)
    if($run.ExitCode -ne 0 -or ($lines -match '^FAIL') -or $lines[-1] -notmatch '^(TOTAL 0 failures|PASS First launch )'){
        $lines;throw "$Route failed with exit $($run.ExitCode)"
    }
    Copy-Item -LiteralPath $report.FullName -Destination (Join-Path $root ($Route+'.txt'))
    $lines
}
Run-Nature 'nature-newgames' 'menus' 'nature-new-games.txt'
Run-Nature 'nature' 'survivor' 'megawake-journey.txt'
Run-Nature 'nature-resume' 'survivor' 'megawake-journey.txt'
if($LegacySlot){
    $saves=Join-Path $root 'legacy/Saved/SaveGames'
    [IO.Directory]::CreateDirectory($saves) | Out-Null
    [IO.File]::Copy((Resolve-Path -LiteralPath $LegacySlot).Path,(Join-Path $saves 'EARTHtotaled-Unreal-01.sav'),$false)
    Run-Nature 'nature-legacy' 'legacy' 'megawake-journey.txt'
}
