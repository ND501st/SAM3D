// node tools/review/ground.cjs "Pannonia Review.html" (first two runs are full ground campaigns)
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const assert=require('node:assert/strict');
(async()=>{
 const b=await chromium.launch({channel:'chrome',headless:true});
 try{
  const p=await b.newPage({viewport:{width:1500,height:900}});
  const errors=[];
  p.on('pageerror',e=>{errors.push(e.message);console.error(e.message)});
  await p.goto(pathToFileURL(process.argv[2]).href);
  for(let i=0;i<2;i++){
   if(i)await p.selectOption('#runs',String(i));
   await p.waitForFunction(i=>$('intro').hidden&&log.index===i,i,{timeout:120000});
   if(await p.evaluate(()=>library[recording.index][0].startsWith('tasking-'))){
    console.log(await p.evaluate(()=>{
      const roles=[...$('ownRole').options].map(o=>o.value);
      const result={};
      for(const key of ['Reconnaissance','Diversions and decoys','CAP · Coverage gap','CAP · Reported activity']){
        if(!roles.includes(key))throw Error('Missing flight choice '+key);
        $('ownRole').value=key;$('ownFlight').click();
        result[key]=selected;
        if(key.startsWith('CAP'))continue;
        const panel=$('summary').querySelector('.tasking');
        if(!panel||!panel.querySelector('button'))throw Error('Missing orders '+selected);
        panel.querySelector('button').click();
        changeView('own');
        if($('summary').querySelector('.tasking'))throw Error('Leaked opposing orders');
        changeView('');
      }
      return result;
    }));
    continue;
   }
   if(await p.evaluate(()=>library[recording.index][0].startsWith('rwr-'))){
    console.log(await p.evaluate(()=>{
      const departures=log.events.filter(migDeparture);
      const ids=new Set(departures.map(e=>e[3]));
      if(!ids.has(selected)||!$('summary').querySelector('.rwr button'))throw Error('Missing MiG-23 warning '+selected);
      const id=selected, instant=now;
      const line=sensorLines.find(l=>l.k==='rwr'&&l.source.id===id);
      if(!line?.bearing||line.s[3]!=null)throw Error('Expected bearing only');
      changeView(id);inspect(id);seek(instant,true);
      const panel=$('summary').querySelector('.rwr');
      if(!panel?.textContent.includes('SPO-10')||panel.querySelector('button'))throw Error('Missing or unmasked pilot display');
      if(!sensorLines.some(l=>l.k==='rwr'&&l.bearing&&l.source.id===id))throw Error('Missing pilot sector');
      const local=log.sensors.filter(p=>p.states[0][11][19]==='rwr');
      if(!local.length||local.some(p=>p.states.some(s=>s[11][4]||s[3]!=null)))throw Error('Leaked emitter');
      disabled.add('sense/rwr');seek(instant,true);
      if(sensorLines.some(l=>l.k==='rwr')||$('summary').querySelector('.rwr'))throw Error('RWR filter');
      disabled.delete('sense/rwr');
      changeView('');seek(0,true);inspect(id);
      if($('summary').querySelector('.rwr'))throw Error('Warning before takeoff');
      $('ownRole').value='MiG-23ML departures';$('ownFlight').click();
      if(now!==departures[0][1])throw Error('Departure navigation');
      $('ownRole').value='RWR warnings';$('ownFlight').click();
      if(!$('summary').querySelector('.rwr'))throw Error('Warning navigation');
      const sets=[...new Set(recording.sensors.filter(p=>p.states[0][11][19]==='rwr').map(p=>p.states[0][11][8]))];
      if(sets.some(key=>!catalog.warningArcs[key]))throw Error('Missing display width');
      const alarm=recording.sensors.find(p=>p.states[0][11][19]==='rwr'&&!p.states[0][11][4]);
      if(alarm){
        const at=alarm.states[0][1];
        seek(at,true);inspect(alarm.observer);seek(at,true);
        const label=()=>$('summary').querySelector('.rwr')?.textContent||'';
        if(!label().includes('false alarm'))throw Error('Unmarked objective false alarm');
        changeView(alarm.observer);inspect(alarm.observer);seek(at,true);
        if(!label()||label().includes('false alarm'))throw Error('Pilot knew alarm was false');
        changeView('');
      }
      const other=recording.sensors.find(p=>p.states[0][11][19]==='rwr'&&p.observer.startsWith('raid/')&&p.states[0][11][4]);
      if(!other)throw Error('Missing opposing receiver');
      seek(other.states[0][1],true);changeView(other.observer);inspect(other.observer);seek(now,true);
      if(!$('summary').querySelector('.rwr')||$('summary').querySelector('.rwr button'))throw Error('Opponent warning');
      changeView('');
      return {id,instant,departures:departures.length,tails:ids.size,sets};
    }));
    continue;
   }
   if(await p.evaluate(()=>library[recording.index][0].startsWith('merge-'))){
    console.log(await p.evaluate(()=>{
      const shots=recording.paths.filter(q=>q.family==='AAM');
      if(!shots.some(q=>q.source.startsWith('tail/'))||!shots.some(q=>q.source.includes('/member/')))
        throw Error('Missing return fire');
      if(shots.some(q=>!q.finish||q.start>=q.stop||!q.points))throw Error('Unmatched round');
      if(![...log.airEncounters.values()].some(group=>group.some((e,j)=>j&&e[1]-group[j-1][1]<90000)))
        throw Error('Missing independent encounters');
      for(const q of shots){
        const origin=sample(log.objects.get(q.source),q.start);
        if(!Number.isFinite(origin?.yaw)||Math.hypot(...q.from.map((v,k)=>v-origin[k+3]))>1)
          throw Error('Launch mismatch '+q.source+' '+q.start+' '+origin?.yaw);
        if(q.outcome==='lethal'){
          const target=sample(log.objects.get(q.target),q.stop);
          if(!target||!isDead(target)||Math.hypot(...q.to.map((v,k)=>v-target[k+3]))>1)
            throw Error('Loss mismatch '+q.target+' '+q.stop);
        }
      }
      const path=shots.find(q=>q.outcome==='lethal'&&q.points.length);
      inspectWeapon(path);seek((path.start+path.stop)/2,true);
      if(!weaponLines.some(hit=>hit.p===path))throw Error('Missing AAM path');
      for(const id of [path.source,path.target]){
        const o=log.objects.get(id),s=sample(o,path.start);
        if(!Number.isFinite(s?.yaw)||!o.motion)throw Error('Missing heading '+id);
        const expected=id===path.source?path.from:path.to;
        const t=id===path.source?path.start:path.stop;
        if(Math.hypot(...expected.map((x,k)=>x-sample(o,t)[k+3]))>1)throw Error('Endpoint mismatch '+id);
      }
      seek(path.stop,true);inspect(path.target);
      if(!isDead(sample(log.objects.get(path.target)))||!$('summary').querySelector('.weapon')?.textContent.includes('Recorded air engagement'))
        throw Error('Missing terminal event');
      seek(path.start,true);
      if(isDead(sample(log.objects.get(path.target))))throw Error('Loss backdated');
      inspect(path.source);
      if(!$('summary').textContent.includes('Track '))throw Error('No heading in inspector');
      changeView('own');
      if(weaponLines.length)throw Error('Path leaked into observer view');
      changeView('');
      return {shots:shots.length,source:path.source,target:path.target,start:path.start,stop:path.stop};
    }));
    continue;
   }
   if(await p.evaluate(()=>library[recording.index][0].startsWith('relay-'))){
    console.log(await p.evaluate(()=>{
      const calls=recording.events.filter(isAirCall);
      const awacs=calls.filter(e=>e[4]==='AWACS warning');
      if(!!awacs.length!==library[recording.index][0].endsWith('nato'))throw Error('Period AWACS mismatch');
      const direct=calls.find(e=>e[4]==='Flight net'&&e[3].startsWith('raid/'));
      const relay=calls.find(e=>e[4]==='Ground control warning'&&e[5].includes('via '));
      const missed=calls.find(e=>e[4].startsWith('No copy')&&recording.observers.get(e[6])?.type==='pilot');
      const cross=calls.find(e=>e[4]==='Ground control warning'&&e[3].startsWith('post/')&&e[6].startsWith('raid/'));
      if(!cross)throw Error('No opposing controller relays');
      if(!direct||!relay||!missed)throw Error('Missing warning paths');
      for(const call of [direct,relay,cross,missed,...awacs.slice(0,1)]){
        const view=projection(call[6]);
        const heard=view.publicEvents.some(e=>e[1]===call[1]&&e[4].startsWith('Received')&&e[5].endsWith(call[5]));
        if(heard===call[4].startsWith('No copy'))throw Error('Voice reception does not match call');
      }
      const warning=[...recording.plots.values()].find(o=>o.states[0][6]==='Warning received');
      if(!warning)throw Error('No warning plot');
      const s=warning.states[0],a=s[11];
      if(a[6]!=='scene'||a[9]>=a[1]||a[19])throw Error('Warning promoted to sensor fix');
      seek(s[1],true);changeView(warning.observer);inspect(warning.observer);
      if(!$('summary').textContent.includes('Warning received'))throw Error('Missing warning in cockpit view');
      changeView('');
      if(!recording.events.some(e=>e[2]==='sorties'&&e[4].includes('Switch target')))throw Error('No target changes');
      return {awacs:awacs.length,direct:direct[3],via:relay[3],other:cross[3],recipient:warning.observer};
    }));
    continue;
   }
   const march=await p.evaluate(()=>{
    const battery=log.objects.get('osa_21');
    const vehicle=battery?.parts?.map(id=>log.objects.get(id)).find(o=>o.positioned&&o.role==='telar');
    if(!vehicle)return null; // older recording
    const i=vehicle.states.findIndex((s,n)=>s[10]&&vehicle.states[n+1]?.[10]&&vehicle.states[n+1][1]>s[1]);
    if(i<0)throw Error('Missing intermediate TELAR positions');
    const t=vehicle.states[i][1];
    seek(t,true);inspect(battery.id);
    const buttons=[...$('summary').querySelectorAll('.parts button')];
    const link=buttons.find(b=>b.textContent.startsWith(vehicle.name));
    if(!link)throw Error('Missing equipment control');
    link.click();
    if(!follow||selected!==vehicle.id||!$('summary').querySelector('.roadHistory select'))throw Error('TELAR follow failed');
    const start=sample(vehicle);
    seek(t+60000,true);
    const next=sample(vehicle);
    const distinct=new Set(battery.parts.map(k=>sample(log.objects.get(k)).slice(3,5).join(',')));
    seek(t,true);
    if(distinct.size<2||start[3]===next[3]&&start[4]===next[4]||start[3]!==sample(vehicle)[3])throw Error('Equipment motion mismatch');
    return {vehicle:vehicle.id,t,distinct:distinct.size};
   });
   console.log(march);
   console.log(await p.evaluate(()=>{
     if(!log.airEncounters)return 'Legacy recording';
     const path=recording.paths.find(q=>q.family==='AAM'&&q.start<q.stop&&q.outcome==='lethal');
     if(library[recording.index][0].startsWith('rounds-')&&!path)throw Error('No lethal AAM');
     if(path){
       inspectWeapon(path);seek(Math.round((path.start+path.stop)/2),true);
       if(!weaponLines.some(hit=>hit.p===path))throw Error('Missing AAM path');
       seek(path.stop,true);inspect(path.target);
       if(!$('summary').querySelector('.weapon'))throw Error('Missing AAM inspector');
     }
     const group=[...log.airEncounters.values()].find(a=>a.length>=2);
     if(!group)throw Error('No repeat encounters');
     showEvent(group[0]);
     const buttons=$('summary').querySelectorAll('.encounters button');
     if(buttons.length!==group.length)throw Error('Missing encounter history');
     buttons[1].click();
     if(now!==group[1][1])throw Error('Encounter navigation failed');
     return {first:group[0][5],second:group[1][5],time:now};
   }));
   const result=await p.evaluate(()=>{
    seek(log.m[6],true);
    inspect('force/mrd_9');
    const roster=log.hulls.get(selected);
    const tanks=roster.filter(o=>o.kind==='t55'&&sample(o));
    const tank=tanks[0];
    const select=[...$('summary').querySelectorAll('select')].find(s=>[...s.options].some(o=>o.value===tank.id));
    if(!select)throw Error('missing vehicle selector');
    select.value=tank.id;select.dispatchEvent(new Event('change'));
    const plotted=hits.some(h=>h.o?.id===tank.id)&&selected===tank.id;
    const lost=[...log.objects.values()].find(o=>o.id.startsWith('gv/')&&o.states.length>1&&isDead(o.states.at(-1)));
    const time=lost.states.at(-1)[1];
    inspect(lost.id);seek(time,true);
    const dead=isDead(sample(lost))&&$('summary').textContent.includes('Condition history');
    const kill=log.events.find(e=>e[2]==='kills'&&e[3]===lost.id);
    if(!kill||kill[1]!==time||lossGroup(kill)!=='hulls')throw Error('ground loss mismatch');
    seek(time-1,true);
    const rewound=!isDead(sample(lost));
    seek(log.end,true);
    const final=sample(lost);
    return {end:log.end,tanks:tanks.length,plotted,dead,rewound,stable:final[1]===time&&isDead(final),lost:lost.id};
   });
   console.log(result);
   assert.equal(result.tanks,156);
   assert(result.plotted&&result.dead&&result.rewound&&result.stable);
  }
  if(await p.evaluate(()=>fingerprints.includes('17dcab9a'))){
    console.log(await p.evaluate(async()=>{
      await loadRecording(fingerprints.indexOf('17dcab9a'));
      seek(7832377,true);inspect('tail/1');
      const a=sample(log.objects.get('tail/1')),b=sample(log.objects.get('raid/8/1'));
      const range=Math.hypot(a[3]-b[3],a[4]-b[4],a[5]-b[5]);
      if(Math.abs(range-5840)>3||a[5]!==4500||b[5]!==4500)throw Error('Original crossing mismatch');
      seek(26880000,true);inspect('tail/4');
      const mig=sample(log.objects.get('tail/4')),decoy=sample(log.objects.get('raid/3/4'));
      const pass=Math.hypot(mig[3]-decoy[3],mig[4]-decoy[4],mig[5]-decoy[5]);
      if(Math.abs(pass-412)>2)throw Error('Original decoy pass mismatch');
      return {range,pass};
    }));
  }
  if(await p.evaluate(()=>library.some(r=>r[0]==='contact-nato'))){
    console.log(await p.evaluate(async()=>{
      await loadRecording(library.findIndex(r=>r[0]==='contact-nato'));
      const panel=(t,id)=>{seek(t,true);inspect(id);return $('summary').textContent};
      if(!panel(6790000,'tail/41').includes('Search radar'))throw Error('No local radar return');
      if(!panel(7180000,'raid/2/3').includes('↓ 9.9 m/s'))throw Error('No descent');
      if(!panel(7230000,'tail/42').includes('estimated course'))throw Error('Missing search');
      if(!panel(7260000,'tail/42').includes('Reacquired'))throw Error('Missing reacquisition');
      if(!panel(25860000,'raid/14/5').includes('Possible contrail'))throw Error('Missing trail');
      if(!panel(26730000,'tail/4').includes('sector 2 · Contact'))throw Error('Lost the decoy acquisition');
      return 'Search, reacquisition, trail, descent, radar and decoy acquisition OK';
    }));
  }
  if(await p.evaluate(()=>library.some(r=>r[0]==='lookout-nato'))){
    console.log(await p.evaluate(async()=>{
      await loadRecording(library.findIndex(r=>r[0]==='lookout-nato'));
      seek(7280000,true);inspect('tail/1');
      const panel=$('summary').querySelector('.airContacts');
      if(!panel?.textContent.includes('Search radar'))throw Error('No pilot radar contact '+$('summary').textContent);
      const radar=panel.textContent;
      seek(7785000,true);inspect('tail/41');
      if(sample(log.objects.get('tail/41'))[6]!=='Return'||!$('summary').querySelector('.airContacts')?.textContent.includes('Search radar'))
        throw Error('Returning patrol missed its radar report');
      seek(7447000,true);inspect('raid/23/1');
      const climb=$('summary').querySelector('.position')?.textContent;
      if(!climb?.includes('↑ 25.0 m/s'))throw Error('Missing altitude trend '+climb);
      return {radar,climb};
    }));
  }
  if(await p.evaluate(()=>library[0]?.[0].startsWith('tasking-'))){
   const extra=await p.evaluate(()=>library.map(([name],i)=>({name,i})).filter(x=>x.i>=2&&/^(s[79]|tasking)-/.test(x.name)));
   for(const {i,name} of extra){
    await p.selectOption('#runs',String(i));
    await p.waitForFunction(i=>$('intro').hidden&&log.index===i,i,{timeout:120000});
    const shown=await p.evaluate(()=>({selected,order:$('summary').querySelector('.tasking')?.textContent.slice(0,70)}));
    assert.ok(shown.order,name+' missing briefing');
    console.log(name,shown);
   }
  }
  if(await p.evaluate(()=>fingerprints.includes('2fa5bd06'))){
    const old=await p.evaluate(async()=>{
      const i=fingerprints.indexOf('2fa5bd06');
      await loadRecording(i);
      seek(26513777,true);inspect('tail/5');
      const button=[...$('summary').querySelectorAll('button')].find(b=>b.textContent.includes('Raven 62'));
      if(!button)throw Error('Missing legacy attribution');
      const label=button.textContent;
      button.click();
      return {label,selected,now};
    });
    console.log(old);
    assert.equal(old.selected,'raid/14/3');
  }
  assert.deepEqual(errors,[]);
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
