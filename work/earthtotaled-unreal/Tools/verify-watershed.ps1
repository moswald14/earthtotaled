param(
    [Parameter(Mandatory)][string]$GameExecutable,
    [Parameter(Mandatory)][string]$Profile,
    [int]$WorldSeed=771122,[double]$Latitude=46.77,[double]$Longitude=-92.10,
    [ValidateSet('field','math','legacy')][string]$Route='field',
    [string]$LegacySave
)
$ErrorActionPreference='Stop'
$exe=(Resolve-Path -LiteralPath $GameExecutable).Path
$testRoot=[IO.Path]::GetFullPath($Profile)
if(Test-Path -LiteralPath $testRoot){throw 'Use a new, disposable test profile.'}
[IO.Directory]::CreateDirectory($testRoot) | Out-Null
if($Route -eq 'legacy'){
    $source=(Resolve-Path -LiteralPath $LegacySave).Path
    $slotDirectory=Join-Path $testRoot 'Saved/SaveGames'
    [IO.Directory]::CreateDirectory($slotDirectory) | Out-Null
    Copy-Item -LiteralPath $source -Destination (Join-Path $slotDirectory 'EARTHtotaled-Unreal-01.sav')
}
$invariant=[Globalization.CultureInfo]::InvariantCulture
$options=@(('-UserDir="'+$testRoot+'"'),('-ETWakeTest=watershed-'+$Route),('-ETTestWorldSeed='+$WorldSeed),
    ('-ETTestLatitude='+$Latitude.ToString($invariant)),('-ETTestLongitude='+$Longitude.ToString($invariant)),
    '-ETWatershedTrace','-windowed','-ForceRes','-ResX=1280','-ResY=720','-nosplash','-NoScreenMessages','-RenderOffscreen')
$job=Start-Process -FilePath $exe -ArgumentList $options -WindowStyle Hidden -PassThru
if(!$job.WaitForExit(540000)){$job.Kill();throw 'The isolated watershed playtest timed out.'}
$report=Join-Path $testRoot 'Saved/watershed-trial.txt'
if(!(Test-Path -LiteralPath $report)){throw "The game exited without a report ($($job.ExitCode))."}
$lines=Get-Content -LiteralPath $report
$lines
if($job.ExitCode -ne 0 -or $lines[-1] -ne 'COMPLETE PASS'){throw "Playtest failed in $testRoot"}
