"""Start this local Windows preview with a bounded commit charge. No persistent OS settings."""
import argparse
import ctypes as ct
from ctypes import wintypes as win
import os
from pathlib import Path
import subprocess
import sys

GIB = 1024 ** 3
RESERVE = 6 * GIB
MIN_GAME = 12 * GIB
MAX_GAME = 18 * GIB
SIZE = ct.c_size_t


class Performance(ct.Structure):
    _fields_ = [('cb', win.DWORD), ('committed', SIZE), ('limit', SIZE),
                ('peak', SIZE), ('physical', SIZE), ('available', SIZE), ('cache', SIZE),
                ('kernel', SIZE), ('paged', SIZE), ('nonpaged', SIZE), ('page_size', SIZE),
                ('handles', win.DWORD), ('processes', win.DWORD), ('threads', win.DWORD)]


class BasicLimit(ct.Structure):
    _fields_ = [('process_time', ct.c_int64), ('job_time', ct.c_int64), ('flags', win.DWORD),
                ('min_ws', SIZE), ('max_ws', SIZE), ('active', win.DWORD), ('affinity', SIZE),
                ('priority', win.DWORD), ('scheduling', win.DWORD)]


class ExtendedLimit(ct.Structure):
    _fields_ = [('basic', BasicLimit), ('io_counters', ct.c_uint64 * 6),
                ('process_limit', SIZE), ('job_limit', SIZE), ('peak_process', SIZE), ('peak_job', SIZE)]


def capacity(free, ram):
    if free < MIN_GAME + RESERVE or ram < 10 * GIB:
        raise RuntimeError(f'Only {free/GIB:.1f} GiB uncommitted and {ram/GIB:.1f} GiB free RAM. '
                           'Close other large applications before starting Pannonia.')
    return min(MAX_GAME, free - RESERVE)


def check(success):
    if not success:
        raise ct.WinError(ct.get_last_error())
    return success


def guarded_job():
    # The launcher joins a private job first. Unreal inherits it from birth, with no
    # gap in protection and no impact on already running processes or system policy.
    api = ct.WinDLL('kernel32', use_last_error=True)
    perf = ct.WinDLL('psapi', use_last_error=True)
    perf.GetPerformanceInfo.argtypes = [ct.POINTER(Performance), win.DWORD]
    stats = Performance()
    check(perf.GetPerformanceInfo(ct.byref(stats), ct.sizeof(stats)))
    free = (stats.limit - stats.committed) * stats.page_size
    ram = stats.available * stats.page_size
    size = capacity(free, ram)
    api.CreateJobObjectW.argtypes = [ct.c_void_p, win.LPCWSTR]
    api.CreateJobObjectW.restype = win.HANDLE
    api.SetInformationJobObject.argtypes = [win.HANDLE, ct.c_int, ct.c_void_p, win.DWORD]
    api.GetCurrentProcess.restype = win.HANDLE
    api.AssignProcessToJobObject.argtypes = [win.HANDLE, win.HANDLE]
    api.QueryInformationJobObject.argtypes = [win.HANDLE, ct.c_int, ct.c_void_p, win.DWORD, ct.c_void_p]
    job = check(api.CreateJobObjectW(None, None))
    limits = ExtendedLimit()
    limits.basic.flags = 0x200  # JOB_OBJECT_LIMIT_JOB_MEMORY, includes shader workers
    limits.job_limit = size
    check(api.SetInformationJobObject(job, 9, ct.byref(limits), ct.sizeof(limits)))
    check(api.AssignProcessToJobObject(job, api.GetCurrentProcess()))
    check(api.QueryInformationJobObject(job, 9, ct.byref(limits), ct.sizeof(limits), None))
    if limits.job_limit != size or not (limits.basic.flags & 0x200):
        raise RuntimeError('Windows did not apply the game memory limit.')
    print(f'Pannonia: {free/GIB:.1f} GiB commit available, {size/GIB:.1f} GiB limit for the preview.', flush=True)
    return api, job


