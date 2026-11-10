#!/usr/bin/env python3
"""Pipeline identity, failure preservation, locking and actual launch-process tests."""
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('pokopia', Path(__file__).with_name('pokopia.py'))
p = importlib.util.module_from_spec(spec); spec.loader.exec_module(p)


class PipelineTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='Nebby Pokopia ')
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        for part in ['exefs', 'romfs', 'build', 'profiles/default']:
            (self.root / part).mkdir(parents=True)
        (self.root / 'exefs/main').write_bytes(b'owned fixture')
        (self.root / 'romfs/romfs.bin').write_bytes(b'romfs fixture')
        self.meta = {'format': 1, 'platform': 'linux-x86_64', 'title_id': p.TITLE_ID,
            'display_version': 'fixture', 'romfs_size': 13,
            'romfs_sha256': p.digest(self.root / 'romfs/romfs.bin'),
            'exefs_sha256': {'main': p.digest(self.root / 'exefs/main')}}
        p.write_json(self.root / 'project.json', self.meta)

    def test_no_shadows_flag_sets_visual_option_without_changing_memory_shadows(self):
        exe=self.root/'build/pokopia'
        exe.write_text('#!'+sys.executable+'\nimport os,json\nprint(json.dumps([os.getenv("TOTK_NO_SHADOWS"),os.getenv("TOTK_SHADOW")]))\n')
        exe.chmod(0o755)
        env={**os.environ,'TOTK_SHADOW':'1'}
        result=subprocess.run([sys.executable,str(Path(p.__file__)),'--project',str(self.root),'launch','--no-shadows'],env=env,capture_output=True,text=True,check=True)
        self.assertEqual(json.loads(result.stdout),['1','1'])

    def test_wrong_content_and_wrong_title_are_rejected(self):
        p.verify(self.root, full=True)
        (self.root / 'exefs/main').write_bytes(b'wrong fixture')
        with self.assertRaisesRegex(RuntimeError, 'ExeFS'): p.verify(self.root)
        self.meta['title_id'] = 'another title'
        p.write_json(self.root / 'project.json', self.meta)
        with self.assertRaisesRegex(RuntimeError, 'identity'): p.verify(self.root)

    def test_same_size_romfs_corruption_is_detected(self):
        (self.root / 'romfs/romfs.bin').write_bytes(b'wrong fixture')
        with self.assertRaisesRegex(RuntimeError, 'hash'): p.verify(self.root, full=True)

    def test_registration_preserves_other_games(self):
        data = self.root / 'Nebby data'
        p.write_json(data / 'configs/library.json', {'games': {'moon': {'content_path': 'keep'}}})
        p.register(self.root, data)
        games = json.loads((data / 'configs/library.json').read_text())['games']
        self.assertEqual(games['moon'], {'content_path': 'keep'})
        self.assertEqual(games[p.TITLE_ID]['content_path'], str(self.root))

    def test_launch_exec_preserves_pid_arguments_and_lock(self):
        # The fixture also verifies that a second launcher cannot share its save profile.
        exe = self.root / 'build/pokopia'
        exe.write_text('#!' + sys.executable + '\n'
            'import json, os, sys, time\n'
            'print(json.dumps({"pid":os.getpid(),"cwd":os.getcwd(),"args":sys.argv[1:],'
            '"libs":os.environ["LD_LIBRARY_PATH"],"fps":os.environ["TOTK_FPS_LIMIT"]}),flush=True)\n'
            'time.sleep(30)\n')
        exe.chmod(0o755)
        cmd = [sys.executable, str(Path(p.__file__)), '--project', str(self.root), 'launch', '--', '--shot', 'My shot.png']
        child = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
                                 env={**os.environ, 'LD_LIBRARY_PATH': '/nonexistent/Nebby-libs', 'TOTK_FPS_LIMIT': '60'})
        self.addCleanup(lambda: child.poll() is None and child.kill())
        result = json.loads(child.stdout.readline())
        self.assertEqual(result['pid'], child.pid)
        self.assertEqual(result['cwd'], str(exe.parent))
        self.assertEqual(result['libs'], str(exe.parent))
        self.assertIn('My shot.png', result['args'])
        self.assertIn(str(self.root / 'profiles/default'), result['args'])
        other = subprocess.run(cmd, capture_output=True, text=True, timeout=5)
        self.assertNotEqual(other.returncode, 0)
        self.assertIn('already building or running', other.stderr)
        child.terminate(); child.communicate(timeout=5)
        # The inherited lock disappears with the real game, permitting future builds.
        with p.lock(self.root): pass

    def test_low_end_launch_sets_a_complete_profile(self):
        exe = self.root / 'build/pokopia'
        exe.write_text('#!' + sys.executable + '\n'
            'import json, os\n'
            'print(json.dumps({k:os.environ.get(k) for k in '
            '["TOTK_LOW_END","TOTK_MIP_BIAS","TOTK_ANISO","TOTK_TEX_VRAM_PRESSURE",'
            '"TOTK_RENDER_SCALE","TOTK_PAD_HZ"]}),flush=True)\n')
        exe.chmod(0o755)
        cmd = [sys.executable, str(Path(p.__file__)), '--project', str(self.root), 'launch', '--low-end']
        env = {**os.environ}
        for key in ['TOTK_LOW_END','TOTK_MIP_BIAS','TOTK_ANISO','TOTK_TEX_VRAM_PRESSURE','TOTK_RENDER_SCALE','TOTK_PAD_HZ']:
            env.pop(key, None)
        child = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=env)
        self.addCleanup(lambda: child.poll() is None and child.kill())
        env = json.loads(child.stdout.readline())
        self.assertEqual(env['TOTK_LOW_END'], '1')
        # Sub-settings deliberately stay unset so runtime defaults apply and
        # an explicit totk.ini value is not shadowed by the launcher.
        for key in ['TOTK_MIP_BIAS','TOTK_ANISO','TOTK_TEX_VRAM_PRESSURE','TOTK_RENDER_SCALE','TOTK_PAD_HZ']:
            self.assertIsNone(env[key])
        child.communicate(timeout=5)


if __name__ == '__main__': unittest.main()
