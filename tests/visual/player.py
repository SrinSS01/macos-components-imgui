"""Replay the WebKit calibration shots without image alignment or cropping."""
from pathlib import Path
import argparse
import json
import subprocess
import sys
import tempfile
import shutil

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tools' / 'visual-diff'))
from compare import compare


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('showcase', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    refs = root / 'reference/measurements/player/webkit/856'
    for state, shot in [('poster', 'paused'), ('paused', 'afterPause'), ('playing', 'playing')]:
        directory = args.output / state
        directory.mkdir(exist_ok=True, parents=True)
        candidate = directory / 'vulkan.png'
        run = subprocess.run([str(args.showcase.resolve()), '--player-reference', state,
                              '--output', str(candidate)], capture_output=True, text=True,
                             check=True, timeout=45)
        if 'VUID-' in run.stdout + run.stderr:
            raise RuntimeError(run.stdout + run.stderr)
        record = json.loads((refs / (shot+'.json')).read_text())
        assert record['os'] == 'Version 26.5.2 (Build 25F84)'
        assert record['video']['paused'] == (state != 'playing')
        assert abs(record['video']['position'] - (36.293030495 if state == 'playing' else 36)) < .001
        # Keep the original capture and metadata immutable. Describe the
        # known difference between a decoded movie and a flat input swatch.
        fields = dict(component='videoControls', state=state, colorSpace='sRGB',
                      controlSize='automatic', frame=[0, 0, 856, 480])
        model = dict(**fields, targetBuild='25F84', active=True, appearance='dark',
                     width=856, height=480, scale=1, background='sRGB #46698D swatch',
                     increaseContrast=False, reduceMotion=False, reduceTransparency=False)
        candidate.with_suffix('.json').write_text(json.dumps(model, indent=2)+'\n')
        with tempfile.TemporaryDirectory() as temp:
            native = Path(temp) / (shot+'.png')
            shutil.copyfile(refs / native.name, native)
            record.update(**fields, osBuild='25F84', active=record['key'],
                          background='WebKit decoded H.264, source #406080')
            native.with_suffix('.json').write_text(json.dumps(record))
            result = compare(native, candidate, directory)
        print(state, result['ssim'], result['changed_pixels'], result['edge_max_px'],
              result['status'], result['blockers'])


if __name__ == '__main__':
    main()
