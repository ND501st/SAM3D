# Run in the repo root with UE_ROOT pointing to the installed engine.
[CmdletBinding()]
param([ValidateSet('all','materials','fair','storm','lean','prepare','ribbons','drive')][string]$Phase='all',
      [ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Tag='weather',
      [ValidateRange(0,23.999)][double]$DriveHour=15.97,
      [ValidateRange(75,300)][int]$DriveSeconds=75,
      [switch]$WithAudio,
      [switch]$IncrementalGC)
$ErrorActionPreference='Stop'
$project=(Resolve-Path unreal/SAM3D/SAM3D.uproject).Path
if ($Phase -ne 'prepare') { $engine=Join-Path $env:UE_ROOT 'Engine/Binaries/Win64' }
$work=New-Item -Path "build/sky/$Tag" -ItemType Directory -Force
$common=@(('"{0}"' -f $project),'-unattended','-NoLiveCoding','-NoSplash')
if ($WithAudio -and $Phase -eq 'drive') { $common+=@('-AudioMixer','-EnableSound') }
else { $common+='-NoSound' }
function Invoke-SkySession([string]$Exe,[string[]]$Flags,[string]$Label,[string]$Marker) {
    $log=Join-Path $work.FullName "$Label.log"
    $arguments=$common+$Flags+@(('"-abslog={0}"' -f $log))
    $proc=Start-Process -FilePath (Join-Path $engine $Exe) -ArgumentList $arguments -WindowStyle Hidden -PassThru
    Write-Output "$Label started in $($proc.Id)"
    $proc.WaitForExit()
    if (Select-String -Quiet -LiteralPath $log -Pattern 'Ran out of memory allocating|Out of video memory trying') {
        throw "Unreal ran out of memory. Check Windows commit headroom, GPU memory and available disk space. See $log"
    }
    if (Select-String -Quiet -LiteralPath $log -SimpleMatch -Pattern 'Insufficient Storage (507)') {
        Write-Warning "Unreal cache reported insufficient storage. Check free space before comparing timings. See $log"
    }
    if (!(Select-String -Quiet -LiteralPath $log -SimpleMatch -Pattern $Marker) -or
        (Select-String -Quiet -LiteralPath $log -Pattern 'Failed to compile material|Ensure condition failed|Fatal error:|LogShaderCompilers: Error|LogPythonScriptCommandlet: Error|LogSavePackage: Error')) {
        throw "Check $log"
    }
    Write-Output "$Label saved, process exit $($proc.ExitCode)"
    if ($proc.ExitCode -ne 0) {
        # Existing GameFeatureData errors make successful material scripts exit 1.
        $other=Select-String -LiteralPath $log -Pattern ': Error:' | Where-Object Line -NotMatch 'GameFeatureData'
        if ($Exe -ne 'UnrealEditor-Cmd.exe' -or $proc.ExitCode -ne 1 -or $other) { throw "Check $log" }
        Write-Warning 'GameFeatureData errors in project configuration'
    }
}

if ($Phase -in 'all','materials','ribbons') {
    $script=(Resolve-Path "tools/weather/material.py").Path
    Invoke-SkySession 'UnrealEditor-Cmd.exe' @('-run=pythonscript',('"-script={0}"' -f $script),'-nullrhi') 'ribbons' 'STORM: saved /Game/PannoniaGround/M_SimStorm'
}

if ($Phase -in 'all','materials') {
    $oldGroups=$env:PANNONIA_GROUPS
    $oldReimport=$env:PANNONIA_REIMPORT
    $oldGround=$env:SAM3D_GROUND_SHADER_ONLY
    try {
        $env:PANNONIA_GROUPS='R'
        $env:PANNONIA_REIMPORT=$null
        $env:SAM3D_GROUND_SHADER_ONLY='1'
        foreach ($step in @(@('ground','ue_build_ground_material.py','GROUND: refreshed vegetation shader'),
                           @('roads','ue_pannonia_scenery.py','PANNONIA: saved /Game/PannoniaScenery/M_PannoniaR'))) {
            $script=(Resolve-Path "tools/$($step[1])").Path
            Invoke-SkySession 'UnrealEditor-Cmd.exe' @('-run=pythonscript',('"-script={0}"' -f $script),'-nullrhi') $step[0] $step[2]
        }
    } finally {
        $env:PANNONIA_GROUPS=$oldGroups
        $env:PANNONIA_REIMPORT=$oldReimport
        $env:SAM3D_GROUND_SHADER_ONLY=$oldGround
    }
}

foreach ($run in 'storm','fair','lean') {
    if ($Phase -eq 'drive' -and $run -ne 'storm') { continue }
    if ($Phase -notin 'all','prepare','drive',$run -or ($Phase -eq 'prepare' -and $run -eq 'lean')) { continue }
    $preset=if ($run -eq 'fair') {'fair_cumulus'} else {'thunderstorm'}
    $source=Get-Content data/scenarios/kesmark_range_test.json -Raw -Encoding utf8
    $scenario=$source.Replace('"weather": "cloudy"',('"weather": "{0}"' -f $preset))
    if (($scenario|ConvertFrom-Json).weather -ne $preset) { throw 'Scenario preset did not change' }
    [IO.File]::WriteAllText((Join-Path $work.FullName "$run.json"),$scenario,[Text.UTF8Encoding]::new($false))
    if ($Phase -eq 'prepare') {
        Write-Output "Use -SimScenario=../build/sky/$Tag/$run.json -SimHour=16"
        continue
    }
    if ($Phase -eq 'drive') {
        $folder=New-Item -ItemType Directory -Path "out/$Tag/drive"
        $flags=@('/Game/Maps/KesmarkRange','-game','-RenderOffscreen','-ResX=1280','-ResY=720','-windowed',
            "-SimScenario=../build/sky/$Tag/$run.json",'-SimShotSet=plots','-SimTime=hour',("-SimHour="+$DriveHour.ToString([Globalization.CultureInfo]::InvariantCulture)),
            '"-LogCmds=LogGarbage Verbose"',
            '-SimFoliageTravel',"-SimDriveSeconds=$DriveSeconds",'-SimPlots=p03_standing_maize',
            ('"-SimMapShots={0}"' -f $folder.FullName.Replace('\','/')))
        # Opt-in, process-local profiling experiment. Keep the project configuration unchanged.
        if ($IncrementalGC) {
            $flags+='"-ExecCmds=gc.AllowIncrementalReachability 1,gc.AllowIncrementalGather 1,gc.IncrementalReachabilityTimeLimit 0.002"'
        }
        Invoke-SkySession 'UnrealEditor.exe' $flags 'drive' 'Foliage travel complete (1 routes)'
        continue
    }
    $folder=New-Item -ItemType Directory -Path "out/$Tag/$run"
    $flags=@('/Game/Maps/KesmarkRange','-game','-RenderOffscreen','-ResX=1280','-ResY=720','-windowed',
        "-SimScenario=../build/sky/$Tag/$run.json",'-SimShotSet=weather','-SimTime=hour','-SimHour=14',
        ('"-SimMapShots={0}"' -f $folder.FullName.Replace('\','/')))
    if ($run -eq 'lean') { $flags+='-SimLeanSky' }
    Invoke-SkySession 'UnrealEditor.exe' $flags $run 'Map shots: done'
    if ((Get-ChildItem $folder.FullName -Filter '*.png').Count -ne 26) { throw "Missing views for $run" }
}
