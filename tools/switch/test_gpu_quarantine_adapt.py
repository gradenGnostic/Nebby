from pathlib import Path
import subprocess
import tempfile
import unittest


@unittest.skipUnless(Path("/tmp/nebby-switch-refs/TriAevum-Switch").is_dir(), "external TriAevum-Switch reference checkout not present")
class QuarantineAdaptTests(unittest.TestCase):
    def test_pinned_hooks_cover_destruction_and_completion(self):
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run(['python3','tools/switch/adapt_deko_sources.py',
                            '/tmp/nebby-switch-refs/TriAevum-Switch',tmp],check=True)
            root=Path(tmp)
            device=(root/'gfx_deko3d_device.cpp').read_text()
            fail=device.index('if (!completed)')
            complete=device.index('NebbyQuarantineComplete(mSlot,quarantineToken)')
            reset=device.index('slot.StreamBlock = 0;')
            self.assertLess(fail,complete); self.assertLess(complete,reset)
            self.assertIn('throw std::runtime_error',device[fail:complete])
            self.assertLess(device.index('    Submit();',device.index('void Device::EndFrame')),
                            device.index('NebbyQuarantineSubmit(mSlot)'))
            for name in ['gfx_deko3d_pica_resources.cpp','gfx_deko3d_pica_targets.cpp','gfx_deko3d_ui.cpp']:
                source=(root/name).read_text()
                self.assertNotIn('dkMemBlockDestroy(',source,name)
                self.assertNotIn('mImageSlots.Free(texture.ImageSlot)',source,name)
                self.assertNotIn('mResources.FreeImageSlot(',source,name)
                self.assertNotIn('mResources->FreeImageSlot(',source,name)
            runtime=Path('platform/switch/pica/src/gpu_quarantine.cpp').read_text()
            draw=(root/'gfx_deko3d_pica_draw.cpp').read_text()
            self.assertIn('draw.VertexShaderKey,draw.DepthTestEnabled',draw)
            self.assertIn('draw.DepthWriteEnabled,draw.VertexCount',draw)
            self.assertNotIn('vertexKey==0x423be6509314245c',runtime)
            for forbidden in ['WaitIdle(', 'device.Submit(', 'fwrite(', 'CopyImageToBuffer(']:
                self.assertNotIn(forbidden,runtime)


if __name__=='__main__': unittest.main()
