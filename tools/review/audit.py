"""Validate a completed .samlog and summarise Pannonian aircraft losses independently of the viewer."""
import argparse
import collections
import csv
import json
from pathlib import Path


def audit(path, rows=None):
    definitions = set()
    killed = set()
    final = {}
    causes, fields, counts = (collections.Counter() for _ in range(3))
    with path.open('rb') as stream:
        header = json.loads(next(stream))
        if header[:2] != ['m', 1]:
            raise ValueError(f'{path} has no review v1 header')
        end = None
        for n, line in enumerate(stream, start=2):
            value = json.loads(line)
            key = value[0]
            if end is not None:
                raise ValueError(f'{path} has records after the footer')
            if key == 'end':
                end = value[1]
            elif key == 'n':
                if value[1] in definitions:
                    raise ValueError(f'line {n} repeats a definition')
                definitions.add(value[1])
            elif key == 's':
                if value[2] not in definitions or len(value) != 11:
                    raise ValueError(f'line {n} has an invalid track')
                if value[2].startswith('tail/'):
                    final[value[2]] = value[6]
            elif key == 'e':
                if len(value) not in (11, 12):
                    raise ValueError(f'line {n} has an invalid event')
                if len(value) == 12:
                    src, dst, listener, duration = value[11]
                    if any(len(ep) != 4 for ep in [src, dst, listener]) or duration < 0:
                        raise ValueError(f'line {n} has invalid endpoints')
                counts[value[2]] += 1
                if value[2] != 'kills':
                    continue
                if rows:
                    rows.writerow([path.name, value[1] / 1000, value[3], value[4], value[10], value[6], value[5]])
                if value[3].startswith('tail/'):
                    if value[3] in killed:
                        raise ValueError(f'line {n} counts an aircraft twice')
                    killed.add(value[3])
                    causes[value[10]] += 1
                    if 'parking' in value[10]:
                        fields[value[6]] += 1
            elif key not in ('f', 'r', 't'):
                raise ValueError(f'line {n} has unknown type {key}')
    if end is None:
        raise ValueError('Unfinished recording. The viewer can recover it to the last complete step.')
    # A resumed session may begin with a fleet that already has casualties.
    lost = {k for k, status in final.items() if status == 'Lost'}
    if not killed <= lost or (header[6] == 0 and killed != lost):
        raise ValueError('Loss ledger and final fleet disagree')
    return dict(recording=path.name, elapsed_h=(end - header[6]) / 3600000, events=counts,
                aircraft_lost=len(killed), causes=causes, parked_by_field=fields)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', nargs='+', type=Path)
    parser.add_argument('--csv', type=Path, help='Optional output for every loss, including infrastructure')
    args = parser.parse_args()
    if args.csv and (args.csv.suffix.lower() != '.csv' or args.csv.resolve() in [p.resolve() for p in args.logs]):
        parser.error('Choose a separate .csv file')
    stream = args.csv.open('w', newline='', encoding='utf-8-sig') if args.csv else None
    try:
        writer = csv.writer(stream) if stream else None
        if writer:
            writer.writerow(['recording', 'elapsed_s', 'unit', 'description', 'cause', 'related', 'evidence'])
        for path in args.logs:
            result = audit(path, writer)
            print(json.dumps(result, ensure_ascii=False))
    finally:
        if stream:
            stream.close()


if __name__ == '__main__':
    main()
