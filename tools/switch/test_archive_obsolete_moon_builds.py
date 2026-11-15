import unittest
from archive_obsolete_moon_builds import eligible


class CleanupScopeTests(unittest.TestCase):
    def test_obsolete_renderer_folders_only(self):
        for name in ['Pokemon_Moon_Rendering_v1', 'Pokemon_Moon_Rendering_v28',
                     'Pokemon_Moon_Performance_v30', 'Pokemon_Moon_Performance_v31']:
            self.assertTrue(eligible(name), name)

    def test_protected_folders(self):
        for name in ['Pokemon_Moon_Rendering_v14','Pokemon_Moon_Rendering_v29',
                     'Pokemon_Moon_Rendering_v32','Pokemon_Moon_Rendering_v33','Pokemon_Moon','nebby','oot3dre',
                     'Pokemon_Moon_Performance_v1','Pokemon_Moon_Performance_v2',
                     'Pokopia','Pokemon_Moon_HardwareDiag_v1']:
            self.assertFalse(eligible(name), name)

    def test_no_path_or_prefix_matching(self):
        for name in ['../Pokemon_Moon_Rendering_v1','Pokemon_Moon_Rendering_v1/save',
                     '/switch/Pokemon_Moon_Rendering_v1','Pokemon_Moon_Rendering_v1.bak']:
            self.assertFalse(eligible(name), name)


if __name__ == '__main__':
    unittest.main()
