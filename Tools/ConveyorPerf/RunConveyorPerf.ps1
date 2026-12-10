param([string]$Project, [string]$Editor, [string]$OutputRoot)
$ErrorActionPreference = 'Stop'

foreach ($run in '0000A','2000A','2000B','0000B') {
    $directory = Join-Path $OutputRoot $run
    if (Test-Path -LiteralPath $directory) { throw "Output already exists for $run" }
    New-Item -ItemType Directory -Force $directory | Out-Null
    $directory = (Resolve-Path -LiteralPath $directory).Path
    $map = '/Game/MechaSRPG/Maps/Test/L_Test_ConveyorPerf' + $run.Substring(0,4)
    $arguments = @(
        ('"{0}"' -f $Project), $map, '-game', '-windowed', '-ResX=1280', '-ResY=720',
        '-ForceRes', '-NoVSync', '-NoSound', '-NoSplash', '-DisablePlugins=AndroidFileServer',
        '-csvCaptureFrames=1800', '-csvCompression=0', '-ExitAfterCsvProfiling',
        '-ExecCmds="t.MaxFPS 0"', ('"-UserDir={0}"' -f $directory),
        ('"-abslog={0}"' -f (Join-Path $directory 'Run.log'))
    )
    $process = Start-Process $Editor -ArgumentList $arguments -WindowStyle Hidden -PassThru
    "$run PID=$($process.Id)"
    $process.WaitForExit()
    if ($process.ExitCode -ne 0) { throw "$run exited with code $($process.ExitCode)" }
    $csv = Get-ChildItem "$directory/Saved/Profiling/CSV" -Filter '*.csv' | Select-Object -First 1
    if (!$csv) { throw "Missing CSV for $run" }
    "$run CSV=$($csv.FullName)"
}
