"""Structural tests complement the actual AArch64 build (not GPU execution)."""
from pathlib import Path
import subprocess
import tempfile
import unittest
import re


@unittest.skipUnless(Path("/tmp/nebby-switch-refs/TriAevum-Switch").is_dir(), "external TriAevum-Switch reference checkout not present")
class CaptureAdaptTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        subprocess.run(['python3', 'tools/switch/adapt_deko_sources.py',
                        '/tmp/nebby-switch-refs/TriAevum-Switch', cls.temp.name], check=True)
        cls.draw = (Path(cls.temp.name)/'gfx_deko3d_pica_draw.cpp').read_text()
        cls.device = (Path(cls.temp.name)/'gfx_deko3d_device.cpp').read_text()

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_copy_lifetime_and_visibility(self):
        text = self.draw
        steps = ['dkCmdBufCopyImageToBuffer', 'DkInvalidateFlags_L2Cache',
                 'device.Submit();', 'device.WaitIdle();', 'rgb +=', 'dkMemBlockDestroy(block);']
        offsets = [text.index(step) for step in steps]
        self.assertEqual(offsets, sorted(offsets))
        self.assertIn('DkMemBlockFlags_CpuUncached', text)
        self.assertIn('width * 4U, height', text)

    def test_draw_pair_and_transfer_gates(self):
        before = self.draw.index('"draw-before",mCalls.Draws')
        issue = self.draw.index('if (RecordPicaDraw(draw, program, key, *target))')
        after = self.draw.index('"draw-after",mCalls.Draws')
        self.assertLess(before, issue)
        self.assertLess(issue, after)
        self.assertIn('draw.FramebufferColorFormat!=0', self.draw)
        self.assertIn('key->ColorFormat == 0 && readbacks', self.draw)
        self.assertIn('96U*1024U*1024U', self.draw)
        self.assertIn('epoch < 5', self.draw)
        self.assertIn('epoch < 4', self.draw)
        self.assertIn('remaining=3', self.draw)
        self.assertIn('remaining=2', self.draw)
        self.assertIn('std::strcmp(value,"1") == 0', self.draw)

    def test_validation_bounded_and_conventions_unchanged(self):
        self.assertIn('n >= 256U', self.device)
        self.assertIn('deviceMaker.cbDebug = &DebugCallback;', self.device)
        self.assertIn('DkDeviceFlags_DepthMinusOneToOne | DkDeviceFlags_OriginUpperLeft', self.device)

    def test_culling_override_requires_literal_one(self):
        self.assertIn("disableCulling[0]=='1' && disableCulling[1]=='\\0'", self.draw)
        self.assertNotIn('if (std::getenv("MOON_DISABLE_CULLING"))', self.draw)
        self.assertIn('MOON_CULL_APPLIED', self.draw)
        condition = re.search(r'if \((disableCulling && [^\n]+)\) \{', self.draw)[1]
        source = Path(self.temp.name)/'cull-flag.cpp'
        binary = source.with_suffix('')
        source.write_text('#include <cassert>\n'
                          'bool disabled(const char* disableCulling) {return '+condition+';}\n'
                          'int main(){assert(!disabled(nullptr));assert(!disabled(""));'
                          'assert(!disabled("0"));assert(disabled("1"));'
                          'assert(!disabled("10"));assert(!disabled("01"));}\n')
        subprocess.run(['c++','-std=c++20','-Wall','-Wextra','-Werror',str(source),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)

    def test_visibility_dependency_stays_on_gpu(self):
        start = self.draw.index('    if (flags != 0U) {')
        end = self.draw.index('        mDevice.Checkpoint("barrier.before"', start)
        hook = self.draw[start:end]
        self.assertIn('flags |= DkInvalidateFlags_L2Cache;',hook)
        self.assertIn('mode = DkBarrier_Full;',hook)
        self.assertNotIn('WaitIdle',hook)
        self.assertNotIn('Submit()',hook)
        self.assertNotIn('fwrite',hook)


if __name__ == '__main__':
    unittest.main()
