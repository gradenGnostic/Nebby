import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("pe_stage", Path(__file__).with_name("stage-pe-dependencies.py"))
stage = importlib.util.module_from_spec(spec)
spec.loader.exec_module(stage)


class DependencyTests(unittest.TestCase):
    def test_system_names_are_narrow(self):
        for name in ("KERNEL32.dll", "api-ms-win-crt-runtime-l1-1-0.dll", "USER32.dll"):
            self.assertTrue(stage.is_system(name))
        for name in ("kernel32evil.dll", "SDL2.dll", "vulkan-1.dll", "libstdc++-6.dll"):
            self.assertFalse(stage.is_system(name))

    def test_closure_prefers_selected_sdk_and_breaks_cycles(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            sdk, old = root / "sdk", root / "old"
            sdk.mkdir(); old.mkdir()
            exe = old / "game.exe"
            for path in (exe, old / "runtime.dll", sdk / "runtime.dll", sdk / "other.dll"):
                path.touch()
            deps = {"game.exe": ["RUNTIME.dll", "kernel32.dll"],
                    "runtime.dll": ["other.dll"], "other.dll": ["runtime.dll"]}
            with patch.object(stage, "imports", side_effect=lambda p, _: deps[p.name]):
                selected = stage.resolve([exe], [sdk], Path("objdump"))
            self.assertEqual(selected["runtime.dll"], sdk / "runtime.dll")
            self.assertEqual(len(selected), 3)

    def test_missing_import_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            exe = Path(temp) / "game.exe"
            exe.touch()
            with patch.object(stage, "imports", return_value=["missing.dll"]):
                with self.assertRaisesRegex(RuntimeError, "unresolved dependency missing.dll"):
                    stage.resolve([exe], [], Path("objdump"))


if __name__ == "__main__":
    unittest.main()
