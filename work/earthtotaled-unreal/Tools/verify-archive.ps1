param(
    [Parameter(Mandatory)][string]$GameExecutable,
    [Parameter(Mandatory)][string]$Profile,
    [Parameter(Mandatory)][ValidateSet('tour','files')][string]$Scenario,
    [Parameter(Mandatory)][string]$LegacySave,
    [string]$NamedSave,
    [string]$EditorProject,
    [int]$Width=1280,
    [int]$Height=720,
    [switch]$Offscreen
)
$ErrorActionPreference='Stop'
$exe=(Resolve-Path -LiteralPath $GameExecutable).Path
$profileRoot=[IO.Path]::GetFullPath($Profile)
if(Test-Path -LiteralPath $profileRoot){throw 'Choose a new, disposable profile directory.'}
$seed=(Resolve-Path -LiteralPath $LegacySave).Path
if($Scenario -eq 'files'){$second=(Resolve-Path -LiteralPath $NamedSave).Path}
$fixture=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "../Tests/archive-$Scenario.txt")).Path
$saved=Join-Path $profileRoot 'Saved'
$slots=Join-Path $saved 'SaveGames'
[IO.Directory]::CreateDirectory($slots) | Out-Null
$first=Join-Path $slots 'EARTHtotaled-Unreal-01.sav'
Copy-Item -LiteralPath $seed -Destination $first
$before=(Get-FileHash -LiteralPath $first).Hash
if($Scenario -eq 'files'){
    Copy-Item -LiteralPath $second -Destination (Join-Path $slots 'EARTHtotaled-Unreal-02.sav')
    $bad=Join-Path $slots 'EARTHtotaled-Unreal-09.sav'
    [IO.File]::WriteAllBytes($bad,[Text.Encoding]::ASCII.GetBytes('unreadable test fixture'))
    $badHash=(Get-FileHash -LiteralPath $bad).Hash
}
Copy-Item -LiteralPath $fixture -Destination (Join-Path $saved 'archive.fixture')
$flags=@('-ETArchiveTrial',('-UserDir="'+$profileRoot+'"'),'-windowed','-ForceRes',"-ResX=$Width","-ResY=$Height",'-unattended','-nosplash','-NoScreenMessages')
if($Offscreen){$flags+='-RenderOffscreen'}
if($EditorProject){$flags=@(('"'+(Resolve-Path -LiteralPath $EditorProject).Path+'"'),'-game','-Multiprocess','-NoLiveCoding')+$flags}
$process=Start-Process -FilePath $exe -ArgumentList $flags -WindowStyle Hidden -PassThru
if(!$process.WaitForExit(720000)){
    $process.Kill()
    throw "The archive test timed out in $profileRoot"
}
$report=Join-Path $saved 'archive-results.txt'
if(!(Test-Path -LiteralPath $report)){throw "No archive report produced, process exit $($process.ExitCode)"}
$lines=Get-Content -LiteralPath $report
if($process.ExitCode -ne 0 -or $lines[-1] -ne 'PASS end of script'){throw $lines[-1]}
if((Get-FileHash -LiteralPath $first).Hash -ne $before){throw 'Viewing the legacy survivor changed its save bytes.'}
if($Scenario -eq 'files'){
    $backup=Get-ChildItem -LiteralPath $slots -Filter 'EARTHtotaled-Unreal-09-removed-*.sav'
    if(@($backup).Count -ne 1 -or (Get-FileHash -LiteralPath $backup.FullName).Hash -ne $badHash){throw 'Recovery did not preserve the unreadable fixture.'}
    if(Test-Path -LiteralPath $bad){throw 'Returning to the title recreated a removed slot.'}
    $previous=Join-Path $slots 'EARTHtotaled-Unreal-02-previous.sav'
    if(!(Test-Path -LiteralPath $previous)){throw 'Occupied-slot backup missing after replacement.'}
}
"$Scenario passed $($lines.Count) native steps. Legacy survivor unchanged. Results in $saved"
