from pathlib import Path
import subprocess
import tempfile
import unittest
import sys
from build_moon import DEFAULT_CODE, ROOT
from build_modern_camera import CAMERA_SYMBOLS


class ModernCameraTests(unittest.TestCase):
    def test_real_adapter_and_joycon_controls(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary=Path(tmp)/'camera'
            subprocess.run(['cc','-std=gnu11','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function',
                            '-I'+str(DEFAULT_CODE),'-Iplatform/switch/moon',
                            'tools/switch/test_moon_camera.c','mods/modern-camera/core/modern_camera.c',
                            '-lm','-o',str(binary)],cwd=ROOT,check=True)
            subprocess.run([str(binary)],cwd=ROOT,check=True)

    def test_wrappers_and_switch_mapping_are_scoped(self):
        adapter=(ROOT/'mods/modern-camera/adapters/moon/camera_probe.c').read_text()
        for symbol in CAMERA_SYMBOLS:
            self.assertIn(symbol,adapter)
        source=(ROOT/'platform/switch/moon/input.c').read_text()
        self.assertIn('padGetStickPos(&pad,1)',source)
        self.assertIn('HidNpadButton_StickR',source)
        self.assertIn('historical_pressed & HidNpadButton_StickR',source)
        self.assertIn('#ifdef NEBBY_MOON_MODERN_CAMERA',source)
        self.assertIn('HidNpadStyleTag_NpadJoyDual',source)
        self.assertIn('HidNpadStyleTag_NpadHandheld',source)
        self.assertIn('axes[1][0] = stick.x / 32768.0f',source)

    def test_accepted_audio_cannot_be_overwritten(self):
        if not (ROOT/'build/switch/Pokemon_Moon_Audio_v37.nro').exists():
            self.skipTest('accepted audio artifact absent')
        result=subprocess.run([sys.executable,'tools/switch/build_switch_runtime.py',
                               '--output','Pokemon_Moon_Audio_v37.nro'],
                              cwd=ROOT,capture_output=True,text=True)
        self.assertEqual(result.returncode,2)
        self.assertIn('frozen user-accepted audio',result.stderr)


if __name__=='__main__':unittest.main()