def startup_settings():
    """Set the preview budget before the renderer creates its first pools.

    ExecCmds runs after startup. Disabling a renderer there can leave both
    the initial buffers and their replacements in the same peak allocation.
    """
    cores = os.cpu_count() or 4
    reserve = max(1, cores - 2)
    # High core counts otherwise switch Unreal to a percentage of the machine.
    threshold = f'[DevOptions.Shaders]:ShaderCompilerCoreCountThreshold={cores + 1},' if cores > 12 else ''
    settings = (
        'r.PSO.PrecompileThreadPoolSize=2',
        'r.Shadow.Virtual.Enable=0',
        'r.DynamicGlobalIlluminationMethod=0',
        'r.ReflectionMethod=2',
        'r.Lumen.DiffuseIndirect.Allow=0',
        'r.Lumen.Reflections.Allow=0',
        'r.DistanceFieldShadowing=0',
        'r.DistanceFieldAO=0',
        'r.Streaming.PoolSize=512',
        # Bound concurrent DDC reads and GPU uploads as the cabin and terrain
        # stream in together. Bias textures only when the pool is under pressure.
        'r.Streaming.MaxTempMemoryAllowed=16',
        'r.Streaming.AmortizeCPUToGPUCopy=1',
        'r.Streaming.MaxNumTexturesToStreamPerFrame=2',
        'r.Streaming.LimitPoolSizeToVRAM=1',
        'r.Streaming.MaxEffectiveScreenSize=1280',
        'r.Streaming.MipBias=1',
        'r.Streaming.UsePerTextureBias=1',
        'r.TSR.History.ScreenPercentage=100',
        'r.Nanite.Streaming.StreamingPoolSize=128',
        'r.PSOPrecache.KeepInMemoryForActiveMaterials=0',
        'r.PSOPrecache.GlobalShaders=0',
    )
    shaders = (f'{threshold}[DevOptions.Shaders]:NumUnusedShaderCompilingThreads={reserve},'
               f'[DevOptions.Shaders]:NumUnusedShaderCompilingThreadsDuringGame={reserve}')
    return '-ini:Engine:' + shaders + ''.join(',[SystemSettings]:' + item for item in settings)


def launch(root, mode):
    if not os.environ.get('UE_ROOT'):
        raise RuntimeError('Set UE_ROOT to the Unreal installation directory.')
    engine = Path(os.environ['UE_ROOT'])
    test = mode == 'check'
    exe = engine/'Engine/Binaries/Win64'/('UnrealEditor-Cmd.exe' if test else 'UnrealEditor.exe')
    project = root/'unreal/SAM3D/SAM3D.uproject'
    for path in [exe, project, project.parent/'Binaries/Win64/UnrealEditor-SAM3D.dll']:
        if not path.is_file():
            raise FileNotFoundError(path)
    args = [str(exe), str(project)]
    if mode == 'review':
        args.extend(['/Game/Maps/OsaPractice?SimMenu', '-SimReview'])
    if mode == 'capital':
        args.extend(['/Game/Maps/KesmarkRange', '-SimScenario=scenarios/dynamic_campaign_test.json'])
    if test:
        args.append('/Game/Maps/KesmarkRange?SimMission=dynamic_campaign_test?SimSeat=driver')
    else:
        args.extend([startup_settings(), '-binnedmalloc2', '-NoPython',
                     '-DisablePlugins=ModelContextProtocol,AllToolsets', '-EnablePlugins=GameFeatures'])
    args.extend(['-game', '-NoLiveCoding', '-SimLocalScenery', '-NoRayTracing', '-NoSaveConfig',
                 '-windowed', '-ResX=1280', '-ResY=720',
                 '-ExecCmds=sg.GlobalIlluminationQuality 1,sg.ReflectionQuality 1,sg.ShadowQuality 1,'
                 'r.Shadow.Virtual.Enable 0,r.Streaming.PoolSize 512,r.ScreenPercentage 85,t.MaxFPS 45'])
    if test:
        args.extend(['-nullrhi', '-nosound', '-unattended', '-NoSplash', '-NoP4',
                     '-DisablePlugins=ModelContextProtocol,AllToolsets', '-FORCELOGFLUSH',
                     '-benchmark', '-FPS=30', '-BENCHMARKSECONDS=12', '-abslog='+str(root/'capital-check.log')])
    api, job = guarded_job()
    with subprocess.Popen(args, cwd=root) as game:
        try:
            code = game.wait(timeout=250 if test else None)
        except subprocess.TimeoutExpired:
            # Only our unattended test has a deadline.
            game.terminate()
            game.wait()
            raise RuntimeError('The headless check timed out.')
    report = ExtendedLimit()
    check(api.QueryInformationJobObject(job, 9, ct.byref(report), ct.sizeof(report), None))
    print(f'Peak Windows job commit {report.peak_job/2**20:.0f} MiB, exit {code}.')
    return code


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=['menu', 'review', 'capital', 'check'], default='menu', nargs='?')
    try:
        sys.exit(launch(Path(__file__).resolve().parent, parser.parse_args().mode))
    except (OSError, RuntimeError) as exc:
        print(f'Pannonia stopped. {exc}', file=sys.stderr)
        sys.exit(1)
