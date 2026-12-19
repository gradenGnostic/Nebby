from pathlib import Path
import subprocess
import tempfile
import unittest


@unittest.skipUnless(Path("/tmp/nebby-switch-refs/TriAevum-Switch").is_dir(), "external TriAevum-Switch reference checkout not present")
class CanonicalDepthAdaptTests(unittest.TestCase):
    def test_compatible_image_shares_without_creation_clear(self):
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run(['python3','tools/switch/adapt_deko_sources.py',
                            '/tmp/nebby-switch-refs/TriAevum-Switch',tmp],check=True)
            targets=(Path(tmp)/'gfx_deko3d_pica_targets.cpp').read_text()
            draw=(Path(tmp)/'gfx_deko3d_pica_draw.cpp').read_text()
            self.assertIn('CanShareMoonDepth(a,b)',targets)
            self.assertIn('DepthAliasOverlap(a,b)',targets)
            self.assertIn('if (sharedDepth) stored.DepthStencil=owner.DepthStencil;',targets)
            self.assertIn('if (!sharedDepth) dkCmdBufClearDepthStencil',targets)
            share=targets.index('stored.DepthStencil=owner.DepthStencil;')
            self.assertLess(share,targets.index('dkImageViewDefaults(&stored.DepthView'))
            for reason in ['"draw"','"guest-fill"','"explicit-clear"']:
                self.assertIn('NebbyDepthWritten(mTargets,target,'+reason,draw)
            self.assertIn('if (draw.DepthWriteEnabled || stencilWrites)',draw)
            for file in ['platform/switch/pica/include/nebby_canonical_depth_impl.h',
                         'tools/switch/canonical_depth_adapt.py']:
                source=Path(file).read_text()
                for forbidden in ['WaitIdle(', 'dkFenceWait(', 'CopyImageToBuffer(', '.Submit(']:
                    self.assertNotIn(forbidden,source)


if __name__=='__main__': unittest.main()
