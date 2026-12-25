"""Validate a completed .samlog and summarise Pannonian aircraft losses independently of the viewer."""
import argparse
import collections
import contextlib
import csv
import gzip
import json
from pathlib import Path


SENSOR_COLUMNS = ('recording', 'observer_side', 'observer_id', 'observer_name', 'track', 'sensor',
                  'source', 'objective_subject_id', 'objective_subject_name', 'start_ms', 'first_identified_ms',
                  'last_observed_ms', 'end_ms', 'end_reason', 'samples', 'last_east_m', 'last_north_m',
                  'last_up_m', 'last_bearing_deg', 'last_detail')


def write_sensors(rows, path, names, intervals, end):
    for start, last, identified, count, stop, reason in sorted(intervals, key=lambda row: row[0][1]):
        observer, subject = start[18], start[4]
        rows.writerow([path.name, start[2], observer, names.get(observer, observer), start[3], start[19],
                       start[8], subject, names.get(subject, ''), start[1], identified, last[9],
                       end if stop is None else stop, reason, count, *last[11:14],
                       (last[20] / 1000) % 360 if len(last) == 21 else None, last[16]])


def audit(path, rows=None, sensors=None, aircraft=None, damage=None, duty=None, voice=None, recognition=None, vehicles=None):
    members, terminal = {}, {}
    positions = {}
    friendly, moving = {}, set()
    launches = collections.Counter()
    phases = collections.Counter()
    calls = collections.Counter()
    plot_age = collections.Counter()
    collapsed = 0
    fastest = 0.0
    last_launch = None
    layers = {}
    definitions = set()
    active = {}
    intelligence = collections.Counter()
    names, open_sensors, intervals = {}, {}, []

    def close_sensor(key, t, reason):
        if key in open_sensors:
            intervals.append((*open_sensors.pop(key), t, reason))
    observers = set()
    killed = set()
    hulls = {}
    hull_losses = {}
    equipment_last, marchers = {}, set()
    encounters, reactions = collections.Counter(), collections.Counter()
    aam_shots=collections.Counter()
    air_launches={}
    samples={}
    motion_times={}
    air_hits=set()
    air_deaths=set()
    battery_orders, contacts = collections.Counter(), collections.Counter()
    initial_hulls = 0
    hits = {}
    final = {}
    causes, fields, counts = (collections.Counter() for _ in range(3))
    with (gzip.open(path, 'rb') if path.suffix == '.gz' else path.open('rb')) as stream:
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
                names[value[1]] = value[4]
                layers[value[1]] = value[2]
                if value[1].startswith('gv/') and value[2] == 'vehicles':
                    hulls[value[1]] = (value[3], value[5], value[6], None)
                if value[2] == 'air' and value[5] == 'member':
                    members[value[1]] = value[6]
            elif key == 'a':
                if len(value) not in (7,9) or not all(isinstance(x,(float,int)) for x in value[3:]) or value[1]<=samples.get(value[2],-1):
                    raise ValueError(f'line {n} has invalid air motion')
                if len(value)==9 and not (value[8]>0 and 0<=value[7]<=value[8]):
                    raise ValueError(f'line {n} has invalid aircraft fuel')
                samples[value[2]]=value[1]
                if value[2].startswith(('surface/','arm/')):
                    continue
                if value[2].startswith('aam/'):
                    shot=air_launches.get(value[2])
                    if not shot or shot[0]>=value[1]:
                        raise ValueError(f'line {n} has an unlaunched missile sample')
                else:
                    motion_times[value[2]]=value[1]
            elif key == 's':
                if value[2] not in definitions or len(value) != 11:
                    raise ValueError(f'line {n} has an invalid track')
                if layers.get(value[2]) == 'equipment' and 'Formation position' in value[8]:
                    part = value[2]
                    if value[10]:
                        prev = equipment_last.get(part)
                        if prev and prev[10] and prev[1] < value[1] and prev[3:5] != value[3:5]:
                            marchers.add(part)
                    equipment_last[part] = value
                if value[2] in hulls:
                    side, model, owner, last = hulls[value[2]]
                    if last and (last[0] > value[1] or last[1] == 'Destroyed'):
                        raise ValueError(f'line {n} reverses time or updates a wreck {value[2]}')
                    if last is None and value[1] == header[6]:
                        initial_hulls += 1
                    hulls[value[2]] = (side, model, owner, (value[1], value[6], *value[3:6]))
                    if vehicles is not None:
                        vehicles.writerow([path.stem, value[1], value[2], side, model, owner, *value[3:9]])
                if value[2] in members:
                    key = value[2]
                    # A waypoint and adjudication can share one millisecond.
                    # Match the viewer's last state at that time, including terminal losses.
                    positions[key, value[1]] = value
                    if value[6] == 'Lost':
                        if key in terminal:
                            raise ValueError(f'{key} was lost twice')
                        terminal[key] = value[1]

                if value[2].startswith('tail/'):
                    final[value[2]] = value[6]
                    previous = friendly.get(value[2])
                    if value[10] and previous and previous[10] and previous[3:6] != value[3:6]:
                        if previous[1] < value[1]:
                            moving.add(value[2])
                            distance = ((previous[3]-value[3])**2+(previous[4]-value[4])**2)**.5
                            fastest = max(fastest, 1000*distance/(value[1]-previous[1]))
                        elif previous[1] == value[1] and 'Assigned leg' in previous[8]:
                            collapsed += 1
                    friendly[value[2]] = value
            elif key == 'e':
                if len(value) not in (11, 12, 13):
                    raise ValueError(f'line {n} has an invalid event')
                if value[2]=='missiles' and value[10]=='AAM' and len(value)==13 and value[12][0]!='pass':
                    data=value[12]
                    if data[0]=='launch':
                        if data[9] in air_launches or data[9] in samples:
                            raise ValueError(f'line {n} repeats an air weapon ID')
                        air_launches[data[9]]=(value[1],value[3],value[6],data[7])
                        aam_shots[data[7]]+=1
                        # Both endpoints can belong to the home fleet in a friendly engagement.
                        for participant in (value[3], value[6]):
                            if participant not in members and not (participant.startswith('tail/') and layers.get(participant) == 'fleet'):
                                raise ValueError(f'line {n} has no aircraft definition for {participant}')
                        if value[3] == value[6]:
                            raise ValueError(f'line {n} targets the shooter')
                    else:
                        shot=air_launches.pop(data[9],None)
                        if not shot or shot[0]>=value[1] or shot[1:]!=(value[3],value[6],data[7]):
                            raise ValueError(f'line {n} has an unmatched air weapon')
                        if data[12]=='lethal':
                            air_hits.add((value[1],value[3],value[6]))
                if value[2]=='missiles' and value[10]=='AAM' and len(value)==13 and value[12][0]=='pass':
                    aam_shots[value[12][7]]+=1
                    if value[4].endswith(' · lethal'):
                        air_hits.add((value[1],value[3],value[6]))
                if value[2]=='kills' and value[10]=='air combat' and ('/member/' in value[6] or value[6].startswith('tail/')):
                    air_deaths.add((value[1],value[6],value[3]))
                if value[2]=='weapons' and value[10]=='gun' and value[4].endswith(' · lethal'):
                    air_hits.add((value[1],value[3],value[6]))
                if value[2]=='sorties' and value[3].startswith('raid/'):
                    if value[4]=='Air encounter':
                        group=value[3].split('/')[1]
                        encounters[group]+=1
                    elif value[4] in ('Monitor','Evade','Investigate','Defend','Contact faded'):
                        reactions[value[4]]+=1
                if value[4] == 'Battery orders':
                    battery_orders[value[3]] += 1
                if value[2] == 'sorties' and value[3].startswith('tail/'):
                    for phase in ('Investigate', 'Intercept', 'Resume', 'Break off'):
                        if f' · {phase} · ' in value[4]:
                            contacts[phase] += 1
                if len(value) == 13:
                    path_data = value[12]
                    if (value[11] is not None or value[2] != 'missiles' or
                            not path_data or len(path_data) not in {'pass': (8,), 'launch': (9, 13, 14), 'end': (13, 14)}.get(path_data[0], ()) or
                            (len(path_data) == 9 and (not isinstance(path_data[8], int) or path_data[8] < value[1])) or
                            not all(isinstance(v, (float, int)) for v in path_data[1:7])):
                        raise ValueError(f'line {n} has an invalid weapon path')
                if len(value) == 12:
                    src, dst, listener, duration = value[11]
                    if any(len(ep) != 4 for ep in [src, dst, listener]) or duration < 0:
                        raise ValueError(f'line {n} has invalid endpoints')
                category = value[2]
                if category in ('operations','sightings') and value[4] in (
                        'Misidentification', 'Identification corrected', 'Uncertain CAS · Engage',
                        'Uncertain CAS · Hold', 'Friendly fire · CAS', 'Ground support · CAS'):
                    intelligence[value[4]] += 1
                    if recognition:
                        recognition.writerow([path.name,value[1],value[3],value[6],value[4],value[5],*value[7:10]])
                if category in ('radio', 'intercepts') and len(value) == 12:
                    if voice:
                        voice.writerow([path.name, value[1], category, value[3], value[6], listener[0],
                                        value[4], value[5], *src[1:], *dst[1:], *listener[1:]])
                    if value[4].startswith('No copy · '):
                        calls['missed'] += 1
                    if value[4].startswith('Voice intercept · '):
                        calls['intercepted'] += 1
                        if '[broken]' in value[5]:
                            calls['partial'] += 1
                if category == 'radio' and value[4].startswith(('Automated plot · ', 'Manual board · ',
                        'Voice · vector', 'Command link · vector', 'Air liaison · ', 'Flight lead · ')):
                    calls[value[4]] += 1
                if category == 'sorties' and value[3].startswith('tail/'):
                    parts = value[4].split(' · ')
                    if len(parts)>1:
                        phases[parts[1]] += 1
                    if duty:
                        duty.writerow([path.name,value[1],value[3],names.get(value[3],''),value[4],value[6],*value[7:10],value[5]])
                    if len(parts)>1 and (parts[1] in ('Takeoff','Lift') or 'Strategic estimate' in value[5]):
                        launches[parts[0]] += 1
                        last_launch = max(last_launch or 0, value[1])
                if category == 'damage':
                    if value[4].startswith('Hit · '):
                        hits[value[3]] = value
                        if value[5].endswith(' → 0%'):
                            category = 'impacts'
                    elif value[4].startswith('Damage · '):
                        category = 'condition'
                    elif value[4].startswith('Strike · '):
                        category = 'reports'
                counts[category] += 1
                if damage and category == 'damage':
                    subject = value[3]
                    if value[5].startswith('Flight member '):
                        subject += '/member/' + value[5].splitlines()[0].split()[-1]
                    damage.writerow([path.name, value[1], subject, names.get(subject, ''), layers.get(subject, ''),
                                     value[6], value[4], value[5]])
                if value[2] != 'kills':
                    continue
                if value[3] in hulls:
                    if value[3] in hull_losses:
                        raise ValueError(f'line {n} repeats ground vehicle loss {value[3]}')
                    hull_losses[value[3]] = (value[1], 'Destroyed', *value[7:10])
                if rows:
                    hit = hits.pop(value[3], None)
                    when = value[1]
                    if (value[10] == 'asset' and hit and hit[6] and hit[6] == value[6] and hit[1] < when
                            and hit[5].endswith(' → 0%') and hit[5] in value[5]):
                        when = hit[1]
                    unit = value[3]
                    if value[5].startswith('Flight member '):
                        unit += '/member/' + value[5].splitlines()[0].split()[-1]
                    rows.writerow([path.name, when / 1000, unit, value[4], value[10], value[6], value[5]])
                if value[3].startswith('tail/'):
                    if value[3] in killed:
                        raise ValueError(f'line {n} counts an aircraft twice')
                    killed.add(value[3])
                    causes[value[10]] += 1
                    if 'parking' in value[10]:
                        fields[value[6]] += 1
            elif key == 'k':
                if (len(value) not in (19, 20, 21) or value[2] not in ('own', 'enemy') or value[6] not in ('own', 'enemy', 'scene')
                        or value[17] not in ('local', 'staff', 'desk') or value[1] < value[9]
                        or not (all(v is None for v in value[11:14]) or all(isinstance(v, (float, int)) for v in value[11:14]))):
                    raise ValueError(f'line {n} has an invalid awareness report')
                if len(value) >= 20:
                    sensor = value[19]
                    if (sensor not in ('search', 'height', 'echo', 'track', 'optic', 'eye', 'rwr') or value[17] != 'local'
                            or not value[18] or (len(value) == 21) != (value[11] is None)
                            or len(value) == 21 and (not isinstance(value[20], int) or abs(value[20]) > 360000)):
                        raise ValueError(f'line {n} has invalid sensor metadata')
                    if sensor == 'rwr':
                        if len(value)!=21 or value[6]!='scene' or value[10] not in ('Search','Lock','Guidance'):
                            raise ValueError(f'line {n} leaks a position or has an invalid radar warning')
                        if value[8].startswith('SPO-') and (value[10]=='Guidance' or not value[16].endswith(' · Radar')):
                            raise ValueError(f'line {n} exceeds receiver capabilities')
                        intelligence['rwr_'+value[10]]+=1
                    intelligence[sensor + '_samples'] += 1
                if value[10] == 'Visual report':
                    intelligence['visual_relays'] += 1
                if len(value) >= 20 and value[19] == 'eye' and value[16].startswith('Visual · '):
                    source = 'pilot' if value[18].startswith('tail/') else 'ground'
                    intelligence[source + '_' + value[10].lower() + '_samples'] += 1
                if value[10] == 'Vector received':
                    plot_age[(value[1] - value[9]) / 1000] += 1
                owner = (value[2], value[17], value[18])
                if active.get(value[3], owner) != owner:
                    raise ValueError(f'line {n} changes a contact owner')
                if sensors:
                    serial = value[3]
                    entry = open_sensors.get(serial)
                    if entry and (len(value) == 19 or entry[0][19] != value[19] or entry[0][4] != value[4]):
                        close_sensor(serial, value[1], 'plot updated')
                    if len(value) >= 20:
                        first, _, identified, count = open_sensors.get(serial, (value, value, None, 0))
                        if identified is None and value[10] == 'Identified':
                            identified = value[1]
                        open_sensors[serial] = (first, value, identified, count + 1)
                active[value[3]] = owner
                intelligence[f'{value[2]}_{value[17]}'] += 1
                if value[18]:
                    observers.add(value[18])
            elif key == 'l':
                if len(value) != 3 or value[2] not in active:
                    raise ValueError(f'line {n} drops a missing contact')
                active.pop(value[2])
                close_sensor(value[2], value[1], 'contact ended')
                intelligence['dropped'] += 1
            elif key == 'i':
                if len(value) != 11 or value[1] > value[2]:
                    raise ValueError(f'line {n} has invalid coverage')
                observers.add(value[4])
                intelligence['coverage_segments'] += 1
            elif key in ('v', 'b', 'q', 'd'):
                if len(value) != dict(v=6, b=5, q=7, d=6)[key]:
                    raise ValueError(f'line {n} has malformed {key} data')
                if key == 'q':
                    intelligence['observations'] += 1
            elif key == 'j':
                if len(value)!=6 or not value[5] or any(len(pt)!=3 for pt in value[5]):
                    raise ValueError(f'line {n} has malformed navigation data')
            elif key not in ('f', 'r', 't'):
                raise ValueError(f'line {n} has unknown type {key}')
    for unit, last in motion_times.items():
        if unit not in definitions or (unit in terminal and last>terminal[unit]):
            raise ValueError(f'{unit} has undefined or post-loss air motion')
    for (unit, t), sample in sorted(positions.items(), key=lambda item: (item[0][1], item[0][0])):
        if unit in terminal and (t > terminal[unit] or (t == terminal[unit] and sample[6] != 'Lost')):
            raise ValueError(f'{unit} has position after loss')
        if aircraft:
            aircraft.writerow([path.name, t, members[unit], unit, names[unit], *sample[3:7], sample[8]])
    if end is None:
        raise ValueError('Unfinished recording. The viewer can recover it to the last complete step.')
    if sensors:
        for serial in list(open_sensors):
            close_sensor(serial, None, 'open at recording end')
        write_sensors(sensors, path, names, intervals, end)
    # A resumed session may begin with a fleet that already has casualties.
    lost = {k for k, status in final.items() if status == 'Lost'}
    if not killed <= lost or (header[6] == 0 and killed != lost):
        raise ValueError('Loss ledger and final fleet disagree')
    wrecks = {k: last for k, (_, _, _, last) in hulls.items() if last and last[1] == 'Destroyed'}
    for vehicle, entry in hull_losses.items():
        if wrecks.get(vehicle) != entry:
            raise ValueError(f'{vehicle} loss time or position disagrees with wreck')
    if header[6] == 0 and hull_losses.keys() != wrecks.keys():
        raise ValueError('Ground vehicle loss ledger and final roster disagree')
    if not air_deaths <= air_hits:
        raise ValueError(f'Missing lethal air engagement for {next(iter(air_deaths-air_hits))}')
    return dict(motion_tracks=len(samples),pending_aams=len(air_launches),aam_shots=aam_shots, air_encounters=sum(encounters.values()), repeat_packages=sum(v>1 for v in encounters.values()),
                most_encounters=max(encounters.values(),default=0), opponent_reactions=reactions,
                battery_orders=battery_orders, flight_reactions=contacts,
                moving_equipment=len(marchers), moving_sites=sorted({equipment_last[k][9] for k in marchers}),
                initial_vehicles=initial_hulls, tracked_vehicles=len(hulls), vehicle_losses=len(hull_losses),
                recording=path.name, elapsed_h=(end - header[6]) / 3600000, events=counts,
                fastest_fleet_leg_mps=round(fastest,3), last_fleet_launch_ms=last_launch,
                air_ground_calls=calls, vector_age_seconds=plot_age,
                moving_pannonian_tails=len(moving), pannonian_dispatches=launches, duty_phases=phases, collapsed_legs=collapsed,
                tracked_aircraft=len(members), member_positions=len(positions), member_losses=len(terminal),
                aircraft_lost=len(killed), causes=causes, parked_by_field=fields,
                awareness=intelligence, reporting_observers=len(observers))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', nargs='+', type=Path)
    parser.add_argument('--csv', type=Path, help='Optional output for every loss, including infrastructure')
    parser.add_argument('--sensors', type=Path, help='Optional objective CSV of local sensor contact intervals')
    parser.add_argument('--aircraft', type=Path, help='Individual campaign flight tracks and positions (objective)')
    parser.add_argument('--damage', type=Path, help='Non-terminal damage events, separate from losses')
    parser.add_argument('--duty', type=Path, help='Pannonian sortie event log by roster tail')
    parser.add_argument('--voice', type=Path, help='Objective transmissions and intercepted words with separate endpoints')
    parser.add_argument('--vehicles', type=Path, help='Ground vehicle positions, condition and supply history')
    parser.add_argument('--recognition', type=Path, help='Objective identification errors, uncertain decisions and support effects')
    args = parser.parse_args()
    reserved = {p.resolve() for p in args.logs}
    for output in (args.csv, args.sensors, args.aircraft, args.damage, args.duty, args.voice, args.recognition, args.vehicles):
        if not output:
            continue
        if output.suffix.lower() != '.csv' or output.resolve() in reserved:
            parser.error('Choose separate .csv outputs')
        reserved.add(output.resolve())
    with contextlib.ExitStack() as files:
        def writer(path, header):
            if path is None:
                return None
            stream = files.enter_context(path.open('w', newline='', encoding='utf-8-sig'))
            rows = csv.writer(stream)
            rows.writerow(header)
            return rows

        losses = writer(args.csv, ['recording', 'elapsed_s', 'unit', 'description', 'cause', 'related', 'evidence'])
        contacts = writer(args.sensors, SENSOR_COLUMNS)
        damage = writer(args.damage, ['recording', 'elapsed_ms', 'subject', 'name', 'layer', 'source', 'event', 'evidence'])
        aircraft = writer(args.aircraft, ['recording', 'elapsed_ms', 'flight_id', 'aircraft_id', 'name',
                                          'east_m', 'north_m', 'agl_m', 'state', 'detail'])
        duty = writer(args.duty, ['recording','elapsed_ms','tail','aircraft','event','related','east_m',
                                  'north_m','up_m','details'])
        voice = writer(args.voice, ['recording','elapsed_ms','event','from','to','listener','title','message',
                                    'source_e','source_n','source_z','destination_e','destination_n','destination_z',
                                    'listener_e','listener_n','listener_z'])
        recognition = writer(args.recognition, ['recording','elapsed_ms','observer','objective_subject','event',
                                                'details','east_m','north_m','height_m'])
        vehicles = writer(args.vehicles, ['recording','elapsed_ms','vehicle','side','type','parent',
                                          'east_m','north_m','height_m','condition','health_per_mille','details'])
        for path in args.logs:
            print(json.dumps(audit(path, losses, contacts, aircraft, damage, duty, voice, recognition, vehicles), ensure_ascii=False))


if __name__ == '__main__':
    main()
