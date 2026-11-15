#!/usr/bin/env python3
"""Host-side format/privacy regression tests; no game data required."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

from validate_nro import validate_elf, validate_nro
from stage_moon import stage
from analyze_save_reads import analyze as analyze_save_reads, fnv
from build_services import gsp_trigger_trace
from adapt_moon_queue import adapt as adapt_moon_queue
from analyze_render_probes import analyze as analyze_render_probes

ROOT = Path(__file__).resolve().parents[2]


class PerformanceBuildTests(unittest.TestCase):
    def test_switch_sink_disables_unused_parser_history(self):
        source = (ROOT / "platform/switch/frontend/moon_deko_frontend.cpp").read_text()
        self.assertIn("frontend.SetDiagnosticHistoryEnabled(false);", source)
        self.assertIn("sink.drain = [this] { drainDraws(); };", source)

    def test_gpu_alias_has_no_cpu_waits_or_readbacks(self):
        source = (ROOT / "platform/switch/pica/include/nebby_depth_alias_impl.h").read_text()
        for forbidden in ["WaitIdle(", "dkCmdBufCopyImageToBuffer(", "dkFenceWait("]:
            self.assertNotIn(forbidden, source)
        self.assertIn("DkDsSource_Stencil", source)
        self.assertIn('MakeBlock(alias.bytes,DkMemBlockFlags_GpuCached|DkMemBlockFlags_Image,', source)
        self.assertIn("DkBlitFlag_FlipY", source)
        self.assertIn("nebbyAliases.size()>=16", source)
        self.assertIn("NebbyQuarantineFree(resources,alias.slot)", source)
        self.assertIn("NebbyQuarantineDestroy(alias.memory)", source)

    def test_outline_debug_toggle_is_exact_and_capture_derived(self):
        header = (ROOT / 'platform/switch/pica/include/nebby_moon_outlines.h').read_text()
        impl = (ROOT / 'platform/switch/pica/include/nebby_moon_outlines_impl.h').read_text()
        generated = (ROOT / 'build/switch/pica/generated/gfx_deko3d_pica_draw.cpp')
        # Two observed fragment keys, not a generic black/outline heuristic.
        self.assertIn('0xcb5198a0bf887a70ULL', header)
        self.assertIn('0xbe7cf77078bb260cULL', header)
        for guard in ['s.depthTest', 's.depthWrite', 's.stencil', 's.width!=256',
                      's.height!=512', 's.textures!=3', 's.exactStencilTextures',
                      's.edgeShader', 's.mask!=15']:
            self.assertIn(guard, header)
        self.assertIn('MoonOutlineToggle(value)', impl)
        self.assertIn('disabled && pass!=MoonOutlinePass::None', impl)
        main = (ROOT / 'platform/switch/runtime/main.c').read_text()
        self.assertIn('explicit environment > on-device file > build default', main)
        self.assertIn('outline_env_set', main)
        self.assertIn('setenv("MOON_DISABLE_OUTLINES",disable_outlines', main)
        if generated.exists():
            source = generated.read_text()
            self.assertIn('const bool skipMoonOutline=Deko3d::NebbyTraceMoonOutline(draw);', source)
            self.assertIn('if(skipMoonOutline) {', source)
            self.assertIn('++mCounters.PicaDrawsSkipped;', source)
            # Lighting/material draws remain present; the skip is local to one
            # prepared draw rather than disabling PICA draws wholesale.
            self.assertIn('res.FragmentUniforms', source)

    def test_outline_trace_accepts_captured_state_and_rejects_widening(self):
        from analyze_outline_traces import analyze
        base = (
            'MOON_OUTLINE_CONFIG MOON_DISABLE_OUTLINES=1 scope=two-captured-stencil-edge-passes\n'
            'MOON_OUTLINE_TRACE pass={pass_name} count=1 match=1 action=skip '
            'vs=60db53680ed914ad fs={fs} target=18000000 depth=18300000 '
            'size=256x512 fmt=0/3 topology=0 indexed=1 vertices=6 color_mask=15 depth_test=0 '
            'depth_write=0 stencil=0 stencil_ref=0 stencil_masks=0/0 blend=1 '
            'ops=0/0 factors={factors} textures=3 stencil_textures=1 shader_edge=1\n'
        )
        text = (base.format(pass_name='edge-alpha-mask', fs='cb5198a0bf887a70',
                            factors='0/1/1/0') +
                base.format(pass_name='edge-composite', fs='be7cf77078bb260c',
                            factors='0/14/8/0'))
        result = analyze(text)
        self.assertTrue(result['ok'], result['problems'])
        self.assertEqual(len(result['passes']), 2)
        bad = text.replace('factors=0/1/1/0', 'factors=0/2/1/0')
        self.assertFalse(analyze(bad)['ok'])
        disabled = text.replace('MOON_DISABLE_OUTLINES=1', 'MOON_DISABLE_OUTLINES=0')
        self.assertFalse(analyze(disabled)['ok'])

    def test_outline_ab_comparison_reports_black_and_detail(self):
        from PIL import Image
        import numpy as np
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)
            before = np.zeros((72, 128, 3), dtype=np.uint8)
            before[:, :64] = 220
            after = np.zeros((72, 128, 3), dtype=np.uint8)
            after[:, :96] = 220
            Image.fromarray(before).save(p / 'before.png')
            Image.fromarray(after).save(p / 'after.png')
            out = p / 'out'
            result = subprocess.run([
                'python3', str(ROOT / 'tools/switch/compare_outline_ab.py'),
                str(p / 'before.png'), str(p / 'after.png'),
                '--before-panels', 'none', '--after-panels', 'none',
                '--output', str(out)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            values = json.loads((out / 'comparison.json').read_text())
            whole = values['regions']['whole_frame_excluding_union_panels']
            self.assertEqual(whole['before']['black_fraction_luma_le_8'], 0.5)
            self.assertEqual(whole['after']['black_fraction_luma_le_8'], 0.25)
            self.assertTrue((out / 'side-by-side.png').is_file())

    def test_outline_toggle_requires_performance_mode(self):
        result = subprocess.run([
            'python3', str(ROOT / 'tools/switch/build_switch_runtime.py'),
            '--disable-outlines'], capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn('--disable-outlines requires --performance', result.stderr)

    def test_no_cull_diagnostic_is_opt_in_and_local_to_rasterizer(self):
        generated = ROOT / 'build/switch/pica/generated/gfx_deko3d_pica_draw.cpp'
        if generated.exists():
            source = generated.read_text()
            self.assertIn('std::getenv("MOON_DISABLE_CULLING")', source)
            self.assertIn('rasterizer.cullMode = DkFace_None;', source)
            # It must not skip draws or alter geometry submission.
            self.assertNotIn('#define MOON_DISABLE_CULLING', source)
        main = (ROOT / 'platform/switch/runtime/main.c').read_text()
        self.assertIn('MOON_DISABLE_CULLING', main)
        self.assertIn('diagnostic-both-faces', main)

    def test_stage_previews_are_opt_in_without_brightness_adjustment(self):
        source = (ROOT / 'platform/switch/pica/include/nebby_depth_alias_impl.h').read_text()
        self.assertIn('std::getenv("NEBBY_MOON_RENDER_STAGES")!=nullptr', source)
        self.assertIn('nebbyPreviewFrame!=device.Frame()', source)
        shader = (ROOT / 'platform/switch/shaders/stage_preview.frag').read_text()
        self.assertIn('value.rrr:value.rgb', shader)
        for forbidden in ['pow(', 'exp(', 'value.rgb *', 'value.rgb +']:
            self.assertNotIn(forbidden, shader)


    def test_adapter_forwards_immutable_texture_identities(self):
        source = (ROOT / "platform/switch/frontend/moon_deko_frontend.cpp").read_text()
        for field in ["native_content_hash = t.NativeContentHash;",
                      "native_content_hash_available = t.NativeContentHashAvailable ? 1 : 0;",
                      "native_base_level_content_hash = t.NativeBaseLevelContentHash;",
                      "native_base_level_content_hash_available = t.NativeBaseLevelContentHashAvailable ? 1 : 0;"]:
            self.assertIn(field, source)

    def test_probe_requires_performance_mode(self):
        result = subprocess.run([
            "python3", str(ROOT / "tools/switch/build_switch_runtime.py"),
            "--render-probe"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn("--render-probe requires --performance", result.stderr)

    def test_packed_render_probe_layout(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)
            f = bytearray(6112)
            struct.pack_into("<4f", f, 2080, 1, .5, .25, 0)
            (p / "draw-001.fragment-packed").write_bytes(f)
            (p / "draw-001.vertex-packed").write_bytes(bytes(1616))
            (p / "draw-001.frag").write_text("pica_diffuse_sum")
            (p / "draw-001.texture-0").write_bytes(b"\xff" * 64)
            draw = analyze_render_probes(p)["draws"][0]
            self.assertEqual(draw["global_ambient"], [1, .5, .25, 0])
            self.assertTrue(draw["lighting_shader"])
            self.assertTrue(draw["textures"][0]["all_ff"])
            (p / "draw-001.vertex-packed").write_bytes(bytes(1604))
            with self.assertRaises(ValueError):
                analyze_render_probes(p)

    def test_queue_adaptation_refuses_unreviewed_structure(self):
        with self.assertRaises(AssertionError):
            adapt_moon_queue("// unrelated source must not be silently adapted")

    def test_queue_validation_cleared_before_owner_replacement(self):
        source = ROOT / "workspace/tools/external/triaevum/tools/oot3d/native_game_runtime/oot3d_native_pica_submission.cpp"
        generated = adapt_moon_queue(source.read_text())
        self.assertIn("nebbyValidated.Clear();\n            auto sourceBytes =", generated)
        self.assertIn("mTextureSnapshotCache, key,", generated)
        self.assertIn("64U << 20, 256", generated)
        self.assertIn("mGeometrySnapshotCache, key, entry.Bytes->size(), 64U << 20", generated)
        self.assertIn("e.SourceBytes ? e.SourceBytes->size() : 0", generated)

    def test_performance_rejects_unoptimized_rust(self):
        result = subprocess.run([
            "python3", str(ROOT / "tools/switch/build_switch_runtime.py"),
            "--performance", "--rust-profile", "dev"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn("requires --rust-profile release", result.stderr)

    def test_diagnostic_and_performance_are_exclusive(self):
        result = subprocess.run([
            "python3", str(ROOT / "tools/switch/build_switch_runtime.py"),
            "--performance", "--diagnostics"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn("not allowed with argument", result.stderr)

    def test_gsp_optimization_preserves_submit_and_failure_traces(self):
        donor = '''bool CtrGspService::TriggerCommandQueue() {
    if (!mBackend->SubmitCommand(command, list)) return false;
    return true;
}
'''
        generated = gsp_trigger_trace(donor)
        self.assertIn('performance && !trace && std::strcmp(what, "submit") == 0) return;', generated)
        self.assertIn('NebbyTriggerTrace("stage1", 0, 0); return false;', generated)
        self.assertEqual(generated.count('mBackend->SubmitCommand(command, list)'), 1)
        self.assertIn('return true;', generated)


class SaveReadTests(unittest.TestCase):
    def record(self, data=b"test", offset=0, returned=4, status=0):
        return ('NATIVE_SAVE_READ path="savedata/0004000000175E00/main" '
                f'handle=00000001 offset={offset} requested=4 bounded=4 '
                f'returned={returned} status={status} dst=12340000 fnv={fnv(data):016x}')

    def test_known_fnv(self):
        self.assertEqual(fnv(b"hello"), 0xa430d84680aabd0b)

    def test_matching_read(self):
        self.assertTrue(analyze_save_reads(self.record(offset=2), b"00test")[0]["matches"])

    def test_bad_reads(self):
        for log, reference in [(self.record(), b"fail"),
                               (self.record(status=1), b"test"),
                               (self.record(returned=5), b"test"),
                               (self.record(), b"tes")]:
            with self.subTest(log=log, reference=reference):
                self.assertFalse(analyze_save_reads(log, reference)[0]["matches"])

    def test_no_diagnostics_is_not_success(self):
        with self.assertRaises(ValueError):
            analyze_save_reads("old log without read diagnostics", b"test")


class FormatTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.path = Path(self.tmp.name) / "image"

    def nro(self):
        data = bytearray(0x3000)
        data[0x10:0x14] = b"NRO0"
        struct.pack_into("<III", data, 0x14, 0, len(data), 0)
        for i in range(3):
            struct.pack_into("<II", data, 0x20 + 8 * i, i * 0x1000, 0x1000)
        return data

    def elf(self):
        data = bytearray(0x200)
        data[:6] = b"\x7fELF\x02\x01"
        struct.pack_into("<H", data, 18, 183)
        struct.pack_into("<Q", data, 32, 64)
        struct.pack_into("<HH", data, 54, 56, 1)
        struct.pack_into("<IIQQQQ", data, 64, 1, 5, 0, 0, 0, len(data))
        return data

    def test_valid_nro(self):
        self.path.write_bytes(self.nro())
        self.assertEqual(validate_nro(self.path)["size"], 0x3000)

    def test_truncated_nro(self):
        self.path.write_bytes(self.nro()[:-1])
        with self.assertRaises(ValueError):
            validate_nro(self.path)

    def test_overlapping_nro(self):
        data = self.nro()
        struct.pack_into("<I", data, 0x28, 0)
        self.path.write_bytes(data)
        with self.assertRaises(ValueError):
            validate_nro(self.path)

    def test_invalid_asset_extent_rejected(self):
        data = self.nro() + bytearray(0x38)
        data[0x3000:0x3004] = b"ASET"
        struct.pack_into("<QQ", data, 0x3008, 0x38, 1234)
        self.path.write_bytes(data)
        with self.assertRaisesRegex(ValueError, "asset extent"):
            validate_nro(self.path)

    def test_valid_aarch64(self):
        self.path.write_bytes(self.elf())
        self.assertEqual(validate_elf(self.path)["machine"], "AArch64")

    def test_x86_rejected(self):
        data = self.elf()
        struct.pack_into("<H", data, 18, 62)
        self.path.write_bytes(data)
        with self.assertRaises(ValueError):
            validate_elf(self.path)

    def test_android_interpreter_rejected(self):
        data = self.elf()
        struct.pack_into("<I", data, 64, 3)
        self.path.write_bytes(data)
        with self.assertRaises(ValueError):
            validate_elf(self.path)

    def test_dynamic_dependency_rejected(self):
        data = self.elf()
        struct.pack_into("<IIQQQQ", data, 64, 2, 4, 0x100, 0, 0, 32)
        struct.pack_into("<qq", data, 0x100, 1, 42)
        self.path.write_bytes(data)
        with self.assertRaises(ValueError):
            validate_elf(self.path)

    def test_private_outputs_ignored(self):
        paths = ["build/switch/assets/pokemon_moon/text.bin", "build/switch/logs/game.log",
                 "build/switch/generated/code000.c", "platform/switch/cache/moon.dksh",
                 "build/switch/pokemon_moon.nro", "build/switch/sdk/bin/tool"]
        result = subprocess.run(["git", "check-ignore", *paths], cwd=ROOT, capture_output=True, text=True)
        self.assertEqual(set(result.stdout.splitlines()), set(paths))


class StagingTests(unittest.TestCase):
    """Synthetic NCCH metadata and invented bytes, never commercial game code."""
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.cxi = self.root / "synthetic.cxi"
        self.profile = self.root / "profile.json"
        self.code = bytes((i * 7) & 255 for i in range(8196))
        image = bytearray(0xA00 + len(self.code))
        image[0x100:0x104] = b"NCCH"
        struct.pack_into("<Q", image, 0x118, 0x1234)
        image[0x18F] = 4  # decrypted
        struct.pack_into("<I", image, 0x1A0, 4)  # ExeFS at 0x800
        for at, address in [(0x210, 0x100000), (0x220, 0x101000), (0x230, 0x102000)]:
            struct.pack_into("<III", image, at, address, 1, 4)
        struct.pack_into("<I", image, 0x21C, 0x4000)
        image[0x800:0x808] = b".code\0\0\0"
        struct.pack_into("<II", image, 0x808, 0, len(self.code))
        image[0xA00:] = self.code
        self.cxi.write_bytes(image)
        self.profile.write_text(json.dumps(dict(program_id="0000000000001234", stack_top=0x10000000,
            code_sha256=hashlib.sha256(self.code).hexdigest())))

    def test_stage_validated_synthetic_image(self):
        output = self.root / "assets"
        stage(self.cxi, self.profile, output)
        self.assertEqual((output / "code.bin").read_bytes(), self.code)
        data = (output / "segments.bin").read_bytes()
        self.assertEqual(data[:8], b"NBYMOON1")
        self.assertEqual(len(data), 72 + 4 * 24)
        self.assertEqual(struct.unpack_from("<I", data, 24)[0], 0x100000)
        self.assertEqual(struct.unpack_from("<I", data, 72 + 24 + 8)[0], 4096)
        self.assertFalse((output / "savedata").exists())

    def test_wrong_program_id_rejected(self):
        profile = json.loads(self.profile.read_text())
        profile["program_id"] = "0000000000001235"
        self.profile.write_text(json.dumps(profile))
        output = self.root / "assets"
        with self.assertRaisesRegex(ValueError, "program ID"):
            stage(self.cxi, self.profile, output)
        self.assertFalse(output.exists())

    def test_wrong_hash_rejected(self):
        profile = json.loads(self.profile.read_text())
        profile["code_sha256"] = "0" * 64
        self.profile.write_text(json.dumps(profile))
        with self.assertRaisesRegex(ValueError, "SHA256"):
            stage(self.cxi, self.profile, self.root / "assets")

    def test_overlapping_segments_rejected(self):
        image = bytearray(self.cxi.read_bytes())
        struct.pack_into("<I", image, 0x220, 0x100000)
        self.cxi.write_bytes(image)
        with self.assertRaisesRegex(ValueError, "overlapping"):
            stage(self.cxi, self.profile, self.root / "assets")


if __name__ == "__main__":
    unittest.main()
