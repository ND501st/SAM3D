# Run from the project root with the editor closed after the development build.
[CmdletBinding()]
param(
    [ValidateSet('all','cold','cached','districts','collection','stills','control','summer')][string]$Phase = 'all',
    [ValidateRange(30,300)][int]$Seconds = 120,
    [string]$Tag = 'growth'
)
$ErrorActionPreference = 'Stop'
if ($Tag -notmatch '^[A-Za-z0-9_-]+$') { throw 'Use a simple output name' }
$project = (Resolve-Path unreal/SAM3D/SAM3D.uproject).Path
$editor = Join-Path $env:UE_ROOT 'Engine/Binaries/Win64/UnrealEditor.exe'
$logs = New-Item -ItemType Directory -Force build/grove
$routes = 'p03_standing_maize,p11_forest_edge'
$plots = $routes + ',p24_tall_grass,p06_pasture_bushes,p20_brook_alders,p21_wood_inside,p08_black_locust,p09_poplar_plantation,p19_slope_wood_edge,p25_scrubby_hillside,p05_wheat_stubble,p04_standing_sunflower,p23_sunken_lane,p14_river_bank,p22_village_pond,p18_slope_field_edge,p13_road_verge,p15_town_yard'

function Invoke-SceneryStudy([string]$Name, [string[]]$Flags, [string]$Marker) {
    $outDir = New-Item -ItemType Directory -Path "out/foliage/$Name"
    $argsForStudy = @(('"{0}"' -f $project),'/Game/Maps/KesmarkRange','-game','-RenderOffscreen',
        ('"-SimMapShots=' + $outDir.FullName.Replace('\','/') + '"'),'-SimTime=hour','-SimHour=14.3',
        '-SimCloudCoverage=-1','-unattended','-NoSound','-NoSplash','-ResX=1280','-ResY=720',
        '-windowed','-NoLiveCoding') + $Flags
    $process = Start-Process -WindowStyle Hidden -FilePath $editor -ArgumentList $argsForStudy -PassThru
    Write-Output "Running $Name in process $($process.Id)"
    $events = while (!$process.HasExited) {
        $other = Get-Process UnrealEditor*,cl,ShaderCompileWorker -ErrorAction SilentlyContinue |
            Where-Object { $_.Id -ne $process.Id }
        $process.Refresh()
        try {
            $working = [math]::Round($process.WorkingSet64 / 1MB,1)
            $privateMib = [math]::Round($process.PrivateMemorySize64 / 1MB,1)
        } catch {
            if ($process.HasExited) { break }
            throw
        }
        [PSCustomObject]@{ UTC = (Get-Date).ToUniversalTime().ToString('HH:mm:ss'); peers = ($other.ProcessName -join ',')
            working_mib = $working; private_mib = $privateMib }
        Start-Sleep -Seconds 3
    }
    $log = Join-Path $logs.FullName "$Name-game.log"
    Copy-Item -LiteralPath unreal/SAM3D/Saved/Logs/SAM3D.log -Destination $log
    $events | Export-Csv -NoTypeInformation (Join-Path $logs.FullName "$Name-peers.csv")
    if ($process.ExitCode -ne 0 -or !(Select-String -Quiet -SimpleMatch -Path $log -Pattern $Marker) -or
        !(Select-String -Quiet -SimpleMatch -Path $log -Pattern "foliage/$Name") -or
        (Select-String -Quiet -Path $log -Pattern 'Failed to compile material|Ensure condition failed|Fatal error:')) {
        throw "Review $log before continuing"
    }
}
$base = @('-SimScenario=scenarios/kesmark_range_test.json','-SimShotSet=plots',"-SimDriveSeconds=$Seconds")
if ($Phase -in 'all','cold') {
    Invoke-SceneryStudy "$Tag-cold" ($base + @('-SimColdClutter','-SimFoliageTravel',"-SimPlots=$routes")) 'Foliage travel complete (2 routes)'
}
if ($Phase -in 'all','cached') {
    Invoke-SceneryStudy $Tag ($base + @("-SimTravelFirst=$routes","-SimPlots=$plots",'-SimBreezePair')) 'Map shots: done'
}
if ($Phase -eq 'stills') {
    Invoke-SceneryStudy $Tag ($base + @("-SimPlots=$plots",'-SimBreezePair','-LogCmds="LogSAM3D Verbose"')) 'Map shots: done'
}
if ($Phase -eq 'summer') {
    $summer = '-SimPlots=summer_wheat,summer_maize,summer_sunflower'
    Invoke-SceneryStudy "$Tag-june" ($base + @('-SimSummerPlots',$summer)) 'Map shots: done'
}
if ($Phase -in 'all','districts') {
    python -B tools/foliage/districts.py
    if ($LASTEXITCODE) { throw 'District setup failed' }
    foreach ($area in (Get-Content build/understory/runs.json -Raw | ConvertFrom-Json)) {
        Invoke-SceneryStudy "$Tag-$($area.key)" $area.args 'Map shots: done'
    }
}

# Opt-in diagnosis only. Keep both the project's collection policy and normal
# timing captures untouched. Both runs use the regular vegetation cache.
if ($Phase -in 'collection','control') {
    $test = $base + @('-SimFoliageTravel','-SimPlots=p03_standing_maize','-LogCmds="LogGarbage Verbose"')
    $marker = 'Foliage travel complete (1 routes)'
    Invoke-SceneryStudy "$Tag-default" $test $marker
    if ($Phase -eq 'control') { return }
    $switches = '-ExecCmds="gc.AllowIncrementalReachability 1,gc.AllowIncrementalGather 1,gc.IncrementalReachabilityTimeLimit 0.002"'
    Invoke-SceneryStudy "$Tag-incremental" ($test + @($switches)) $marker
}
