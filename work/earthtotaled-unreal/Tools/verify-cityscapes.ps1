param(
    [Parameter(Mandatory)][string]$GameRoot,
    [Parameter(Mandatory)][string]$QaRoot,
    [string]$Visit='tour'
)
$ErrorActionPreference='Stop'
$exe=(Resolve-Path (Join-Path $GameRoot 'EARTHtotaled/Binaries/Win64/EARTHtotaled-Win64-Shipping.exe')).Path
$profile=[IO.Path]::GetFullPath($QaRoot)
$saved=Join-Path $profile 'Saved'
if(Test-Path -LiteralPath (Join-Path $saved 'SaveGames')) {throw 'Choose an unused city tour test profile.'}
[IO.Directory]::CreateDirectory($saved) | Out-Null
$routes=if($Visit -eq 'tour') {@('tour','return')} else {@($Visit)}
foreach($route in $routes) {
    $name="cityscape-$route"
    $flags=@("-ETWakeTest=$name",('-UserDir="'+$profile+'"'),'-unattended','-nosound','-RenderOffscreen','-windowed','-ForceRes','-ResX=1600','-ResY=900')
    $game=Start-Process -FilePath $exe -ArgumentList $flags -WindowStyle Hidden -PassThru
    if(!$game.WaitForExit(840000)) {$game.Kill();throw "The $name test exceeded fourteen minutes."}
    $report=Join-Path $saved "$name.txt"
    if(!(Test-Path -LiteralPath $report)){throw "Missing report for $name (exit $($game.ExitCode))."}
    $lines=@(Get-Content -LiteralPath $report)
    $lines
    if($game.ExitCode -ne 0 -or $lines[-1] -ne 'TOTAL 0 failures'){throw "$name failed."}
}
