"""Validate independent radar identities, role coverage, cue timing and group reports."""
from collections import Counter
from pathlib import Path
import json
import sys


def audit(path):
    roles, sensors, searches, heights, board, dead = {}, {}, {}, {}, {}, {}
    detections, counts = Counter(), Counter()
    checks = set()
    for line in path.open(encoding="utf8"):
        if not line.startswith(('["k",', '["n",', '["s",', '["end",')):
            continue
        r = json.loads(line)
        if r[0] == 'n':
            if r[2] == 'equipment':
                sensors[r[1]] = r[5]
            if r[2] == 'air':
                roles[r[1]] = r[5]
        elif r[0] == 's' and r[6] in ('Lost','Disabled'):
            dead[r[2]] = r[1]
        elif r[0]=='s' and r[6]=='In position':
            dead.pop(r[2],None)
        elif r[0] == 'k':
            when, target, source, stage = r[1], r[4], r[8], r[10]
            if stage in ('Radar plot','Height fix'):
                assert source == r[18] and r[17]=='local' and r[9] == when
                assert when <= dead.get(source, when), (source, when)
                key = source, target
                if stage == 'Radar plot':
                    assert sensors[source] in ('p14','p15','p18') and r[19]=='search' and r[13]==0
                    searches[key]=when
                    if r[7]=='Friendly return':
                        counts['IFF']+=1
                    else:
                        assert '/member/' in target
                        detections[roles[target.split('/member/')[0]]]+=1
                    if source.startswith('rc_hradec/') and when<=7729029 and when>=7709029:
                        checks.add((sensors[source],target))
                else:
                    assert sensors[source]=='prv11' and r[19]=='height' and r[13]>0
                    cue=r[16].split('cue ')[1].splitlines()[0]
                    assert cue.split('/')[0]==source.split('/')[0]
                    assert (cue,target) in searches and when-searches[cue,target]>=0
                    assert when-heights.get(source,-6000)>=6000
                    heights[source]=when
                counts[stage]+=1
            elif stage=='Board update':
                assert r[9] > board.get(target,-1) and r[9] < when
                board[target]=r[9]
                counts[stage]+=1
        elif r[0]=='end':
            assert r[1]==86400000
            counts['closed']+=1
    assert counts['closed']==1
    if path.name=='radar-nato.samlog':
        for model in ('p14','p18'):
            for flight in (1,2):
                for slot in (1,2):
                    assert (model,f'raid/19/{flight}/member/{slot}') in checks
    print(path.name, dict(counts), dict(detections))


if __name__ == '__main__':
    for filename in sys.argv[1:]:
        audit(Path(filename))
