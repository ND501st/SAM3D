"""Every data file is UTF-8 read once: no text that was UTF-8 read as cp1252 and written again (Russian turned into
"Ð½Ð¸Ð¶Ðµ"; three task files and three missions had it, found 28 Nov 2026 when the relief's order said its area so).

    python -m pytest tools/test_data_encoding.py -q
"""
import os
import re

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'data')

# A lead byte of a two- or three-byte UTF-8 sequence read as cp1252 (Â-ô), then a continuation byte read the same way.
CONT = '\u0080-¿ŒœŠšŸŽžƒˆ˜–—‘-„†-•…‰‹›€™'
DOUBLE = re.compile('[Â-ô][' + CONT + ']')


def test_no_double_encoded_text_in_data():
    bad = []
    for d, _, files in os.walk(ROOT):
        for f in files:
            if not f.endswith('.json'):
                continue
            p = os.path.join(d, f)
            with open(p, 'rb') as fh:
                text = fh.read().decode('utf-8')
            hits = DOUBLE.findall(text)
            # Two in a row: a lone pair can be a real name (Czech, Hungarian); a Russian word double-encoded is a run.
            if len(re.findall('(?:' + DOUBLE.pattern + '){2,}', text)) > 0:
                bad.append(f'{os.path.relpath(p, ROOT)}: {len(hits)} pairs')
    assert not bad, 'double-encoded UTF-8 in: ' + '; '.join(bad)
