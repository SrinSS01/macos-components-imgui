#!/usr/bin/env python3
"""Compare PNG trees by exact relative path, recording missing and invalid cases."""
import argparse
import json
from pathlib import Path

from compare import compare


def suite(native, candidates, reports, stems=None):
    if not native.is_dir():
        raise ValueError(f'No reference directory at {native}')
    keys = sorted(p.relative_to(native).with_suffix('').as_posix() for p in native.rglob('*.png'))
    records = {}
    for name in stems or keys:
        if name not in keys:
            records[name] = dict(status='missing reference', passed=False)
            continue
        source = native / (name + '.png')
        target = candidates / (name + '.png')
        if not target.is_file():
            records[name] = dict(status='missing candidate', passed=False)
            continue
        try:
            metrics = compare(source, target, reports / name)
            records[name] = {k:v for k,v in metrics.items() if k not in ('reference','candidate')}
            records[name]['passed'] = not metrics['blockers'] and all(metrics['gates'].values())
        except (OSError, ValueError, TypeError, KeyError) as error:
            records[name] = dict(status='invalid', error=str(error), passed=False)
    if not records:
        raise ValueError('no captures selected')
    result = dict(reference_count=len(keys), selected_count=len(records),
                  passed_count=sum(r['passed'] for r in records.values()), cases=records)
    reports.mkdir(exist_ok=True,parents=True)
    (reports / 'summary.json').write_text(json.dumps(result, indent=2,allow_nan=False)+'\n')
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('native','candidates','reports'):
        parser.add_argument(name,type=Path)
    parser.add_argument('--only',nargs='+',help='relative stems, e.g. button dark/menu')
    parser.add_argument('--gate',action='store_true',help='exit 1 on missing or failed cases')
    options = parser.parse_args()
    result = suite(options.native,options.candidates,options.reports,options.only)
    for name,case in result['cases'].items():
        print(name,case['status'],case.get('ssim',''),case.get('error',''))
    print(f"{result['passed_count']}/{result['selected_count']} static cases passed")
    if options.gate and result['passed_count'] != result['selected_count']:
        raise SystemExit(1)
