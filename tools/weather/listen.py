"""Verify monitor output, then write the local listening study beside the WAVs."""
from array import array
from pathlib import Path
import json
import math
import sys
import wave

OUT = Path(__file__).resolve().parents[2] / 'out' / 'Pannonia-Sound'
RATE = 24000
NAMES = ['wind', 'storm', 'shelter', 'woodland', 'river', 'drive', 'distant', 'synthetic']


def read(name):
    duration = 18 if name == "distant" else 14
    with wave.open(str(OUT / (name+'.wav'))) as sound:
        assert sound.getframerate() == RATE and sound.getnchannels() == sound.getsampwidth() == 2
        assert sound.getnframes() == RATE * duration
        pcm = array('h', sound.readframes(RATE * duration))
    if sys.byteorder == 'big':
        pcm.byteswap()
    assert len(pcm) == RATE * duration * 2
    assert 0 < max(map(abs, pcm)) < 32000
    return pcm[::2], pcm[1::2]


def power(xs):
    return sum(v*v for v in xs) / len(xs)


def difference(channels, a, b):
    left, right = (power(ch[a*RATE:b*RATE]) for ch in channels)
    return 10 * math.log10(left / right)


def brightness(channels, a, b):
    # Adjacent-sample changes emphasise the sharper part of the spectrum.
    l, r = channels
    x = l[a*RATE:b*RATE] + r[a*RATE:b*RATE]
    return sum((u-v)**2 for u,v in zip(x,x[1:])) / sum(v*v for v in x)


def study():
    waves = {}
    for name in NAMES:
        tracks = read(name)
        if name == 'wind':
            assert difference(tracks, 3, 6) < -3 and difference(tracks, 10, 13) > 3
        if name == 'shelter':
            assert brightness(tracks, 5, 9) < min(brightness(tracks, 1, 3), brightness(tracks, 11, 13)) * .25
        if name == 'distant':
            assert difference(tracks, 3, 8) < -3
        if name in ('storm', 'synthetic'):
            assert difference(tracks, 5, 6) > 2
        if name == 'river':
            assert difference(tracks, 0, 14) > 5
        if name == 'drive':
            assert difference(tracks, 3, 5) > difference(tracks, 9, 11) + 1
        if name == 'synthetic':
            for before, after in zip(tracks, read('storm')):
                assert before[:5*RATE] == after[:5*RATE]
                assert before[5*RATE:] != after[5*RATE:]
        step = len(tracks[0]) // 300
        # One consistent compressed amplitude scale, leaving the PCM unaltered.
        waves[name] = [[round(63 * (max(map(abs, ch[x:x+step])) / 32768.)**.46)
                        for x in range(0, len(ch), step)] for ch in tracks]
        assert all(len(w) == 300 for w in waves[name])
    template = Path(__file__).with_suffix('.html').read_text(encoding='utf8')
    if not (OUT.parent / 'Pannonia-Weather.html').exists():
        template = template.replace('<a href="../Pannonia-Weather.html">Weather gallery</a>', '')
    (OUT/'index.html').write_text(template.replace('__WAVEFORMS__', json.dumps(waves)), encoding='utf8')
    print('Verified all eight stereo scenes and built the listening study.')


if __name__ == '__main__':
    study()
