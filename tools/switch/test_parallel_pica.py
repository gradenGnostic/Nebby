from pathlib import Path
import subprocess
import tempfile
import unittest
from build_moon import ROOT

INCLUDES=['platform/switch/frontend',
          'workspace/tools/external/triaevum/tools/oot3d/native_game_runtime',
          'workspace/tools/external/triaevum/tools/oot3d/native_pica_frontend',
          'build/switch/pica/_deps/json-src/include']


class ParallelPicaTests(unittest.TestCase):
    def test_owned_worker_ordering_budget_and_shutdown(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary=Path(tmp)/'worker'
            subprocess.run(['c++','-std=c++20','-O2','-pthread','-Wall','-Wextra','-Werror',
                            *['-I'+i for i in INCLUDES],'tools/switch/test_render_worker.cpp',
                            '-o',str(binary)],cwd=ROOT,check=True)
            subprocess.run([str(binary)],check=True,timeout=30)

    def test_integration_is_separate_and_cannot_borrow_guest_memory_async(self):
        source=(ROOT/'platform/switch/frontend/moon_deko_frontend.cpp').read_text()
        start=source.index('    void flushCaptured()')
        end=source.index('    void shutdown()',start)
        owned=source[start:end]
        self.assertIn('std::move(captured)',owned)
        self.assertIn('[this,owned]',owned)
        self.assertNotIn('context',owned)
        self.assertNotIn('read(',owned)
        transfer=source[source.index('extern "C" bool moon_triaevum_display_transfer'):source.index('extern "C" void moon_triaevum_memory_fill')]
        self.assertIn('return gRuntime.gpu([&]',transfer)
        self.assertIn('gRuntime.flushCaptured();',source)
        build=(ROOT/'tools/switch/build_single_screen.py').read_text()
        self.assertIn("'parallel-pica-v44' if parallel else 'single-screen-v41'",build)
        main=(ROOT/'platform/switch/runtime/main.c').read_text()
        self.assertLess(main.index('moon_triaevum_shutdown();'),main.index('if (log_file) fclose(log_file);'))


if __name__=='__main__':unittest.main()
