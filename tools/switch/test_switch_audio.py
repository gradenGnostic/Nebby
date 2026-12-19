from pathlib import Path
import subprocess
import tempfile
import unittest
import sys

ROOT=Path(__file__).resolve().parents[2]


class AudioTests(unittest.TestCase):
    def test_pitch_preserving_slow_guest_output(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary=Path(tmp)/'stretch'
            subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                            '-Iplatform/switch/runtime','tools/switch/test_audio_stretch.c','-lm',
                            '-o',str(binary)],cwd=ROOT,check=True)
            subprocess.run([str(binary)],check=True,timeout=30)
    def test_real_worker_with_concurrent_producer(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary=Path(tmp)/'thread'
            subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pthread',
                            '-Itools/switch/audio_mock','-Iplatform/switch/runtime',
                            'tools/switch/test_audio_thread.c','platform/switch/runtime/audio.c',
                            '-lm','-o',str(binary)],cwd=ROOT,check=True)
            subprocess.run([str(binary)],check=True,timeout=10)
    def test_real_queue_and_sink_on_mock_device(self):
        with tempfile.TemporaryDirectory() as tmp:
            for name,sources in [('queue',['tools/switch/test_audio_queue.c']),
                                 ('output',['tools/switch/test_audio_output.c','platform/switch/runtime/audio.c'])]:
                binary=Path(tmp)/name
                subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                                '-DNEBBY_AUDIO_TEST=1',
                                '-Itools/switch/audio_mock','-Iplatform/switch/runtime',
                                *sources,'-lm','-o',str(binary)],cwd=ROOT,check=True)
                modes=[[]] if name=='queue' else [[],['init-fail'],['format-fail'],['start-fail'],['append-fail'],['release-fail'],['thread-create-fail'],['thread-start-fail']]
                for mode in modes:subprocess.run([str(binary),*mode],check=True,cwd=ROOT)

    def test_audio_does_not_change_rendering_or_wait_for_device(self):
        sink=(ROOT/'platform/switch/runtime/audio.c').read_text()
        for forbidden in ['WaitPlayFinish','PlayBuffer(','dkQueue','dkCmdBuf']:
            self.assertNotIn(forbidden,sink)
        producer=sink[sink.index('void nebby_switch_audio_push'):sink.index('void nebby_switch_audio_exit')]
        for forbidden in ['svcSleepThread','audout','pump()','threadWait']:
            self.assertNotIn(forbidden,producer)
        rust=(ROOT/'platform/switch/runtime/src/lib.rs').read_text()
        self.assertIn('nebby_switch_audio_push(pcm.as_ptr().cast::<i16>(), pcm.len())',rust)
        self.assertIn('while timing.audio_due(tick)',rust)
        main=(ROOT/'platform/switch/runtime/main.c').read_text()
        self.assertIn('#ifdef NEBBY_MOON_AUDIO',main)

    def test_build_refuses_to_overwrite_accepted_v36(self):
        if not (ROOT/'build/switch/Pokemon_Moon_Rendering_v36_CanonicalDepth.nro').exists():
            self.skipTest('accepted local artifact not present')
        result=subprocess.run([sys.executable,'tools/switch/build_switch_runtime.py',
                               '--output','Pokemon_Moon_Rendering_v36_CanonicalDepth.nro'],
                              cwd=ROOT,capture_output=True,text=True)
        self.assertEqual(result.returncode,2)
        self.assertIn('frozen user-accepted',result.stderr)


if __name__=='__main__':unittest.main()
