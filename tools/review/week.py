"""Split a continuous seven-day Pannonia recording for offline day-by-day review."""
import argparse
import base64
from contextlib import ExitStack
import gzip
import json
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory

DAY = 86_400_000
PREROLL = 600_000
SIDES = {'nato': 'NATO', 'warsaw_pact': 'Warsaw Pact'}


def snapshot_key(kind, row, line):
    # Sensor closures retire an interval. Other tracks retain their latest state.
    if kind in ('k', 'l'):
        return ('k', row[3] if kind == 'k' else row[2])
    if kind == 'f':
        return ('f', 0)
    if kind == 'd':
        return (kind, row[1], line)
    return (kind, row[2])


def split(stream, writers):
    headers = {}
    changes = [{} for _ in range(7)]
    end = None
    for line in stream:
        if end is not None or not line.endswith(b'\n'):
            raise ValueError('Unexpected record after footer or truncated line')
        row = json.loads(line)
        kind = row[0]
        if kind == 'end':
            end = row[1]
            continue
        if kind in ('n', 'v'):
            headers[kind, row[1]] = line
            continue
        t = row[1]
        # Include pre-war decisions on day one and clip projections after the footer.
        if t > 7 * DAY:
            continue
        day = min(6, max(0, t // DAY))
        writers[day].write(line)
        if day and t == day * DAY:
            writers[day - 1].write(line)
        if day < 6 and t >= (day + 1) * DAY - PREROLL:
            writers[day + 1].write(line)
        # Each chapter starts with the state immediately before its preroll.
        dest = max(1, (t + PREROLL) // DAY + 1)
        if dest >= 7:
            continue
        if kind == 'e' and len(row) >= 6:
            # An aircraft that crosses the chapter boundary keeps its
            # latest load and original brief. Keep the ledger by variant.
            title = row[4]
            if title == 'ARM inventory':
                key = ('stock', row[5].split(' · ', 1)[0])
            elif title in ('Ground weapons remaining', 'Air weapons remaining', 'ARM briefing'):
                key = ('load', row[3], title)
            elif row[2] == 'sorties' and 'Anti-radar missiles ' in row[5]:
                key = ('load', row[3], 'departure')
            elif title == 'ARM station fired' or (row[2] == 'missiles' and len(row) > 12 and
                    row[10] == 'ARM' and row[12] and row[12][0] == 'launch'):
                key = ('load', row[3], line)
            else:
                continue
            if key not in changes[dest] or changes[dest][key][0] <= t:
                changes[dest][key] = (t, line)
            continue
        if kind not in 'klasbrfjqd':
            continue
        key = snapshot_key(kind, row, line)
        if kind == 'j' and b',"Filed",' in line:
            changes[dest]['filed', row[2]] = (t, line)
        before = changes[dest].get(key)
        if before is None or before[0] <= t:
            changes[dest][key] = (t, None if kind == 'l' else line)
    if end != 7 * DAY:
        raise ValueError('Expected a completed 168-hour recording')
    return headers, changes


def pack(path, output):
    folder = output / 'days'
    folder.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output) as scratch:
        temp = Path(scratch)
        chunks = [temp / f'{i}.gz' for i in range(7)]
        with ExitStack() as files:
            stream = files.enter_context(gzip.open(path, 'rb') if path.suffix == '.gz' else path.open('rb'))
            meta = json.loads(next(stream))
            if meta[:2] != ['m', 1] or meta[2] not in SIDES or meta[6] != 0:
                raise ValueError('Expected a v1 NATO or Warsaw Pact campaign from hour zero')
            side = meta[2]
            index = folder / (side + '.json')
            if index.exists() or any(folder.glob(side + '-*.js')):
                raise FileExistsError('Choose a fresh output for ' + side)
            writers = [files.enter_context(gzip.open(f, 'wb', compresslevel=1)) for f in chunks]
            headers, changes = split(stream, writers)
        carry = {}
        entries = []
        for i, chunk in enumerate(chunks):
            meta[6] = i * DAY
            for key, (_, line) in changes[i].items():
                if line is None:
                    carry.pop(key, None)
                else:
                    carry[key] = line
            changes[i].clear()
            blob = temp / 'chapter.gz'
            with gzip.open(blob, 'wb', compresslevel=3) as dest, gzip.open(chunk, 'rb') as src:
                dest.write(json.dumps(meta, separators=(',', ':')).encode() + b'\n')
                dest.writelines(headers.values())
                for key, line in carry.items():
                    if key[0] == 'load' and json.loads(line)[1] < i * DAY - 12 * 3600000:
                        continue
                    if key[0] != 'filed' or carry.get(('j', key[1])) != line:
                        dest.write(line)
                shutil.copyfileobj(src, dest)
                dest.write(f'["end",{(i+1)*DAY}]\n'.encode())
            name = f'{side}-{i+1}.js'
            with blob.open('rb') as src, (temp / name).open('wb') as dest:
                dest.write(b'document.currentScript.week="')
                while data := src.read(3 * 262144):
                    dest.write(base64.b64encode(data))
                dest.write(b'";\n')
                src.seek(-8, 2)
                crc = '%08x' % int.from_bytes(src.read(4), 'little')
            entries.append([f'{SIDES[side]} · {i*24}–{(i+1)*24} h', dict(file='days/' + name, crc=crc)])
        for page in temp.glob('*.js'):
            page.rename(folder / page.name)
        index.write_text(json.dumps(entries), encoding='utf8')
        print(index)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', type=Path, nargs='+')
    parser.add_argument('-o', '--output', type=Path, required=True)
    args = parser.parse_args()
    for log in args.logs:
        pack(log, args.output)
