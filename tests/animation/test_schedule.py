"""No-GPU checks for motion batch generation and sidecar assembly."""
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools/capture'))
import switch


class Schedule(unittest.TestCase):
    def test_all_prefixes(self):
        with tempfile.TemporaryDirectory(prefix='MacUI switch ') as d:
            folder = Path(d).resolve()
            with patch('switch.subprocess.run') as run:
                switch.batch('showcase', switch.RATES, folder, .8)
            manifest = folder / 'switch.tsv'
            run.assert_called_once_with(['showcase', '--batch', str(manifest)],
                                        check=True, timeout=900)
            rows = manifest.read_text().splitlines()
            for rate in switch.RATES:
                times = switch.times(rate, .8)
                self.assertLess(times[0], 0)
                self.assertEqual(times[1], 0)
                self.assertLess(times[-2], .8)
                self.assertGreaterEqual(times[-1], .8)
                expected = [f'motion/{rate}\t{i+1}\t{folder / rate / f"{i:04d}.png"}'
                            for i in range(len(times))]
                self.assertEqual(rows[:len(times)], expected)
                del rows[:len(times)]
            self.assertEqual(rows, [])

    def test_variable_intervals(self):
        t = switch.times('variable', .8)
        for i, (a, b) in enumerate(zip(t[1:], t[2:])):
            self.assertAlmostEqual(b-a, 1/(30, 120, 75, 60, 90)[i % 5])

    def test_reject_changed_conditions_or_wrong_clock(self):
        for bad in ({'scale': 2}, {'seconds': .01}):
            with tempfile.TemporaryDirectory() as directory:
                folder = Path(directory)
                for i, t in enumerate(switch.times('60', .1)):
                    sample = dict(scale=1, seconds=t)
                    if i == 3:
                        sample.update(bad)
                    (folder / f'{i:04d}.json').write_text(json.dumps(sample))
                with self.assertRaises(ValueError):
                    switch.collect('60', folder, .1)
                self.assertFalse((folder / 'frames.json').exists())


if __name__ == '__main__':
    unittest.main()
