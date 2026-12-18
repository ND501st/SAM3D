"""Decode a Pannonia review code and optionally find its exact log in a viewer or folder."""
import argparse
import base64
import gzip
import json
import re
import sys
import zlib
from pathlib import Path


def decode(code):
    match = re.fullmatch(r'PCR1\.([0-9a-f]{8})\.(-?\d+)\.([\w-]+)', code.strip(), re.ASCII)
    if not match or len(code) > 65536:
        raise ValueError('Invalid or incomplete view code')
    fingerprint, time, payload = match.groups()
    view = json.loads(base64.urlsafe_b64decode(payload + '=' * (-len(payload) % 4)))
    if not isinstance(view, dict) or not isinstance(view.get('map'), list) or len(view['map']) != 4:
        raise ValueError('Invalid view settings')
    return fingerprint, int(time), view


def find_log(source, fingerprint):
    """Only inspect explicit, local paths. Never treat pasted names as paths or commands."""
    if source.is_dir():
        candidates = sorted(source.glob('*.samlog')) + sorted(source.glob('*.samlog.gz'))
        for candidate in candidates:
            result = find_log(candidate, fingerprint)
            if result:
                return result
        return None
    if source.suffix.lower() == '.html':
        with source.open('rb') as page:
            for line in page:
                if not line.startswith(b'<script>const geo=') or b', library=' not in line:
                    continue
                bundle = json.loads(line.split(b', library=', 1)[1].split(b';</script>', 1)[0])
                for label, data in bundle:
                    tail = base64.b64decode(data[-16:])
                    if tail[-8:-4][::-1].hex() == fingerprint:
                        raw = gzip.decompress(base64.b64decode(data))
                        if f'{zlib.crc32(raw):08x}' == fingerprint:
                            return label, raw
                break
    else:
        raw = source.read_bytes()
        if source.suffix.lower() == '.gz':
            raw = gzip.decompress(raw)
        if f'{zlib.crc32(raw):08x}' == fingerprint:
            return source.name, raw
    return None


def evidence(raw, time, view):
    """Last recorded samples and explicit joins. No deductions from range or silence."""
    if view.get('pov'):
        return {'note': 'Restricted picture. Restore in the viewer to apply report delays and visibility.'}
    ids = {s for s in (view.get('asset'), view.get('pin')) if s}
    parents, states, events, coverage, plots, fixes = {}, {}, [], [], {}, {}
    following, members = {}, set()
    for subject in list(ids):
        if '/shared/' in subject:
            ids.add(subject.split('/shared/')[0])
    end = None
    for line in raw.splitlines():
        if not line.strip():
            continue
        row = json.loads(line)
        if row[0] == 'n' and row[5] == 'member' and (row[1] in ids or row[6] in ids):
            members.add(row[1])
        if row[0] == 'n' and row[1] in ids and (row[2] == 'equipment' or row[5] == 'member'):
            parents[row[1]] = row[6]
    ids.update(parents.values())
    ids.update(members)
    if not ids:
        return {}
    for line in raw.splitlines():
        if not line.strip():
            continue
        row = json.loads(line)
        kind = row[0]
        if kind in ('t', 'end'):
            end = row[1]
        if kind == 'i' and row[3] in ids and row[4] in ids and row[1] <= time < row[2]:
            coverage.append(row)
        if kind in ('k', 'l') and row[1] <= time:
            key = row[3] if kind == 'k' else row[2]
            if key not in plots or row[1] >= plots[key][1]:
                plots[key] = row
        if kind == 's' and row[2] in members and row[1] > time:
            if row[2] not in following or row[1] < following[row[2]][1]:
                following[row[2]] = row
        if kind == 's' and row[2] in ids and row[1] <= time:
            if row[2] not in states or row[1] >= states[row[2]][1]:
                states[row[2]] = row
        if kind == 'e' and row[1] <= time and (row[3] in ids or row[6] in ids):
            events.append(row)
    if end is None or time > end:
        raise ValueError('Cursor outside the recording')
    for key, row in plots.items():
        if row[0] == 'k' and row[4] in ids and row[17] == 'local' and row[18] in ids:
            fixes[key] = row
    locations = {}
    for key in sorted(members & states.keys()):
        start = states[key]
        stop = following.get(key)
        pos = start[3:6]
        if stop and start[10] and stop[10] and start[6] not in ('Exited', 'Aborted', 'Lost', 'Destroyed'):
            share = (time - start[1]) / (stop[1] - start[1])
            pos = [a + (b - a) * share for a, b in zip(pos, stop[3:6])]
        locations[key] = {'east_north_agl_m': pos, 'status': start[6]}
    return {'flight_members': locations, 'last_samples': states, 'local_fixes_between_subjects': list(fixes.values()),
            'campaign_coverage_only': coverage, 'recent_related_events': sorted(events, key=lambda e: e[1])[-10:]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('code', nargs='?', help='PCR1 code, defaults to stdin')
    parser.add_argument('--source', type=Path, help='Viewer HTML, .samlog, .samlog.gz or folder containing logs')
    args = parser.parse_args()
    try:
        fingerprint, time, view = decode(args.code or sys.stdin.read())
        output = {'crc32': fingerprint, 'time_ms': time, 'view': view}
        if args.source:
            match = find_log(args.source, fingerprint)
            if not match:
                parser.error('No matching recording found')
            label, raw = match
            output.update(recording=label, evidence=evidence(raw, time, view))
        print(json.dumps(output, indent=2))
    except (OSError, ValueError, EOFError, TypeError, IndexError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
