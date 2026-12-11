param(
    [Parameter(Mandatory)][string]$GameExecutable,
    [Parameter(Mandatory)][string]$Profile,
    [ValidateSet('Features','Walk','Track','Boundaries')][string]$Mode='Features',
    [ValidateRange(8,65)][int]$Minutes=12
)
$ErrorActionPreference='Stop'
$exe=(Resolve-Path -LiteralPath $GameExecutable).Path
$dir=[IO.Path]::GetFullPath($Profile)
if(Test-Path -LiteralPath $dir){throw 'Choose an unused disposable profile.'}
$saved=Join-Path $dir 'Saved'
[IO.Directory]::CreateDirectory($saved)|Out-Null
$flags=@(('-UserDir="'+$dir+'"'),'-unattended','-windowed','-ForceRes','-ResX=1280','-ResY=720','-RenderOffscreen','-nosplash')
if($Mode -eq 'Walk'){
    [IO.File]::WriteAllText((Join-Path $saved 'normal-run.fixture'),'Use ordinary gameplay actions')
    $flags+=@('-ETLivingRun',("-ETLivingMinutes="+$Minutes));$report='normal-run.txt';$timeout=($Minutes+5)*60000
}else{
    $case=if($Mode -eq 'Track'){'track'}else{'features'}
    $flags+=@(('-ETWakeTest=infested-'+$case),'-ETTestWorldSeed=771122')
    if($Mode -eq 'Boundaries'){$flags+='-ETFaultDepthCheck'}
    $report=switch($Mode){'Track'{'track-walk.txt'} 'Boundaries'{'fault-boundaries.txt'} default{'infested-checks.txt'}}
    $timeout=300000
}
$game=Start-Process -FilePath $exe -ArgumentList $flags -PassThru -WindowStyle Hidden
if(!$game.WaitForExit($timeout)){$game.Kill();throw "Private native test timed out in $dir"}
$path=Join-Path $saved $report
if(!(Test-Path -LiteralPath $path)){throw "Game exit $($game.ExitCode) without a report in $dir"}
$lines=Get-Content -LiteralPath $path
$lines
if($game.ExitCode -ne 0 -or !($lines -match 'COMPLETE PASS')){throw "Check failed in $dir"}
