#!/usr/bin/env python3
import json
import unittest
import tempfile
from pathlib import Path
from pokopia_optimizations import generated_optimization
from pokopia_perf import parse_report
class ReportTests(unittest.TestCase):
    def test_staging_totals_become_window_deltas(self):
        text='''perf: frame 60: interval avg 20.0 ms ab 0/60; world 40.0 s
mem: staging at frame 60: 100 reused, 20 created, 2 cached buffers 1.0 MiB; totals since startup
perf: frame 120: interval avg 20.0 ms ab 0/60; world 65.0 s
mem: staging at frame 120: 160 reused, 26 created, 3 cached buffers 2.0 MiB; totals since startup
'''
        report=parse_report(text,60)
        self.assertAlmostEqual(report['staging']['reused_per_s'],50)
        self.assertAlmostEqual(report['staging']['created_per_s'],5)
        self.assertEqual(report['staging']['cached_mib_max'],2)
    def test_frame_counters_are_not_seconds(self):
        text='''[host] perf: frame 120: interval avg 33.333333 ms ab 0/60; world 65.0 s
[host] perf: frame 120: texture re-uploads 120 (240.0 MiB, 40.00 ms)
[host] perf: frame 120: texture cache: 24000 hits, 120 misses, 0 uploads, 120 re-uploads, 0 evictions, 512.0 MiB resident
'''
        report=parse_report(text,60)
        self.assertAlmostEqual(report['textures']['reuploads_per_s'],60,places=5)
        self.assertAlmostEqual(report['textures']['reuploaded_mib_per_s'],120,places=5)
    def test_no_samples_is_not_zero_cost(self):
        report=parse_report('',60)
        self.assertIsNone(report['textures']['reuploads_per_s'])
        self.assertIsNone(report['textures']['resident_mib_max'])
        self.assertIsNone(report['sampled_memory']['max_rss_mib'])
    def test_mirror_frame_weights_and_missing_counter(self):
        text='''perf: frame 60: interval avg 20.0 ms ab 0/60; world 65.0 s
mem: mirror frame 60: pools 3; per frame: submits 11.00, syncs 5.0, upload 14.675 MiB in 13.0 ranges, tracking cpu 0.3 ms
perf: frame 120: interval avg 40.0 ms ab 0/60; world 67.0 s
mem: mirror frame 120: pools 3; per frame: submits 9.00, syncs 3.0, upload 10.675 MiB in 11.0 ranges, tracking cpu 0.1 ms
'''
        report=parse_report(text,60)
        self.assertAlmostEqual(report['gpu_memory']['mirror_upload_mib_per_frame'],12.675)
        self.assertAlmostEqual(report['gpu_memory']['submits_per_frame'],10)
        self.assertIsNone(report['textures']['reuploads_per_s'])
    def test_exact_percentiles_and_startup_filter(self):
        data={'window':'60 s','frames':200,'p99_ms':1500,'tail_1pct_fps':0.4}
        text='perf-report-json: '+json.dumps(data)
        self.assertEqual(parse_report(text)['frame_windows'][0],data)
        self.assertEqual(parse_report(text)['counter_sample_frames'],0)
class ManifestTests(unittest.TestCase):
    def test_selective_compiler_override_leaves_other_units_and_android_alone(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp)
            (root/'optimization.json').write_text(json.dumps({'format':1,'linux':{'generated':{'main_0136.c':'-O2'}}}))
            self.assertEqual(generated_optimization(root,'linux',Path('main_0136.c')),'-O2')
            self.assertIsNone(generated_optimization(root,'linux',Path('main_0001.c')))
            self.assertIsNone(generated_optimization(root,'android',Path('main_0136.c')))
            (root/'optimization.json').write_text(json.dumps({'format':1,'linux':{'generated':{'main_0136.c':'-ffast-math'}}}))
            with self.assertRaises(RuntimeError):generated_optimization(root,'linux',Path('main_0136.c'))
if __name__=='__main__':unittest.main()
