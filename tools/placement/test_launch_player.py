"""Launcher checks that never start Unreal."""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
import launch_player as launcher
from launch_player import GIB, capacity


class PlayerLaunchTests(unittest.TestCase):
    def test_reserve_and_limit(self):
        self.assertEqual(capacity(18*GIB, 10*GIB), 12*GIB)
        self.assertEqual(capacity(21*GIB, 19*GIB), 15*GIB)
        self.assertEqual(capacity(64*GIB, 42*GIB), 18*GIB)
        for commit, ram in [(18*GIB-1, 16*GIB), (28*GIB, 10*GIB-1)]:
            with self.assertRaises(RuntimeError):
                capacity(commit, ram)

    def test_shader_budget(self):
        for cores, reserved in [(None, 2), (2, 1), (12, 10), (32, 30)]:
            with patch.object(launcher.os, 'cpu_count', return_value=cores):
                option = launcher.startup_settings()
                self.assertIn(f'NumUnusedShaderCompilingThreads={reserved},', option)
                self.assertIn(f'NumUnusedShaderCompilingThreadsDuringGame={reserved},', option)
                self.assertIn('r.PSO.PrecompileThreadPoolSize=2', option)
                self.assertEqual('ShaderCompilerCoreCountThreshold' in option, cores == 32)

    def test_first_frame_budget(self):
        option = launcher.startup_settings()
        self.assertTrue(option.startswith('-ini:Engine:'))
        for value in ('r.Shadow.Virtual.Enable=0', 'r.DynamicGlobalIlluminationMethod=0',
                      'r.Lumen.Reflections.Allow=0', 'r.Streaming.PoolSize=512'):
            self.assertIn('[SystemSettings]:' + value, option.split(','))

    def test_streaming_budget(self):
        settings = launcher.startup_settings().split(',')
        for key, value in [('MaxTempMemoryAllowed', 16), ('AmortizeCPUToGPUCopy', 1),
                           ('MaxNumTexturesToStreamPerFrame', 2), ('LimitPoolSizeToVRAM', 1),
                           ('MipBias', 1), ('UsePerTextureBias', 1), ('MaxEffectiveScreenSize', 1280)]:
            self.assertIn(f'[SystemSettings]:r.Streaming.{key}={value}', settings)

    def test_rendering_startup(self):
        settings = launcher.startup_settings().split(',')
        self.assertIn('[SystemSettings]:r.TSR.History.ScreenPercentage=100', settings)
        self.assertIn('[SystemSettings]:r.Nanite.Streaming.StreamingPoolSize=128', settings)

    def test_commands(self):
        # Restoring os.environ in place drops empty Git configuration values on Windows.
        with TemporaryDirectory() as name, patch.object(launcher.os, 'environ', dict(launcher.os.environ, UE_ROOT=name)):
            root = Path(name)
            for path in ('unreal/SAM3D/SAM3D.uproject', 'unreal/SAM3D/Binaries/Win64/UnrealEditor-SAM3D.dll',
                         'Engine/Binaries/Win64/UnrealEditor.exe','Engine/Binaries/Win64/UnrealEditor-Cmd.exe'):
                (root/path).parent.mkdir(parents=True, exist_ok=True)
                (root/path).touch()
            with patch.object(launcher, 'guarded_job', side_effect=RuntimeError('low memory')), \
                 patch.object(launcher.subprocess, 'Popen') as spawn:
                with self.assertRaisesRegex(RuntimeError, 'low memory'):
                    launcher.launch(root,'menu')
                spawn.assert_not_called()
            for mode in ('menu','review','capital','check'):
                with patch.object(launcher, 'guarded_job', return_value=(unittest.mock.MagicMock(), 1)), \
                     patch.object(launcher.subprocess, 'Popen') as spawn:
                    spawn.return_value.__enter__.return_value.wait.return_value=0
                    self.assertEqual(launcher.launch(root,mode),0)
                    args=spawn.call_args.args[0]
                    self.assertEqual('-SimReview' in args, mode == 'review')
                    self.assertIn('-SimLocalScenery',args)
                    self.assertEqual(launcher.startup_settings() in args, mode != 'check')
                    for switch in ['-binnedmalloc2', '-NoPython', '-EnablePlugins=GameFeatures']:
                        self.assertEqual(switch in args, mode != 'check')
                    self.assertNotIn('-SimPannoniaLegacy',args)
                    self.assertEqual('-nullrhi' in args, mode=='check')
                    self.assertEqual(any('dynamic_campaign_test' in a for a in args),mode in ('check','capital'))
                    self.assertEqual(any('SimSeat=driver' in a for a in args),mode=='check')


if __name__=='__main__':
    unittest.main()
