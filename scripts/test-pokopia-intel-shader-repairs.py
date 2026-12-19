import importlib.util
from pathlib import Path
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('repairs', Path(__file__).with_name('pokopia_intel_shader_repairs.py'))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class RepairTests(unittest.TestCase):
    def test_apply_and_idempotence(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            header = root / 'third_party/eglantine/shader_recompiler/frontend/ampere/lower_to_maxwell.h'
            header.parent.mkdir(parents=True)
            header.write_text('\n'.join(old for old, new in module.REPLACEMENTS))
            module.apply(root)
            repaired = header.read_text()
            self.assertIn('half ? 0x100000ffU : 0xffU', repaired)
            self.assertIn('insn.Bits(60, 1) ? 3U : 2U', repaired)
            self.assertIn('op != 0x305', repaired)
            self.assertIn('offset < -(1 << 19) || offset >= (1 << 19)', repaired)
            self.assertIn('if (multisample) copy(254, source_b);', repaired)
            self.assertIn('u64{multisample ? 6U', repaired)
            self.assertIn('case 0x619:', repaired)
            self.assertIn('!(relocation.call && relocation.target == active_entry)', repaired)
            self.assertIn('c.reg = 252;', repaired)
            self.assertIn('u64{0x7fff7fffU}', repaired)
            self.assertIn('store && insn.words[2] == 0x00100600U', repaired)
            self.assertIn('!store && insn.words[2] == 0x00300600U', repaired)
            self.assertIn('u64{short_load} << 44', repaired)
            self.assertIn('u64{short_access ? 3U : 4U}', repaired)
            module.apply(root)
            self.assertEqual(header.read_text(), repaired)

    def test_partial_repairs_and_late_drift(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            header = root / 'third_party/eglantine/shader_recompiler/frontend/ampere/lower_to_maxwell.h'
            header.parent.mkdir(parents=True)
            # Existing F2I-only overlays must receive the remaining repairs.
            partial = '\n'.join(new if index < 3 else old
                                for index, (old, new) in enumerate(module.REPLACEMENTS))
            header.write_text(partial)
            module.apply(root)
            repaired = header.read_text()
            module.apply(root)
            self.assertEqual(header.read_text(), repaired)
            # Failure at the final replacement must not write earlier changes.
            drift = partial.replace(module.REPLACEMENTS[-1][0], 'upstream final repair changed')
            header.write_text(drift)
            with self.assertRaises(ValueError):
                module.apply(root)
            self.assertEqual(header.read_text(), drift)

    def test_ambiguous_replacements_fail_without_modifying(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            header = root / 'third_party/eglantine/shader_recompiler/frontend/ampere/lower_to_maxwell.h'
            header.parent.mkdir(parents=True)
            baseline = '\n'.join(old for old, new in module.REPLACEMENTS)
            for old, new in module.REPLACEMENTS:
                for duplicate in (old, new + '\n' + new, new):
                    with self.subTest(anchor=old[:50], duplicate=duplicate[:50]):
                        ambiguous = baseline + '\n' + duplicate
                        header.write_text(ambiguous)
                        with self.assertRaises(ValueError):
                            module.apply(root)
                        self.assertEqual(header.read_text(), ambiguous)

    def test_unknown_source_fails_without_modifying(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            header = root / 'third_party/eglantine/shader_recompiler/frontend/ampere/lower_to_maxwell.h'
            header.parent.mkdir(parents=True)
            header.write_text('unexpected upstream revision')
            with self.assertRaises(ValueError):
                module.apply(root)
            self.assertEqual(header.read_text(), 'unexpected upstream revision')


if __name__ == '__main__':
    unittest.main()
