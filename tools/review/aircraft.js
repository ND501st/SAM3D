// Static equipment references are separate from sensor evidence. A range is neither
// a contact nor proof that a particular crew could fire.
const catalog=geo.ranges;
const models={
  p14:['P-14 search radar','search'],prv11:['PRV-11 height finder','height'],ural_truck:['Ural truck','support'],
  tps43:['AN/TPS-43 search radar','search'],hawk_search:['I-HAWK search radar','search'],
  hawk_director:['I-HAWK fire control','guidance'],hawk_launcher:['I-HAWK launcher','launcher'],
  p19:['P-19 search radar','search'],p40:['P-40 search radar','search'],strela2:['Strela-2 team','launcher'],
  p18:['P-18 search radar','search'],p15:['P-15 search radar','search'],
  s75_radar:['S-75 guidance radar','guidance'],s125_radar:['S-125 guidance radar','guidance'],
  kub_radar:['Kub acquisition & guidance radar','guidance'],
  s75_launcher:['S-75 launcher','launcher'],s125_launcher:['5P73 launcher','launcher'],
  kub_launcher:['Kub launcher','launcher'],strela1_9p31:['Strela-1 launcher','launcher'],
  osa_9a33:['Osa TELAR','telar'],pu12m:['PU-12M command post','command'],
  pu12:['PU-12 command post','command'],at_t_tractor:['AT-T tractor','tow'],
  '9v210m3':['9V210M3 workshop','workshop'],zip2:['Spares vehicle','spares'],
  atz_38:['Fuel truck','fuel'],uaz469:['UAZ-469 liaison','liaison'],
  s75_transloader:['Transloader','reload'],s125_transloader:['Transloader','reload'],
  kub_transloader:['Transloader','reload'],tzm_9t217:['9T217 transloader','reload'],
  diesel_generator:['Generator','power'],son9_radar:['SON-9 fire control','guidance'],
  son30_radar:['SON-30 fire control','guidance'],s60_gun:['S-60 gun','gun'],
  ks30_gun:['KS-30 gun','gun'],zsu_23_4:['Shilka','gun'],zu23:['ZU-23','gun']
};
const airAsset=o=>o&&!o.plot&&['localAir','fleet','air'].includes(o.layer);
const airborne=(o,s)=>airAsset(o)&&s?.[3]!=null&&!inactive(s)&&!isDead(s)&&!['Ready','Servicing','Parked'].includes(s[6]);
const km=v=>+(v/1000).toFixed(2)+' km';
const getRef=(table,k)=>Object.hasOwn(table,k)?table[k]:null;
let pinned='', rangeRings=[], rangeHeight='auto';
// Keep the flight as the event owner, so each casualty appears once in the ledger.
// New recordings carry individual 3D tracks. Old ones only support shared positions.
function indexFlights(raw){
  const launches=new Map(), events=new Map();
  for(const e of raw.events){
    if(!e[3]?.startsWith('raid/'))continue;
    const n=e[2]==='sorties'&&e[4].match(/ × (\d+)$/);
    if(n)launches.set(e[3],Number(n[1]));
    if(e[2]==='kills'&&e[4].startsWith('Aircraft lost')||e[2]==='damage'&&e[10]==='aircraft')addTo(events,e[3],e);
  }
  for(const o of raw.objects.values()){
    if(o.layer!=='air'||o.kind!=='member')continue;
    const flight=raw.objects.get(o.parent);
    if(!flight)continue;
    o.slot=Number(o.id.split('/').at(-1));
    (flight.members??=[]).push(o.id);
    // An early loss to another element's fighter encounter can precede its next route update.
    const i=o.states.findIndex(isDead);
    if(i>=0)o.states.length=i+1;
    const last=o.states.at(-1), group=flight.states.at(-1);
    if(last?.[6]==='Exited'&&group?.[6]==='Aborted'&&last[1]===group[1])last[6]='Aborted';
  }
  for(const [key,n] of launches){
    const o=raw.objects.get(key);
    if(!o?.states.length||o.layer!=='air'||!Number.isInteger(n)||n<1||n>256)continue;
    const losses=events.get(key)||[];
    if(!o.members){
      o.members=[];
      for(let slot=1;slot<=n;slot++){
        const id=key+'/shared/'+slot, loss=losses[slot-1];
        const states=o.states.filter(s=>!loss||s[1]<loss[1]).map(s=>
          ['s',s[1],id,...s.slice(3,7),1000,'Shared flight track',key,s[10]]);
        if(loss){
          const at=sample(o,loss[1]);
          states.push(['s',loss[1],id,loss[7]??at?.[3],loss[8]??at?.[4],at?.[5]??0,'Lost',0,loss[5],key,1]);
        }
        const member={id,slot,parent:key,name:o.name+' · '+slot,layer:o.layer,side:o.side,kind:'member',states,shared:true};
        raw.objects.set(id,member);o.members.push(id);
      }
    }
    o.members.sort((a,b)=>raw.objects.get(a).slot-raw.objects.get(b).slot);
    for(const [i,e] of losses.entries()){
      const slot=Number(e[5].match(/^Flight member (\d+)/)?.[1]||i+1);
      const member=raw.objects.get(o.members[slot-1]);
      if(!member)continue;
      e.member=member.id;
      if(e[2]==='kills')member.loss=e;
      else (member.memberDamage??=[]).push(e);
    }
  }
}
function flightStatus(o){
  const slots=o.members.map(id=>sample(log.objects.get(id))).filter(Boolean);
  const lost=slots.filter(isDead).length;
  const damaged=slots.filter(s=>!isDead(s)&&(s[6]==='Damaged'||s[8]==='Damaged')).length;
  return (slots.length-lost)+' of '+o.members.length+' remaining'+(lost?' · '+lost+' lost':'')+(damaged?' · '+damaged+' damaged':'');
}
function airReadiness(box,o,s){
  if(knownView()||!airborne(o,s)||!isOn('log/sorties'))return;
  const rows=recording.airStores?.get(o.id);
  const stores=rows?.[upper(rows,now)-1];
  if(!stores)return;
  // A tail can fly several sorties. Do not reuse an earlier sortie's load.
  if(o.layer==='fleet'){
    for(let i=upper(o.states,now)-1;i>=0&&o.states[i][1]>stores[1];--i)
      if(!airborne(o,o.states[i]))return;
  }
  const panel=el('div',box,null,'observed readiness');
  el('small',panel,'Air weapons · '+stores[5].toUpperCase());
  if(o.motion?.length){
    const i=upper(o.motion,now)-1, a=o.motion[i-1], b=o.motion[i];
    if(a&&b&&now-b[1]<=10000&&b[1]>a[1]&&b[1]-a[1]<=10000){
      const dt=(b[1]-a[1])/1000, yaw=b[6]-a[6];
      const speed=Math.hypot(b[3]-a[3],b[4]-a[4])/dt;
      const turn=Math.abs(Math.atan2(Math.sin(yaw),Math.cos(yaw)))*180/Math.PI/dt;
      el('small',panel,Math.round(speed*3.6)+' km/h ground · '+turn.toFixed(1)+'°/s turn · '+dt+' s average');
    }
  }
  for(const index of [recording.airManoeuvres,recording.airOrders,recording.airClearance]){
    const events=index?.get(o.id),e=events?.[upper(events,now)-1];
    if(!e||now-e[1]>(index===recording.airManoeuvres?24000:90000)||e[4]==='Contact faded'||e[4]==='End screen')continue;
    button(panel,clock(e[1])+' · '+e[4]+' · '+e[5],()=>showEvent(e));
  }
}
// Each row is built from samples at or before the cursor. Never use objective
// inventories in an observer view or carry an older sortie across a takeoff.
function flightIcon(parent,kind){
  const paths={
    jet:'M12 1Q14 2 14 6V9L23 15V17L14 14V19L17 21V23L12 22L7 23V21L10 19V14L1 17V15L10 9V6Q10 2 12 1',
    fuel:'M12 1C9 6 4 11 4 15A8 8 0 1 0 20 15C20 11 15 6 12 1M7 14Q8 19 13 20Q6 21 7 14',
    missile:'M1 7L6 10H13L11 6H13L18 10H21L24 12L21 14H18L13 18H11L13 14H6L1 17L2 12Z',
    bomb:'M1 7L7 10Q19 6 23 12Q19 18 7 14L1 17Z',
    gun:'M2 7H6V18H2ZM9 7H13V18H9ZM16 7H20V18H16ZM2 6L4 2L6 6ZM9 6L11 2L13 6ZM16 6L18 2L20 6Z'
  };
  const ns='http://www.w3.org/2000/svg',svg=document.createElementNS(ns,'svg');
  svg.setAttribute('viewBox','0 0 24 24');svg.setAttribute('aria-hidden','true');
  const shape=document.createElementNS(ns,'path');
  shape.setAttribute('d',paths[kind]);shape.setAttribute('fill','currentColor');
  svg.append(shape);parent.append(svg);
}
function airFold(box,key,title,open){
  const node=el('details',box,null,'airFold');
  node.dataset.fold=key;node.open=open.has(key);el('summary',node,title);
  return node;
}
function sortieRow(o){
  const nav=navigationAt(o);
  if(!nav)return;
  return nav.filed;
}
function airFuel(o,s,flight){
  if(isDead(s)||inactive(s))return;
  const live=s[8].match(/Fuel (\d+(?:\.\d+)?)%/);
  if(live)return [+live[1],100,'Live flight',s[1]];
  const row=o.motion?.[upper(o.motion,now)-1];
  if(row?.length>=9&&now-row[1]<=10000&&airborne(o,s)&&row[1]>=(sortieRow(o)?.[1]??-Infinity))
    return [row[7],row[8],'Aircraft',row[1]];
  // Older recordings carry a shared leg estimate. Capacities here mirror
  // SortieFuel::Start and RearServices for the Pannonia campaign only.
  const own=o.layer==='fleet',from=own?s:sample(flight);
  const fuel=from?.[8]?.match(/([\d.]+) kg fuel/);
  if(!fuel)return;
  const tanks={mig21mf:2400,mig21bis:2400,mig23ml:2400,su22m3:3100,an26:3100,mi2:500,an2:500,mi8:1100,mi24d:1100,l39:1100};
  const max=own?tanks[o.kind]:catalog.tanks?.[flight.name.split(' · ').at(-1)];
  return [+fuel[1],max,own?'Aircraft':'Flight estimate',from[1]];
}
const seekerNames={
  agm45_class_7:'Shrike -7',agm45_class_ef:'Shrike E/F',agm45_class_g:'Shrike G',
  agm45_class_i:'Shrike I',agm45_class_shrike:'Shrike broad',
  agm78b_class_standard_arm:'AGM-78B',agm88a_class_harm:'AGM-88A',agm88a_class_legacy:'AGM-88A legacy',
  kh58_class:'Kh-58 mid',kh58_class_low:'Kh-58 low',kh58_class_high:'Kh-58 high'
};
function seekerLabel(id){
  const bands=catalog.armBands?.[id]||[];
  const short=bands.length>3?'Broadband':bands.join('/');
  if(/^agm45_class_(ef|g|i)$/.test(id)&&short)return 'Shrike · '+short;
  return [seekerNames[id]||id,short].filter(Boolean).join(' · ');
}
function armDescription(text){
  return text.replace(/\b(?:agm\d+[a-z]?|kh58)_class(?:_\w+)?\b/g,id=>seekerNames[id]?seekerLabel(id):id);
}
function armHistory(box,o,open){
  if(knownView()||!isOn('log/sorties'))return;
  const rows=recording.armNotes?.get(o.id);
  if(!rows)return;
  const end=upper(rows,now);
  if(!end)return;
  const last=rows[end-1];
  const title=e=>e.armResult||e[4];
  const summary=airFold(box,'armNotes','ARM · '+title(last).replace(/^ARM /,'')+' · '+clock(last[1]),open);
  summary.classList.add('armHistory');
  const shown=new Set();
  const recent=rows.slice(0,end).reverse();
  // Keep the brief and actual releases visible even after a noisy flight.
  const pinnedRows=recent.filter(e=>e.armResult||e[4]==='ARM briefing'||e[4]==='ARM station fired');
  const briefRows=recent.filter(e=>!pinnedRows.includes(e));
  for(const e of [...pinnedRows,...briefRows]){
    if(shown.size>=8)break;
    const key=title(e)+'|'+e[5];
    if(shown.has(key))continue;
    shown.add(key);
    const line=button(summary,'',()=>{pause();seek(e[1],true);inspect(o.id,e,false)});
    line.disabled=e[1]<log.start;
    line.title=line.disabled?'Earlier chapter · '+e[5]:e[5];
    el('b',line,clock(e[1])+'  '+title(e)+(line.disabled?' · earlier chapter':''));
    el('small',line,armDescription(e[5]).replaceAll('_',' '));
  }
  el('small',summary,'* Partial simulated band. An indication alone does not authorise a release.');
}
function loadChips(node,o,s,flight,start){
  if(!isOn('log/sorties'))return;
  const chips=el('span',node,null,'loadChips');
  const chip=(icon,label,empty=false,tooltip="")=>{
    const tag=el('span',chips,null,empty?'spent':'');
    flightIcon(tag,icon);el('span',tag,label);if(tooltip)tag.title=tooltip;
  };
  const rows=recording.airStores.get(o.id),last=rows?.[upper(rows,now)-1];
  const active=airborne(o,s);
  if(active&&last&&last[1]>=start){
    for(const part of last[5].split(' · ')){
      const m=part.match(/^(\w+) × (\d+)$/);
      if(m)chip('missile',m[1].toUpperCase().replace(/^(AIM|R|K)(\d)/,'$1-$2')+' ×'+m[2],m[2]==='0');
      else if(part)chip('gun',part.replace(/^gun /,'Gun '),part==='gun 0 s');
    }
  }
  const drops=(recording.airDrops.get(o.id)||[]).filter(e=>e[1]>=start&&e[1]<=now);
  const dropped=drops.some(e=>e[4]==='Payload jettisoned');
  if(drops.some(e=>e[4]==='Tanks jettisoned'))chip('fuel','Tanks off',true);
  if(dropped)chip('bomb','Load jettisoned',true);
  if(!knownView()&&isOn("log/weapons")){
    const results=recording.deliveryResults.get(o.id);
    const outcome=results?.[upper(results,now)-1];
    const delivery=recording.airReleases.get(o.id);
    if(outcome&&outcome[1]>=start)chip('bomb',outcome[4],!outcome[4].startsWith('Hit · '));
    else if(delivery&&delivery[1]>=start&&delivery[1]<=now)chip('bomb','Released · awaiting result');
  }
  const launch=recording.airDepartures.get(flight.id);
  const history=recording.groundStores.get(o.id)||[];
  const manifest=history[upper(history,now)-1];
  if(active&&manifest&&(o.slot||manifest[1]>=start)){
    let station=0;
    for(const item of manifest[5].split(' · ')){
      const m=item.match(/^(.+) × (\d+)$/);
      if(!m)continue;
      if(seekerNames[m[1]]&&launch?.[5].includes('individual stations')){
        const bands=catalog.armBands?.[m[1]]||[],spent=m[2]==='0';
        chip('missile','#'+(++station)+'  '+seekerLabel(m[1])+(spent?' · fired':''),spent,
          'ARM station '+station+' · '+(spent?'Expended':'Available')+' · '+seekerNames[m[1]]+'\nSimulated coverage · '+bands.join(' / ')+
          (bands.some(b=>b.endsWith('*'))?'\n* Partial band':''));
        continue;
      }
      const label=m[1].replace(/^agm45_class_7$/,'AGM-45 Shrike -7 (Mk 37)').replace(/^kh58_class$/,'kh58_middle').replace(/_class(?=_|$)/,'').replaceAll('_',' ').toUpperCase()
        .replace(/^(AGM|KH|GBU|KAB|FAB|RBK|MK)(\d+)/,'$1-$2');
      chip(/^(AGM|KH|ARM)/.test(label)?'missile':'bomb',label+' ×'+m[2],m[2]==='0');
    }
  }else if(active&&launch&&launch[1]<=now){
    const payload=launch[5].match(/([\w-]+) × (\d+) each/);
    const release=recording.airReleases.get(o.id)||recording.airReleases.get(flight.id);
    if(payload&&!dropped){
      const away=release&&release[1]<=now;
      chip('bomb',payload[1].replaceAll('_',' ').toUpperCase()+(away?' · flight release':' ×'+payload[2]),away);
    }
  }
  const stores=s[8].match(/stores (\d+(?:\.\d+)?)%/);
  if(active&&stores&&!chips.childElementCount)chip('bomb','Stores '+stores[1]+'%');
  if(!chips.childElementCount){
    if(!active&&s[8].includes('· armed'))el('span',chips,'Armed · load unspecified','muted');
    else if(!active)chips.remove();
    else el('span',chips,s[8].includes('· armed')?'Armed · load unspecified':'No load recorded','muted');
  }
}
function fuelGauge(node,data){
  const line=el('span',node,null,'fuelLine');
  flightIcon(line,'fuel');
  if(!data){el('span',line,'Fuel not recorded','muted');return}
  const [kg,tank,source,time]=data;
  const shared=source==='Flight estimate',live=source==='Live flight';
  if(!tank||kg>tank){el('span',line,source+' · '+kg+' kg');return}
  const percent=Math.round(100*kg/tank);
  const meter=el('span',line,null,'fuelMeter');
  meter.setAttribute('role','meter');meter.setAttribute('aria-label',shared?'Flight fuel estimate':'Fuel remaining');
  meter.setAttribute('aria-valuenow',percent);
  line.dataset.level=percent<=15?'critical':percent<=30?'low':'normal';
  el('span',meter).style.width=percent+'%';
  el('strong',line,percent+'%');
  if(!live)el('span',line,(shared?'Flight est. · ':'')+kg.toLocaleString('en-US')+' kg');
  line.title=source+' · '+(live?percent+'%':kg+' / '+tank+' kg')+' · '+clock(time,false,true);
}
function airLabel(label){
  return label.replaceAll('_',' ').replace(/\b(mig|f|su|rf|an|mi|a|l|ef|kc|rc|e)(?=\d)/ig,'$1-').toUpperCase();
}
// Decisions are objective recorded events. Never infer an intent from geometry
// or carry an old state across a sortie boundary on a persistent tail.
function pilotAt(member){
  if(knownView()||!isOn('log/sorties'))return;
  const rows=recording.pilotStates?.get(member.id);
  const e=rows?.[upper(rows,now)-1];
  if(e&&e[1]>=(sortieRow(member)?.[1]??-Infinity))return e;
}
function pilotText(text){
  return text.replace(/raid\/\d+\/\d+(?:\/member\/\d+)?|tail\/\d+/g,id=>airLabel(name(id)));
}
function pilotPanel(box,o,s,open){
  if(!isOn('log/sorties')||knownView()||!airborne(o,s))return;
  const member=log.objects.get(s.leadId)||o;
  const e=pilotAt(member);
  const start=sortieRow(member)?.[1]??-Infinity;
  const latest=(index,id=member.id)=>{
    const series=index?.get(id);
    const row=series?.[upper(series,now)-1];
    if(row&&row[1]>=start)return row;
  };
  // Acknowledging a warning and accepting a diversion are separate events.
  // Keep advisories out of the map's vector index, even when selected.
  const flight=member.slot?member.parent:member.id;
  const update=latest(recording.flightAdvice,flight);
  const vector=latest(recording.vectorOrders,flight);
  if(update&&now-update[1]<30000&&(!vector||update[1]>vector[1])){
    const note=button(box,clock(update[1])+' · Advisory · no new order',()=>showEvent(update));
    note.classList.add('flightAdvice');
    note.title=pilotText(update[5]);
  }
  const order=latest(recording.airEmissions);
  const radar=latest(recording.airRadar);
  // Legacy logs contain orders only. Never infer transmitter state from an RWR hit.
  const mode=radar||(!recording.airRadar?.size&&order);
  if(mode){
    const [state,set,...equipment]=mode[5].split(' · ');
    const standby=radar?state==='Standby':mode[4]==='Silent intercept';
    const label=radar?'Radar '+state.toLowerCase()+' · '+set.toUpperCase().replace(/^RP(2[12])$/,'RP-$1'):
      (standby?'Radar standby':'Radar search')+' · last order';
    const control=button(box,clock(mode[1])+' · '+label,()=>showEvent(mode));
    control.classList.add('emissionMode');
    control.title=mode[5];
    if(radar&&equipment.length)el('small',box,equipment.join(' · '));
    if(order&&standby&&order[4]==='Silent intercept'){
      const handoff=latest(recording.airHandoffs);
      const post=handoff&&handoff[1]>=order[1]?handoff:order;
      const radio=order[5].includes('routine radio silent')?'Routine radio silent':'Voice available';
      const note=button(box,radio+(post===order?'':' · '+post[5].split(' · ')[0]),()=>showEvent(post));
      note.title=post[5];
    }else if(order&&order[4]==='Resume radar search'&&mode[1]===order[1])control.title+=' · '+order[5];
  }
  // Each assessment belongs to the crew that made it. Never infer an ID
  // from the objective roster, a future observation or another sortie.
  const identity=recording.airIdentity.get(member.id)||[];
  const recent=new Map();
  for(let i=upper(identity,now)-1;i>=0&&identity[i][1]>=Math.max(start,now-18000);i--){
    const row=identity[i],id=row[5].split(' · ')[0];
    if(!recent.has(id))recent.set(id,row);
  }
  if(recent.size){
    const items=[...recent.values()];
    const cleared=items.filter(row=>row[5].endsWith(' · Cleared')).length;
    const panel=airFold(box,'identity','Pilot ID · '+recent.size+(recent.size===1?' contact':' contacts')+' · '+cleared+' cleared',open);
    panel.classList.add('airIdentity');
    const token=row=>row[5].split(' · ').find(part=>/^Track [0-9]+/.test(part))||'';
    const assessment=row=>{
      const [,state,reason]=row[5].split(' · ');
      return [state,reason,token(row)].filter(Boolean).join(' · ');
    };
    const linked=items.some(token);
    el('small',panel,linked?'Pilot-local tracks · groups share a return · clearance still needs a fresh fix':'Latest assessments · firing still requires a current fix');
    for(const row of items){
      const [id,label,...rest]=row[5].split(' · ');
      const line=button(panel,label+' · '+pilotText(id)+' · '+clock(row[1]),()=>showEvent(row));
      line.dataset.contact=id;
      const track=token(row);
      if(track){
        const badge=el('small',panel,track.replace(' / group ',' · group ').replace(/ x(\d+)$/, ' · $1 returns'));
        badge.className='associationStatus';
        badge.dataset.phase=track.includes('reacquired')?'reacquired':
          track.includes(' / group ')||['Competing associations','Separating returns','Track reassigned','Checking prior friendly'].includes(rest[0])?'uncertain':'tracking';
        badge.title='This number belongs to the observing crew. It may change when contacts cross.';
      }
      el('small',panel,rest.filter(text=>text!==track).join(' · '));
      // Review the pilot's recorded evidence only. A change of basis
      // can matter even when the label itself did not change.
      const changes=[];
      let prior=assessment(row);
      for(let j=upper(identity,row[1])-1;j>=0&&identity[j][1]>=Math.max(start,now-180000);j--){
        const older=identity[j];
        if(older[1]>=row[1]||!older[5].startsWith(id+' · '))continue;
        const change=assessment(older);
        if(prior===change)continue;
        changes.push([older,change]);prior=change;
        if(changes.length===4)break;
      }
      if(changes.length){
        const history=airFold(panel,'identity/'+id,'Earlier assessments',open);
        history.classList.add('identityHistory');
        for(const [older,change] of changes){
          const past=button(history,clock(older[1])+' · '+change,()=>showEvent(older));
          past.title=older[5];past.dataset.stamp=older[1];
        }
      }
    }
  }
  if(!e)return;
  const [headline,...lines]=e[5].split('\n');
  const state=headline.split(' · ')[0];
  const status=latest(recording.controlReports);
  if(e[4]==='Pilot state'&&isOn('log/radio')&&isOn('radio')&&status){
    const released=status[4]==='Pilot · Disengaged',expired=now-status[1]>=90000;
    const caption=released?'Release received':expired?'Status expired':'Routine vectors held';
    const ctrl=button(box,'GCI · '+caption+' · '+clock(status[1]),()=>showEvent(status));
    ctrl.classList.add('gciStatus');
    ctrl.title=name(status[6])+' · '+status[4]+' · '+status[5];
  }
  const fold=airFold(box,'pilot',pilotText(headline),open);
  fold.classList.add('pilotState');fold.dataset.state=state;
  const summary=fold.querySelector('summary');
  const seconds=Math.floor((now-e[1])/1000);
  const age=seconds<60?seconds+'s':Math.floor(seconds/60)+'m '+seconds%60+'s';
  el('span',summary,age);
  if(e[4]==='Pilot proposal')el('small',fold,'Observation mode · proposed only');
  if(member!==o)el('small',fold,'Lead · '+airLabel(member.name));
  el('div',fold,pilotText(lines.shift()||''));
  for(const line of lines)el('small',fold,pilotText(line));
  const history=recording.airClearance.get(member.id)||[],last=history[upper(history,now)-1];
  if(last&&last[1]>=e[1]&&isOn('log/'+last[2]))
    button(fold,clock(last[1])+' · '+pilotText(last[4]+(['Hold fire','Defensive break'].includes(last[4])?' · '+last[5]:'')),()=>showEvent(last));
  const stores=recording.airDrops.get(member.id)||[];
  for(const item of stores)if(item[1]<=now&&item[1]>=(sortieRow(member)?.[1]??-Infinity))
    button(fold,clock(item[1])+' · '+item[4]+' · '+item[5],()=>showEvent(item));
  if(isOn('log/radio')&&isOn('radio')){
    const calls=recording.activity.get(member.id)||[],start=sortieRow(member)?.[1]??-Infinity;
    let shown=0;
    const spoken=new Set();
    for(let i=upper(calls,now)-1;i>=0&&shown<3&&calls[i][1]>=start;i--){
      const call=calls[i];
      if(!isAirCall(call))continue;
      const incoming=call[6]===member.id;
      const key=call[1]+'|'+call[3]+'|'+call[4];
      if(spoken.has(key))continue;
      spoken.add(key);
      const peer=incoming?call[3]:call[6];
      const clockFace=call[5].match(/my [0-9]+ o'clock (?:low|level|high)/)?.[0];
      const label=call[4]+(incoming?' ← ':' → ')+airLabel(name(peer));
      const link=button(fold,clock(call[1])+' · '+label+(clockFace?' · '+clockFace:''),()=>showEvent(call));
      link.title=call[5];
      shown++;
    }
  }
  button(fold,'Decision at '+clock(e[1]),()=>showEvent(e));
}
function flightPanel(box,o,s,open=new Set()){
  const parent=o.slot?log.objects.get(o.parent):o;
  if(!parent)return;
  const filed=sortieRow(o),own=o.layer==='fleet';
  let ids=parent.members||[o.id];
  if(own&&filed&&airborne(o,s)){
    const group=recording.airPairs.get(filed[1]+'|'+filed[4]);
    if(group)ids=group.filter(id=>sortieRow(log.objects.get(id))?.[1]===filed[1]);
  }
  const list=ids.map(id=>log.objects.get(id)).filter(Boolean);
  if(!list.length)list.push(o);
  const role=own?s[8].split(' · ')[s[8].includes('Fuel ')?1:0]?.split('\n')[0]:parent.kind;
  const mission=own?(airborne(o,s)?role:s[6]):({recce:'Reconnaissance',cap:'CAP',sead:'SEAD',dead:'DEAD'}[role]||role);
  const departure=recording.airDepartures.get(parent.id);
  const title=el('div',box,null,'sortieLine');
  el('span',title,(mission||s[6]).replaceAll('_',' '),'mission');
  if(own&&airborne(o,s)&&s[8].includes('sector '))el('span',title,s[8].match(/sector \d+/)?.[0]);
  if(!own&&departure?.[1]<=now){
    const packageName=departure[5].split('\n')[0];
    if(packageName!==parent.name.split(' · ')[0])el('span',title,packageName);
    el('span',title,'Sortie '+parent.id.slice(5));
  }
  if(own&&filed&&airborne(o,s))el('span',title,'Sortie '+filed.sortie);
  const started=own?filed?.[1]:departure?.[1];
  if(started<=now&&airborne(o,s)){
    const elapsed=Math.floor((now-started)/1000);
    const duration=el('span',title,Math.floor(elapsed/60)+'m '+String(elapsed%60).padStart(2,'0')+'s','elapsed');
    duration.title='Since departure · '+clock(started);
  }
  if(role==='hunter'&&isOn('log/plans')){
    const order=recording.tasking?.get(parent.id.split('/').slice(0,2).join('/'))?.order;
    if(order&&order[1]<=now){
      const objective=order[5].split('\n')[0].split(' · ').slice(1).join(' · ');
      const mixed=departure?.[1]<=now&&/ × \d+ each/.test(departure[5]);
      el('small',box,(mixed?'Radar suppression + strike':'Radar suppression patrol')+
        (objective?' · '+objective:''));
    }
  }
  const panel=el('div',box,null,'flightRoster');
  const count=el('div',panel,null,'flightCount');
  const symbols=el('span',count,null,'formationIcons');
  let lost=0;
  for(const m of list){
    const at=sample(m),dead=at&&isDead(at);
    if(dead)lost++;
    const icon=el('span',symbols,null,dead?'casualty':at?.[6]==='Damaged'?'wounded':'');
    flightIcon(icon,'jet');icon.title=m.name+' · '+(at?.[6]||'Unknown');
  }
  el('span',count,parent.members?flightStatus(parent):list.length+' aircraft'+(lost?' · '+lost+' lost':''));
  el('span',count,o.layer==='localAir'?'ALT · ENU':'ALT · AGL','altUnit');
  if(list[0]?.shared)el('small',panel,'Legacy recording · reconstructed roster, shared flight positions');
  armHistory(panel,o,open);
  const arm=departure?.[1]<=now&&departure[5].match(/Anti-radar missiles (\d+)/);
  if(arm&&isOn('log/sorties')){
    const used=upper(recording.armLaunches.get(parent.id)||[],now);
    const recorded=list.some(m=>recording.groundStores.has(m.id));
    el('small',panel,(recorded?'Flight ARM load':'Legacy flight total · individual loads unknown')+
      ' · '+arm[1]+' at departure · '+used+' fired');
  }
  if(arm&&isOn('log/freight')&&!knownView()&&recording.armLedger?.size){
    const ledger=airFold(panel,'armStock','Theatre ARM inventory',open);
    const table=el('table',ledger,null,'armStock');
    const header=el('tr',table);
    for(const label of ['Weapon','Free','Out','Fired','Lost'])el('th',header,label);
    for(const [id,rows] of recording.armLedger){
      const r=rows[upper(rows,now)-1];if(!r)continue;
      const amounts=r[5].split(' · ').slice(1).map(s=>s.split(' ').at(-1));
      const tr=el('tr',table);
      tr.title='As of '+clock(r[1])+' · '+amounts[0]+' delivered · '+amounts[5]+' returned';
      el('td',tr,seekerNames[id]||id);
      for(const n of amounts.slice(1,5))el('td',tr,n);
    }
    el('small',ledger,'Out includes reservations and flights awaiting debrief. Fired and lost settle at debrief.');
    if($('armIndex')&&library[recording.index][1].file){
      const link=$('armIndex').cloneNode(true);
      link.removeAttribute('id');
      ledger.append(link);
    }
  }
  for(const m of list){
    const at=sample(m);if(!at)continue;
    const dead=isDead(at),live=airborne(m,at);
    const card=button(panel,'',()=>inspect(m.id,null,true),'airCard'+(m.id===selected?' selectedTail':''));
    card.setAttribute('aria-pressed',String(m.id===selected));
    card.title=positionText(at)+' · '+at[6];
    const row=el('span',card,null,'tailHead');
    el('strong',row,airLabel(m.name.split(' · ')[0])+(own?' #'+m.id.split('/').at(-1):''));
    const status=dead?'Lost'+(at[8].includes('Crew captured')?' · crew captured':''):at[6]==='Exited'&&at[8]==='Damaged'?'Exited damaged':at[6];
    el('span',row,status,dead?'casualty':status.includes('Damaged')?'wounded':'');
    if(dead&&!knownView()&&isOn('log/kills')&&m.loss&&m.loss[1]<=now){
      const loss=m.loss,source=loss[6]?name(loss[6]):'Unknown source';
      // Earlier logs assigned the target itself at the cancelled drop.
      // Never infer a particular weapon from the site's equipment list.
      const cancelled=recording.passDecisions.get(m.id)?.some(e=>
        e[1]===loss[1]&&e[4]==='Pass cancelled'&&e[5]==='Lost before release');
      const abstract=loss[10]==='abstract guns'||(cancelled&&loss[10]==='air defence'&&
        loss[5].split('\n').includes('Credited to '+loss[6]));
      const cause=abstract?'Abstract local gunfire near '+source+' · no individual weapon simulated':
        (loss[5].split('\n').find(line=>line.startsWith('Credited to '))?.replace('Credited to '+loss[6],source)||source);
      el('small',card,clock(loss[1])+' · '+cause,'lossCause');
    }
    const state=live&&pilotAt(m);
    if(state&&m.id!==selected){
      const label=state[5].split(' · ')[0].split('\n')[0];
      if(label!=='Mission'&&status==='Airborne')row.children[1].textContent=label;
    }
    if(live){
      el('b',row,Math.round(at[5]).toLocaleString('en-US')+' m');
      const samples=m.motion,i=samples?upper(samples,now)-1:-1;
      const a=samples?.[i-1],b=samples?.[i];
      if(a&&b&&b[1]>a[1]&&b[1]-a[1]<=10000&&m.layer!=='localAir'){
        // No wind in the campaign. Include vertical travel, and never use a future fix.
        const speed=Math.hypot(b[3]-a[3],b[4]-a[4],b[5]-a[5])*3600/(b[1]-a[1]);
        el('small',card,'TAS '+Math.round(speed)+' km/h · '+Math.round(speed/1.852)+' kt').title=
          'Estimated true airspeed · last '+((b[1]-a[1])/1000).toFixed(1)+' s of recorded motion';
      }
    }
    if(!dead&&!inactive(at)){
      fuelGauge(card,airFuel(m,at,parent));
      const start=sortieRow(m)?.[1]??-Infinity;
      loadChips(card,m,at,parent,start);
      if(live&&!knownView()){
        // Steering intent can outlast several shots. Keep the last recorded
        // fire decision visible independently, including across a rewind.
        const rows=recording.airDecisions?.get(m.id)||[];
        let held=false;
        for(let j=upper(rows,now)-1;j>=0&&rows[j][1]>=start;j--){
          const event=rows[j],hold=event[4]==='Hold fire';
          if(!hold&&!['AAM','gun'].includes(event[10]))continue;
          if(!isOn('log/'+event[2])||hold&&held)continue;
          const [weapon,result]=event[4].split(' · ');
          const reason={switch_error:'Switch error',launch_g:'Launch G exceeded',seeker_failure:'Seeker failure'};
          const text=hold?'Held fire · '+pilotText(event[5]):
            weapon.toUpperCase()+' · '+(reason[result]||result?.replaceAll('_',' ')||'')+' · '+airLabel(name(event[6]));
          el('small',card,clock(event[1])+' · '+text,'fireDecision');
          if(!hold)break;
          held=true;
        }
      }
      const orders=recording.airOrders.get(m.id)||[];
      const order=orders[upper(orders,now)-1];
      const decisions=recording.passDecisions.get(m.id)||[];
      const pass=decisions[upper(decisions,now)-1];
      if(live&&pass&&pass[1]>=start&&!knownView()&&isOn('log/weapons')){
        const label=pass[4]==='Pass cancelled'?'No drop':'Drop';
        el('small',card,clock(pass[1])+' · '+label+' · '+pass[5],'fireDecision');
      }
      if(live&&order&&order[1]>=start&&['Reassess','Return to base'].includes(order[4])&&
         !(pass&&order[4]==='Reassess'&&/^(No release|Delivery complete)/.test(order[5]))){
        const reason=el('small',card,order[4]+' · '+order[5]);
        reason.title=clock(order[1]);
      }
    }
  }
  if(airborne(o,s)&&Number.isFinite(s.yaw)){
    const track=el('div',box,null,'airTrack');
    const heading=(Math.round(90+s.yaw*180/Math.PI)+360)%360;
    el('span',track,'Track '+String(heading).padStart(3,'0')+'°').title='Recorded ground track';
    const member=s.leadId?log.objects.get(s.leadId):o;
    const samples=member.motion;
    if(samples){
      const i=upper(samples,now)-1, a=samples[i-1], b=samples[i];
      if(a&&b&&b[1]>a[1]&&b[1]-a[1]<=10000){
        const speed=Math.hypot(b[3]-a[3],b[4]-a[4])*3600/(b[1]-a[1]);
        el('span',track,'GS '+Math.round(speed)+' km/h').title='Ground speed from recorded positions';
      }
    }
    const trend=altitudeLeg(o,s);
    if(trend)el('span',track,trend);
    if(s.leadId)el('span',track,'Lead').title=member.name;
  }
  const actions=el('div',box,null,'airActions');
  if(!list[0]?.shared&&list.length>1)button(actions,'Fit flight',()=>{
    const points=list.map(x=>sample(x)).filter(x=>x&&!inactive(x)&&!isDead(x));
    if(points.length)fitAircraft(points);
  });
  if(o.slot)button(actions,'Roster',()=>inspect(parent.id,null,false)).title='Back to flight';
  const nav=navigationAt(o);
  if(nav&&airborne(o,s))el('div',box,nav.row[3].replace(/raid\/\d+\/\d+(?:\/member\/\d+)?|tail\/\d+/g,id=>airLabel(name(id))),'activeOrder');
  return actions;
}
function fitAircraft(points){
    const xs=points.map(s=>s[3]),ys=points.map(s=>s[4]);
    const w=Math.max(...xs)-Math.min(...xs),h=Math.max(...ys)-Math.min(...ys);
    follow=followEye=false;cx=Math.min(...xs)+w/2;cy=Math.min(...ys)+h/2;
    z=Math.min(4,.65*map.clientWidth/Math.max(w,100),.65*map.clientHeight/Math.max(h,100));
    seek(now);
}
// Slope of the current recorded leg, independent of playback speed and direction.
function altitudeLeg(o,s){
  if(!airAsset(o)||!s?.[10]||isDead(s)||inactive(s)||knownView())return '';
  const b=s.motionEnd??o.states[upper(o.states,now)];
  if(!b||(b[0]!=='a'&&!b[10])||b[1]<=now||b[1]>log.end||isDead(b))return '';
  const rate=(b[5]-s[5])*1000/(b[1]-now);
  return Math.abs(rate)<.05?'Level':(rate>0?'↑ ':'↓ ')+Math.abs(rate).toFixed(1)+' m/s';
}
const positionText=s=>s.slice(3,6).map((v,i)=>Number(v).toFixed(1)+[' m E',' m N',' m AGL'][i]).join(' · ');
// The name row records the original owner. Later equipment state rows
// carry the actual assignment, including in a recording sliced into days.
function indexAssignments(raw){
  raw.reassigned=[];
  for(const part of raw.objects.values()){
    if(part.layer!=='equipment'||part.roster)continue;
    const origin=part.parent;
    if(!part.states.some(s=>s[9]&&s[9]!==origin&&raw.objects.has(s[9])))continue;
    raw.reassigned.push({part,origin});
  }
}
function syncAssignments(raw,t){
  let changed=false;
  for(const {part,origin} of raw?.reassigned||[]){
    const state=part.states[upper(part.states,t)-1];
    const host=state?.[9]||origin;
    if(host===part.parent||!raw.objects.has(host))continue;
    const donor=raw.objects.get(part.parent), recipient=raw.objects.get(host);
    if(donor?.parts){
      donor.parts=donor.parts.filter(id=>id!==part.id);
      if(!donor.parts.length)delete donor.parts;
    }
    (recipient.parts??=[]).push(part.id);
    recipient.parts.sort();
    part.parent=host;
    changed=true;
  }
  return changed;
}
function indexAircraft(raw){
  indexFlights(raw);
  const scenes=new Map(), aircraft=new Map(), equipment=new Set();
  raw.activity=new Map();
  for(const e of raw.events){
    if(e[2]!=='crew'||!e[5].startsWith('\nstart: '))continue;
    const scene=getRef(catalog.scenarios,e[4].split(' · ')[0]);
    if(scene)scenes.set(e[3],scene);
  }
  for(const o of raw.objects.values()){
    if(o.layer==='equipment')equipment.add(o.parent);
    if(o.layer==='localAir'){
      const key=o.parent+'/'+o.name;
      aircraft.set(key,aircraft.has(key)?null:o.id); // ambiguous callsigns are never guessed
    }
    if(o.ranges)continue;
    const row=getRef(catalog.sites,o.id);
    if(o.layer==='defence'&&row&&o.name===row[0]&&o.kind===row[1])o.ranges=row.slice(2);
    const scene=scenes.get(o.parent);
    if(!scene)continue;
    const id=o.id.slice(o.parent.length+1);
    if(id==='post'&&scene.own||id.startsWith('v/')&&scene.launchers.includes(id.slice(2))||
       id.startsWith('launcher/')&&scene.launchers.includes(id.slice(9)))o.ranges=catalog.osa;
    if(id.startsWith('gun/'))o.ranges=getRef(scene.guns,id.slice(4));
  }
  // Legacy logs have a site, no individual ready-round history. Expand only a matched OOB.
  for(const site of raw.objects.values()){
    if(!site.ranges||site.layer!=='defence'||equipment.has(site.id))continue;
    const sys=site.ranges[0], roster=getRef(catalog.roster,site.id);
    if(!roster)continue;
    for(const [model,count] of Object.entries(roster)){
      if((model==='p19'||model==='p40')&&model!==sys||model==='strela2'&&sys!=='manpads')continue;
      if(!getRef(models,model)||model==='zsu_23_4'&&sys!=='zsu234'||model==='strela1_9p31'&&sys!=='strela1')continue;
      for(let n=1;n<=count;n++){
        const id=site.id+'/'+model+'/'+n;
        if(raw.objects.has(id))continue;
        const states=site.states.map(s=>['s',s[1],id,s[3],s[4],s[5],isDead(s)?'Site inactive':'Site · '+s[6],
          s[7],'Roster only · individual condition and loads unavailable',site.id,0]);
        raw.objects.set(id,{id,layer:'equipment',side:site.side,parent:site.id,kind:model,states,roster:true});
      }
    }
  }
  for(const o of raw.objects.values())if(o.layer==='equipment'){
    const site=raw.objects.get(o.parent), model=getRef(models,o.kind);
    if(!site)continue;
    if(o.id.includes('/section/')){
      o.role='section';o.number=Number(o.id.split('/').at(-1));
      const type={bridge:'Span',airfield:'Runway / taxiway section',rail_junction:'Rail section',depot:'Storage section',
        materials_depot:'Storage section',train:'Train section',troops:'Position',convoy:'Truck group',column:'Vehicle group'}[o.kind];
      o.name=(type||'Section')+' '+o.number;
      (site.parts??=[]).push(o.id);
      continue;
    }
    o.positioned=o.states.some(s=>s[8]?.includes('Formation position'));
    if(!model){(site.parts??=[]).push(o.id);continue;}
    o.role=o.states[0]?.[8]?.split('\n',1)[0]==='tow'?'tow':model[1];
    o.number=Number(o.id.split('/').pop());
    o.name=(o.role==='tow'?model[0]+' · tow':model[0])+(['launcher','telar','reload','gun','support','power','tow'].includes(o.role)?' '+o.number:'');
    (site.parts??=[]).push(o.id);
  }
  indexAssignments(raw);
  raw.armLedger=new Map();raw.armNotes=new Map();raw.groundStores=new Map();raw.airDepartures=new Map();raw.airReleases=new Map();raw.deliveryResults=new Map();raw.passDecisions=new Map();raw.armLaunches=new Map();raw.airPairs=new Map();
  for(const [id,rows] of raw.navigation)if(id.startsWith('tail/')){
    let sortie=0;
    for(const row of rows)if(row[3]==='Filed'){
      row.sortie=++sortie;
      if(row[4])addTo(raw.airPairs,row[1]+'|'+row[4],id);
    }
  }
  raw.mountActions=new Map();
  raw.airIdentity=new Map();raw.friendlyLoss=new Map();
  raw.flightAdvice=new Map();raw.controlReports=new Map();
  raw.watchOrders=new Map();raw.groundRadar=new Map();raw.airRadar=new Map();raw.airHandoffs=new Map();
  raw.airEmissions=new Map();raw.airDrops=new Map();raw.pilotStates=new Map();raw.airManoeuvres=new Map();raw.airStores=new Map();raw.airOrders=new Map();raw.airClearance=new Map();
  const firedStations=new Map();
  for(const e of raw.events){
    if(e[2]==='defence'&&(e[4]==='Intermittent watch'||e[4]==='Reserve watch'))
      addTo(raw.watchOrders,e[3],e);
    if(e[4]==='ARM inventory')addTo(raw.armLedger,e[5].split(' · ')[0],e);
    if(e[4]==='ARM station fired'){
      const [station,weapon,serial]=e[5].split(' · ');
      firedStations.set(serial,{station,weapon,aircraft:e[3]});
    }
    if(e[10]==='ARM'&&e[12]?.[0]==='end'){
      const round=firedStations.get(e[12][9]);
      if(round&&round.aircraft===e[3]&&round.weapon===e[12][7]){
        e.armResult='Station '+round.station+' · '+e[12][12];
        addTo(raw.armNotes,e[3],e);
      }
    }
    // A missed transmission does not update the controller's knowledge.
    if(e[2]==='radio'&&/^Pilot · (Committed|Judy|Status|Contact lost|Reacquired|Disengaged)$/.test(e[4]))
      addTo(raw.controlReports,e[3],e);
    if(e[2]==='sorties'){
      if(/^raid\/\d+\/\d+$/.test(e[3])&&/ × \d+$/.test(e[4]))raw.airDepartures.set(e[3],e);
      if(e[4]==='Friendly loss')raw.friendlyLoss.set(e[1]+'|'+e[5].split(' · ')[0],e);
      if(e[4]==='Air identity')addTo(raw.airIdentity,e[3],e);
      if(e[4]==='Pilot state'||e[4]==='Pilot proposal')addTo(raw.pilotStates,e[3],e);
      if(e[4]==='Payload jettisoned'||e[4]==='Tanks jettisoned')addTo(raw.airDrops,e[3],e);
      if(e[4]==='Monitor'&&/Sighting only · maintain assigned course|No improved solution · retain assignment/.test(e[5]))
        addTo(raw.flightAdvice,e[3],e);
      if(e[4]==='Ground radar status')addTo(raw.groundRadar,e[3],e);
      if(e[4]==='Radar status')addTo(raw.airRadar,e[3],e);
      if(e[4]==='Controller handoff')addTo(raw.airHandoffs,e[3],e);
      if(e[4]==='Silent intercept'||e[4]==='Resume radar search')addTo(raw.airEmissions,e[3],e);
      if(e[4]==='Fighter manoeuvre')addTo(raw.airManoeuvres,e[3],e);
      if(e[4]==='Release decision'||e[4]==='Pass cancelled')addTo(raw.passDecisions,e[3],e);
      if(e[4]==='Ground weapons remaining')addTo(raw.groundStores,e[3],e);
      if(['ARM briefing','ARM station fired','ARM emission ceased','ARM emission resumed','Incompatible seeker',
          'Compatible weapon expended','Signal differs from briefing'].includes(e[4]))addTo(raw.armNotes,e[3],e);
      if(e[4]==='Air weapons remaining')addTo(raw.airStores,e[3],e);
      if(['Screen package','End screen','Accept escort relief','Request escort relief','Return to base','Reassess','Emitter selected'].includes(e[4]))addTo(raw.airOrders,e[3],e);
      if(['Hold fire','Reacquire','Contact faded','Air encounter','Defensive break'].includes(e[4]))addTo(raw.airClearance,e[3],e);
    }
    if(e[10]==='AAM'&&e[12]?.[0]==='launch')addTo(raw.airClearance,e[3],e);
    if(e[2]==='weapons'&&e[4].startsWith('Release · '))raw.airReleases.set(e[3],e);
    if(e[2]==='weapons'&&/^(Hit|Miss|No effect) · /.test(e[4]))addTo(raw.deliveryResults,e[3],e);
    if(e[10]==='ARM'&&e[12]?.[0]==='launch')addTo(raw.armLaunches,e[3].split('/member/')[0],e);
    const mount=e[10]==='ARM'?e[6]:e[3];
    if(['ARM','SAM','AAA'].includes(e[10])&&raw.objects.get(mount)?.layer==='equipment')addTo(raw.mountActions,mount,e);
    if((e[2]==='sorties'&&['Acquire','Switch target','Hold fire','Reacquire','Defensive break','Contact faded'].includes(e[4]))||
       e[10]==='AAM'||e[10]==='gun')addTo(raw.airDecisions??=new Map(),e[3],e);
    if(e[4]==='Air encounter'){
      const group=e[3].split('/').slice(0,2).join('/');
      (raw.airEncounters??=new Map());
      if(!raw.airEncounters.has(group))raw.airEncounters.set(group,[]);
      raw.airEncounters.get(group).push(e);
    }
    if(e[4]==='Battery orders'){
      const site=raw.objects.get(e[3]);
      if(site)(site.batteryOrders??=[]).push(e);
    }
    // Old runner entries are actual actions. A crew report that mentions chaff is not a release.
    if(e[2]==='crew'&&['\ndispenses chaff','\nfires flares'].includes(e[5])&&e[4].endsWith(' · event')){
      const id=aircraft.get(e[3]+'/'+e[4].split(' · ')[0]);
      if(!id)continue;
      e[2]='countermeasures';e[3]=id;e[10]=e[5].includes('chaff')?'chaff':'flares';
      e[4]=raw.objects.get(id).name+' · '+e[5].trim();e[5]='Recorded release · count unavailable';
      const states=raw.objects.get(id).states, s=states[upper(states,e[1])-1];
      if(s&&s[3]!=null&&!inactive(s))for(let j=0;j<3;j++)e[7+j]=s[3+j];
    }
    if(e[2]==='jamming'&&e[11]&&!e[6]&&e[3].endsWith('/post')){
      const id=aircraft.get(e[3].slice(0,-5)+'/'+e[11][0][0]);
      if(id)e[6]=id;
    }
    if(e[2]==='radio'&&e[11]&&!e[6]){
      const scenario=scenes.get(e[3]), speaker=scenario&&getRef(scenario.speakers,e[11][0][0]);
      if(speaker)e[6]=aircraft.get(e[3]+'/'+speaker)||'';
    }
    if(!['jamming','countermeasures','sightings','alerts','reports','radio'].includes(e[2]))continue;
    if(e[2]==='radio'&&!isAirCall(e)&&!/^(threat_call|report|request)\n/.test(e[5]))continue;
    for(const id of new Set([e[3],e[6]]))if(airAsset(raw.objects.get(id)))addTo(raw.activity,id,e);
  }
}
function rangeProfile(o,s,altitude){
  if(!o||s?.[3]==null||inactive(s)||isDead(s))return;
  let data=o.ranges;
  if(o.plot){
    // Never join a staff estimate to the objective unit (even for a ghost with an identical name).
    if(o.layer!=='defence'||s[11][17]!=='staff')return;
    const type=s[8].match(/(?:^|\n)Assessed system ([\w-]+)/)?.[1]||'';
    const reported=s[8].match(/(?:^|\n)Assessed radius (\d+) m/)?.[1];
    data=[type,reported?Number(reported):getRef(catalog.nominal,type)];
  }
  if(!data)return;
  const [system,fire,points]=data;
  // These fixed sites carry a single game range. EWR has no weapon ring.
  if(!o.plot&&/^(nato|warsaw_pact)_watch_/.test(o.id))
    return {o,s,system,fire:0,search:fire,height:null,radar:system,variable:false};
  const searchTable=points??(system==='osa'?catalog.osa[2]:null);
  const radar=system==='s75m2'||system==='s75'?'p18':system==='s125m1'||system==='s125'?'p15':system;
  let search=getRef(catalog.radars,radar)||0, height=null;
  if(searchTable?.length){
    const low=searchTable[0],high=searchTable.at(-1);
    height=rangeHeight==='low'?low[0]:rangeHeight==='high'||altitude==null?high[0]:clamp(altitude,low[0],high[0]);
    let a=low;
    for(const b of searchTable){
      if(b[0]>=height){search=a[1]+(b[1]-a[1])*(height-a[0])/Math.max(1,b[0]-a[0]);break}
      a=b;
    }
  }
  if(!fire&&!search)return;
  return {o,s,system,fire:fire||0,search,height,radar,variable:!!searchTable?.length};
}
function defenceSite(o){
  return o?.layer==='equipment'&&!o.ranges?log.objects.get(o.parent):o;
}
function inspectingPlane(){
  const o=log.objects.get(selected);
  if(airAsset(o))return o;
  const observer=log.objects.get(perspective);
  if(airAsset(observer)&&(!o||o.plot))return observer;
  const pin=log.objects.get(pinned);
  if(airAsset(pin))return pin;
}
function rangeContext(event){
  const plane=inspectingPlane(), pos=sample(plane);
  const picked=defenceSite(log.objects.get(selected||perspective));
  const casualty=event?.[2]==='kills'?event:null;
  const shooter=casualty&&!knownView()?defenceSite(log.objects.get(casualty[6])):null;
  const target=airborne(plane,pos)?pos:null;
  return {plane,target,picked,shooter,altitude:target?.[5]??null};
}
function rangeSites(ctx){
  const list=[], all=isOn('allRings'), auto=isOn('autoRings')&&ctx.target;
  if(!isOn('fireRing')&&!isOn('searchRing'))return list;
  const seen=new Set();
  // One TELAR may have a vehicle, launcher and linked station in the same capture.
  const sensorKey=o=>{
    const ref=recording.observers.get(o.id);
    if(!ref)return o.id;
    const vehicle=recording.observers.get(ref.vehicle);
    const peer=recording.observers.get(ref.sensor);
    return vehicle?.sensor||peer?.sensor||ref.sensor||o.id;
  };
  const add=(o,manual)=>{
    if(!o||!visible(o)||seen.has(sensorKey(o)))return;
    const p=rangeProfile(o,sample(o),ctx.altitude);
    if(!p)return;
    const {s}=p;
    const distance=ctx.target?Math.hypot(s[3]-ctx.target[3],s[4]-ctx.target[4]):Infinity;
    if(!manual&&!all){
      if(o.layer==='equipment'&&o.ranges)return;
      if(!auto||o.side===ctx.plane.side||o.side==='scene'||ctx.plane.side==='scene')return;
      if(['Mobile','Moving','Halted','On the road','Redeploying','Changing position'].includes(s[6]))return;
    }
    const search=isOn('searchRing')&&p.search&&(manual||all||distance<=p.search);
    const fire=isOn('fireRing')&&p.fire&&(manual||all||distance<=p.fire);
    if(!search&&!fire)return;
    seen.add(sensorKey(o));list.push({...p,distance,manual,showSearch:!!search,showFire:!!fire});
  };
  add(ctx.shooter,true);add(ctx.picked,true);
  const pin=defenceSite(log.objects.get(pinned));
  if(pin&&!auto)add(pin,true);
  if(all||auto)for(const o of log.objects.values()){
    if(!o.ranges&&!(o.plot&&o.layer==='defence'))continue;
    add(o,false);
  }
  return list.sort((a,b)=>Number(b.manual)-Number(a.manual)||a.distance-b.distance);
}
function selectedLoss(){
  if(focusEvent?.[2]==='kills')return focusEvent;
  if(knownView())return;
  const s=sample(log.objects.get(selected)), losses=recording.casualties.get(selected);
  if(s&&isDead(s)&&losses)return losses[upper(losses,now)-1];
}
function drawRanges(c,X,Y){
  const ctx=rangeContext(selectedLoss());
  rangeRings=rangeSites(ctx);
  c.save();
  const drawn=new Set();
  for(const p of rangeRings){
    const x=X(p.s[3]), y=Y(p.s[4]);
    const ring=(r,k)=>{
      const key=[Math.round(x),Math.round(y),Math.round(r*z),k].join('/');
      if(drawn.has(key)||!Number.isFinite(r)||r<=0)return;
      drawn.add(key);
      c.lineWidth=p.manual?1.2:1;
      c.globalAlpha=p.manual?.59:ctx.target?.34:.22;
      c.strokeStyle=k==='search'?'#9fcff3':'#ffcb8d';
      c.setLineDash(k==='search'?[6,6]:[]);
      c.beginPath();c.arc(x,y,z*r,0,Math.PI*2);c.stroke();
    };
    if(p.showSearch)ring(p.search,'search');
    if(p.showFire)ring(p.fire,'fire');
  }
  c.restore();
}
function fitRanges(profile){
  const r=Math.max(isOn('searchRing')?profile.search:0,isOn('fireRing')?profile.fire:0);
  if(!r)return;
  follow=followEye=false;
  cx=profile.s[3];cy=profile.s[4];
  z=.39*Math.min(map.clientWidth,map.clientHeight)/r;
  drawMap();
}
function rangeReadout(box,p){
  const row=el('div',box,null,'ranges');
  if(p.o.plot)el('small',row,'Estimated · reported position');
  if(p.search&&isOn('searchRing')){
    const title=['p14','p18','p15','p19','p40'].includes(p.radar)?p.radar.toUpperCase().replace('P','P-')+' ':'';
    el('span',row,(p.radar==='prv11'?'Height reference ':title+'Search ')+km(p.search)+(p.height!=null?' at '+Math.round(p.height)+' m':''),'searchRange');
  }
  if(p.fire&&isOn('fireRing'))el('span',row,'Engage '+km(p.fire),'fireRange');
  row.title='Nominal game limits. Terrain, readiness, emissions, aspect, height and jamming can change the outcome.';
  if(row.childElementCount)button(row,'Fit ranges',()=>fitRanges(p));
  if(p.variable&&isOn('searchRing')){
    const b=button(row,rangeHeight==='low'?'Low reference':rangeHeight==='high'?'High reference':'Auto height',()=>{
      rangeHeight=rangeHeight==='auto'?'low':rangeHeight==='low'?'high':'auto';
      current=null;seek(now);
    });
    b.title='Cycle aircraft altitude, low and high reference heights';
  }
}


function pinAsset(id){
  pinned=id;
  const node=$('pin');
  node.hidden=!id;
  if(id){node.textContent='◆ '+name(id)+'  ×';node.title='Unpin '+name(id)}
  current=null;
}
$('pin').onclick=()=>{pinAsset('');seek(now)};
function crewEvidence(o,air=false){
  const observations=[];
  const ids=new Set([o.id]);
  if(!knownView()&&o.mirror)ids.add(o.mirror);
  const plots=knownView()?log.tracks:[...ids].flatMap(id=>recording.byObserver.get(id)||[]);
  for(const plot of plots){
    if(!ids.has(plot.observer))continue;
    const s=sample(plot);
    if(!s||away(s))continue;
    const a=s[11];
    if(air?a[5]==='air':a[5]==='army'||a[5]==='defence'||a[5]==='civil'||a[5]==='freight'||a[5]==='depots'||a[5]==='fields')
      observations.push({plot,s,a});
  }
  return observations;
}
function isAirCall(e){
  return e[2]==='radio'&&/^(No copy · )?(Flight net|Ground control warning|AWACS warning|Flight lead · air report|(?:Pilot|GCI) · .+)$/.test(e[4]);
}
function activities(o){
  // A private aircraft perspective can see its own releases and its outgoing transmissions.
  // A listener, an intercept and a staff delivery are separate records.
  const events=recording.activity.get(o.id)||[];
  return events.slice(0,upper(events,now)).filter(e=>isOn('log/'+e[2])&&
    (e[2]!=='radio'||isOn('radio'))&&
    !(knownView()&&isAirCall(e)&&e[4].startsWith('No copy · '))&&(!knownView()||
    o.id===perspective&&(e[2]==='countermeasures'||e[2]==='radio'||e[2]==='alerts'&&e[10]==='sent'||
    e[2]==='jamming'&&e[5].includes('Emitter state only'))));
}
function activityLabel(e){
  if(isAirCall(e)){
    if(knownView())return (e[6]===perspective?'Received · ':'Sent · ')+e[4];
    return e[4]+' · '+e[3]+' → '+e[6];
  }
  if(e[2]==='radio')return (e[5].includes('Dropped before')?'Unsent · ':'On air · ')+e[4];
  return e[4];
}
function activeJammers(events){
  const active=new Set();
  for(const e of events)if(e[2]==='jamming'&&e[5].includes('Emitter state only')){
    const id=e[4].replace(/ (transmitting|silent)$/,'');
    if(e[4].endsWith(' transmitting'))active.add(id);else active.delete(id);
  }
  return active;
}
// A pinned comparison never uses a hidden unit to identify a plot or resolve a measurement.
function equipmentReadout(o,s){
  if(!o.parts||!s||!s[8].includes('Launcher stock'))return s[8];
  let mounts=0,loaded=0,working=0,directors=0,active=0;
  for(const id of o.parts){
    const part=log.objects.get(id), at=sample(part);
    if(!at||part.roster)return s[8];
    if(part.role==='guidance'){directors++;if(at[6]==='In position')active++;}
    const rounds=at[8].match(/Ready (\d+)\//);
    if(!rounds)continue;
    mounts++;loaded+=Number(rounds[1]);
    if(at[6]==='In position')working+=Number(rounds[1]);
  }
  return mounts?s[8].replace(/Launcher stock \d+/,'Launcher stock '+loaded+' · available '+(!directors||active?working:0)):s[8];
}
function comparison(box,o,s){
  const pin=log.objects.get(pinned), ps=sample(pin);
  if(!pin||!o||pin===o||!visible(pin)||!visible(o)||ps?.[3]==null||s?.[3]==null||inactive(s)||inactive(ps))return;
  const d=Math.hypot(s[3]-ps[3],s[4]-ps[4]);
  const row=el('div',box,null,'observed pair');
  const plane=airAsset(o)?o:airAsset(pin)?pin:null;
  const site=defenceSite(plane===o?pin:o);
  const p=plane&&site&&visible(site)&&rangeProfile(site,sample(site),sample(plane)[5]);
  const title=button(row,'◆ '+pin.name+' · '+km(d),()=>{
    pause();follow=followEye=false;
    cx=(s[3]+ps[3])/2;cy=(s[4]+ps[4])/2;
    if(d)z=clamp(.66*Math.min(map.clientWidth,map.clientHeight)/d,.00001,12);
    current=null;seek(now);
  });
  title.title='Horizontal separation · frame both positions';
  if(!p)return;
  const limits=[];
  if(isOn('searchRing')&&p.search)limits.push('Search '+km(p.search)+(d<=p.search?' · inside':' · outside'));
  if(isOn('fireRing')&&p.fire)limits.push('Engage '+km(p.fire)+(d<=p.fire?' · inside':' · outside'));
  if(limits.length)el('div',row,(p.o.plot?'Estimate · ':'')+limits.join('   /   '));
  if(knownView())return;
  const siteIds=new Set([site.id,recording.observers.get(site.id)?.sensor].filter(Boolean));
  const fixes=incomingEvidence(plane).filter(({plot})=>siteIds.has(plot.observer));
  const method=fixes.map(({a})=>sensorName(a[19])||a[8]);
  el('div',row,method.length?[...new Set(method)].join(' · '):'No current sensor plot recorded for this pair.');
  const ready=equipmentReadout(site,p.s).match(/Launcher stock [^\n]+/)?.[0];
  if(ready)el('small',row,site.name+' · '+p.s[6]+' · '+ready);
}
function incomingEvidence(plane){
  if(knownView())return [];
  const result=[];
  for(const id of [plane.id,plane.mirror].filter(Boolean)){
    for(const plot of recording.assessments.get(id)||[]){
      const s=sample(plot);
      if(!s||away(s)||plot.scope!=='local'||!plot.observer)continue;
      const a=s[11];
      if(a[4]!==id||a[10]==='Own return')continue;
      result.push({plot,a});
    }
  }
  return result;
}
function aircraftDetails(box,o,s,e){
  if(!knownView()&&o?.side==='enemy'&&o.layer==='fields'&&isOn('log/sorties')){
    const rows=log.events.filter(r=>r[1]<=now&&r[3]===o.id&&['Departure','Recovery','Alert launch'].includes(r[4]));
    const departures=rows.filter(r=>r[4]==='Departure');
    const live=departures.filter(r=>{
      const flight=log.objects.get(r[6]);
      return flight&&airborne(flight,sample(flight));
    });
    const panel=el('div',box,null,'observed tasking');
    el('small',panel,'Flight activity · '+departures.length+' launched · '+live.length+' airborne');
    for(const r of live){
      const flight=log.objects.get(r[6]);
      button(panel,clock(r[1])+' · '+flight.name+' · '+flight.kind,()=>inspect(flight.id));
    }
    for(const r of rows.slice(-4).reverse()){
      button(panel,clock(r[1])+' · '+r[4]+' · '+r[5],()=>showEvent(r));
    }
  }
  if(s&&o.slot&&!o.shared&&!knownView())el('small',box,'Formation track · '+(isDead(s)||inactive(s)?'last position':(s.motionTime??s[1])===now?'recorded point':'between recorded points'));
  if(s&&o.members&&!knownView()&&isOn('log/sorties'))for(const id of o.members){
    const member=log.objects.get(id),at=sample(member);
    if(at&&airborne(member,at)&&upper(recording.airStores.get(id)||[],now)>0){
      const row=el('div',box,null,'memberOrders');el('small',row,member.name);airReadiness(row,member,at);
    }
  }
  if(s&&airAsset(o)&&!o.members)airReadiness(box,o,s);
  if(!knownView()&&o?.id.startsWith('raid/')&&isOn('log/plans')){
    const task=recording.tasking?.get(o.id.split('/').slice(0,2).join('/'));
    if(task&&task.order[1]<=now){
      const brief=el('div',box,null,'observed tasking');
      el('small',brief,'Air tasking · '+task.order[4]);
      const lines=task.order[5].split('\n');
      el('div',brief,lines[0]);
      for(const message of lines.slice(1)){
        if(/staff judgement|Route estimate|feint from|decoys ahead|Photo run|Collection flight|Priority ·|Zone |Relief pair|fighter cover|visible diversion|low transit|assemble and recover/.test(message))el('div',brief,message);
      }
      for(const flight of task.departures){
        const role=recording.objects.get(flight[3])?.kind||'Flight';
        button(brief,clock(flight[1])+' · '+role+' · '+flight[4],()=>showEvent(flight));
      }
    }
  }
  if(!knownView()&&o?.layer==='fleet'&&s?.[6]==='Lost'&&s[8].includes('Shot down by ')){
    const kill=log.events.find(x=>x[1]===s[1]&&x[2]==='kills'&&x[3]===o.id);
    const type=s[8].match(/Shot down by (\S+)/)?.[1];
    if(kill&&type&&/^raid\/\d+$/.test(kill[6])){
      const candidates=[...log.objects.values()].filter(a=>a.parent===kill[6]&&a.name.endsWith(' · '+type));
      for(const a of candidates){
        const at=sample(a,s[1]);if(!at||at[3]==null||inactive(at))continue;
        const km=Math.hypot(...at.slice(3,6).map((v,i)=>v-s[i+3]))/1000;
        const panel=el('div',box,null,'parts');
        el('small',panel,'Legacy attribution · matching flight, individual shooter and launch unrecorded');
        button(panel,a.name+' · '+km.toFixed(1)+' km',()=>{
          pinAsset(o.id);inspect(a.id,null,false);seek(s[1],true);
          frameWeapon({start:s[1],stop:s[1],from:s.slice(3,6),to:at.slice(3,6)});seek(s[1],true);
        });
      }
    }
  }
  if(o?.id.startsWith('raid/')&&!knownView()){
    const events=log.airEncounters?.get(o.id.split('/').slice(0,2).join('/'));
    if(events?.length){
      const panel=el('div',box,null,'parts encounters');
      el('small',panel,'Package encounters · '+events.length);
      for(const event of events)button(panel,clock(event[1]),()=>showEvent(event)).title=event[5];
    }
  }
  if(o&&s&&s[3]!=null&&!inactive(s)){
    button(box,pinned===o.id?'Unpin':'Pin',()=>{pinAsset(pinned===o.id?'':o.id);seek(now)},'pinAsset').title='Keep this unit for a two-asset comparison';
  }
  if(pinned)comparison(box,o,s);
  if(airAsset(o)&&isOn('sensors')){
    if(sensorEnabled('rwr')&&isOn('log/contacts')&&s&&!isDead(s)&&!inactive(s)){
      const warnings=[];
      for(const plot of (knownView()?log.tracks:recording.byObserver.get(o.id)||[])){
        if(plot.observer!==o.id||plot.states[0]?.[11][19]!=='rwr')continue;
        const at=sample(plot);
        if(!at||away(at))continue;
        const a=at[11];
        // A quadrant lamp cannot tell the pilot how many emitters lit it.
        if(knownView()&&a[8]==='SPO-10'){
          const i=warnings.findIndex(b=>b[20]===a[20]);
          if(i>=0){
            if(a[10]==='Lock')warnings[i]=a;
            continue;
          }
        }
        warnings.push(a);
      }
      if(warnings.length){
        const row=el('div',box,null,'observed rwr');
        const quadrant=warnings[0][8]==='SPO-10';
        const header=el('small',row,'RWR · '+warnings[0][8]+' · '+warnings.length+
          (quadrant?' · quadrant only, no range':' · signal strength'));
        header.title=quadrant?'No emitter identification, range or separate launch indication.':
          'Strength depends on transmitter power as well as distance. It is not a measured range.';
        const rank={Guidance:0,Lock:1,Search:2};
        for(const a of warnings.sort((x,y)=>rank[x[10]]-rank[y[10]])){
          const sector=a[8]==='SPO-10';
          const bearing=(Math.round(a[20]/1000)+360)%360;
          const direction=(sector?'Sector centred on ':'Bearing ')+String(bearing).padStart(3,'0')+'°';
          const label=a[16].slice(a[8].length+3)
            .replace('agm88a_class_harm','AGM-88A HARM').replace('agm78b_class_standard_arm','AGM-78B Standard ARM')
            .replace('agm45_class_7','AGM-45 Shrike -7 (Mk 37)')
            .replace('agm45_class_ef','AGM-45 Shrike (E/F)').replace('agm45_class_g','AGM-45 Shrike (G)').replace('agm45_class_i','AGM-45 Shrike (I)')
            .replace('agm45_class_shrike','AGM-45 Shrike (broad)').replace('agm88a_class_legacy','AGM-88A HARM (legacy)')
            .replace('kh58_class_low','Kh-58 (low)').replace('kh58_class_high','Kh-58 (high)').replace('kh58_class','Kh-58 (middle)')+' · '+direction;
          if(!knownView()&&a[4]&&log.objects.has(a[4])){
            const b=button(row,label+' → '+name(a[4]),()=>{pinAsset(o.id);inspect(a[4],null,false)});
            b.title='Inspect emitter in objective truth. The pilot only receives the warning on the left.';
          }else el('div',row,!knownView()&&!a[4]?label+' · false alarm':label);
        }
      }
    }
    const incoming=incomingEvidence(o).filter(({a})=>a[19]!=='rwr'&&sensorEnabled(a[19]));
    if(incoming.length){
      const row=el('div',box,null,'observed incoming');
      for(const {plot,a} of incoming.slice(0,4)){
        const origin=sensorSource(plot), label=sensorName(a[19])||a[10];
        const line=(origin?name(origin):a[8])+' · '+label+(a[10]==='Identified'?' · identified':'');
        if(origin)button(row,line,()=>{pinAsset(o.id);inspect(origin,null,false)}).title='Compare with observer';
        else el('div',row,line);
      }
      if(incoming.length>4)el('small',row,'+'+(incoming.length-4)+' other observations');
    }
  }
  const ctx=rangeContext(e);
  const site=ctx.shooter||ctx.picked;
  const profile=site&&visible(site)&&rangeProfile(site,sample(site),ctx.altitude);
  if(profile){
    if(site!==o)el('small',box,(ctx.shooter?'Credited to ':'Part of ')+site.name,'siteName');
    rangeReadout(box,profile);
  }
  const battery=o?.positioned?log.objects.get(o.parent):o;
  if(battery?.batteryOrders&&!knownView()){
    const orders=battery.batteryOrders, order=orders[upper(orders,now)-1];
    if(order){
      const panel=el('div',box,null,'parts batteryDuty');
      el('small',panel,'Last battery order · '+clock(order[1]));
      button(panel,order[5],()=>showEvent(order));
      if(log.objects.has(order[6]))button(panel,'Inspect supported formation',()=>inspect(order[6]));
    }
  }
  if(o?.positioned&&!knownView()){
    const panel=el('div',box,null,'parts roadHistory');
    button(panel,'Battery roster',()=>inspect(o.parent));
    const legs=o.states.filter((a,i)=>a[10]&&!o.states[i-1]?.[10]);
    if(legs.length){
      const select=el('select',panel);
      select.setAttribute('aria-label','Jump to march');
      select.add(new Option('March history · '+legs.length,''));
      for(const a of legs)select.add(new Option(clock(a[1]),String(a[1])));
      select.onchange=()=>{if(select.value){pause();follow=true;seek(Number(select.value),true)}};
    }
  }
  if(o?.layer==='equipment'&&!knownView()&&o.parent&&log.objects.has(o.parent)){
    const group=log.objects.get(o.parent);
    button(box,'↖ '+group.name,()=>inspect(group.id,null,true));
    const action=recording.mountActions?.get(o.id);
    const item=action?.[upper(action,now)-1];
    if(item)button(box,(item[6]===o.id?'Incoming ARM':item[4])+' · '+clock(item[1],false,true),()=>{pause();showEvent(item)});
  }
  if(!knownView()&&o&&isOn('equipment')&&(o.parts||o.layer==='equipment')){
    const orders=recording.watchOrders?.get(o.layer==='equipment'?o.parent:o.id);
    const order=orders?.[upper(orders,now)-1];
    if(order){
      const jump=button(box,order[4]+' · received '+clock(order[1]),()=>{pause();showEvent(order)});
      jump.title=order[5];
    }
  }
  if(o?.parts&&isOn('equipment')){
    const panel=el('div',box,null,'parts');
    el('small',panel,(log.objects.get(o.parts[0])?.role==='section'?'Target sections':'Equipment')+' · '+o.parts.length+(log.objects.get(o.parts[0])?.positioned?' · estimated positions':' · schematic'));
    for(const id of o.parts){
      const part=log.objects.get(id), state=sample(part);
      if(!state||!visible(part))continue;
      const load=state[8].match(/Ready (\d+\/\d+)/)?.[1];
      const bursts=state[8].match(/Bursts fired (\d+)/)?.[1];
      const mode=['No diesel','No power','Local sights','No search cue','No fire control'].includes(state[6])?' · '+state[6]:
        state[8].includes('Reload blocked')?' · reload blocked':state[8].includes('Command link down')?' · local only':'';
      const note=state[6]==='Disabled'?' · disabled':state[6]==='Site inactive'?' · inactive':load?' · '+load:bursts?' · '+bursts+' bursts':'';
      const history=!knownView()&&state[6]==='In position'&&isOn('log/sorties')?recording.groundRadar?.get(id):null;
      const radar=history?.[upper(history,now)-1];
      const duty=['Local reserve','Packing','Transferring','Checking in'].includes(state[6])?' · '+state[6]:
        radar?' · '+radar[5].split(' · ')[0].toLowerCase():'';
      const attachment=!knownView()&&state[8].includes('Attached from ')?' · attached':'';
      button(panel,part.name+note+mode+duty+attachment+(state[6]==='Redeploying'?' · moving':''),()=>{
        if(part.positioned&&!knownView())z=Math.max(z,Math.min(map.clientWidth,map.clientHeight)/900);
        inspect(id,null,!!part.positioned);
      }).title=state[8];
    }
    if(log.objects.get(o.parts[0])?.roster)el('small',panel,'Roster only · individual states unavailable');
  }
  if(!airAsset(o)||!s)return;
  const sites=rangeSites(ctx).filter(p=>p.o.side!==o.side&&p.distance<=Math.max(p.search,p.fire));
  if(sites.length){
    const row=el('div',box,null,'observed');
    el('small',row,'Within nominal range · '+sites.length);
    for(const p of sites.slice(0,3)){
      const reason=p.showFire&&p.distance<=p.fire?'Engage':'Search';
      const b=button(row,reason+' · '+km(p.distance)+' · '+p.o.name,()=>{pinAsset(o.id);inspect(p.o.id,null,false)});
      b.title='Show site and retain this aircraft for comparison';
    }
  }
  const airContacts=crewEvidence(o,true);
  if(airContacts.length&&isOn('log/contacts')){
    const panel=el('div',box,null,'observed airContacts');
    el('small',panel,'Local air contacts · '+airContacts.length);
    for(const {plot,s:fix,a} of airContacts.sort((u,v)=>v.a[9]-u.a[9]).slice(0,5)){
      const who=knownView()?plot:log.objects.get(a[4]);
      const evidence=a[7]==='Possible contrail'?a[7]:sensorName(a[19])||a[8];
      const line=clock(a[9],false,true)+' · '+evidence+' · '+fix[6]+' · '+(who?.name||a[7]);
      if(who)button(panel,line,()=>{pinAsset(o.id);inspect(who.id,null,false)});
      else el('div',panel,line);
    }
  }
  const contacts=crewEvidence(o);
  if(contacts.length&&isOn('log/sightings')){
    const row=el('div',box,null,'observed');
    el('small',row,'Ground picture · '+contacts.length);
    for(const {s:fix,a} of contacts.slice(0,5)){
      const who=!knownView()&&a[4]&&log.objects.get(a[4]);
      el('div',row,fix[6]+' · '+(sensorName(a[19])||a[8])+' · '+a[7]+
        (who?' → '+who.name:'')+' · '+clock(a[9],false,log.scene));
    }
  }
  const list=activities(o);
  if(list.length){
    const row=el('div',box,null,'observed aircraftActivity');
    const jams=activeJammers(list);
    if(jams.size)el('div',row,'Jamming · '+[...jams].join(', '),'fireRange');
    for(const item of list.slice(-3).reverse()){
      const line=clock(item[1],false,log.scene)+' · '+activityLabel(item);
      const b=button(row,line,()=>{pause();seek(item[1],true)});
      b.title=item[5];
    }
    const alerts=list.filter(item=>['radio','alerts'].includes(item[2]));
    if(alerts.length&&!list.slice(-3).includes(alerts.at(-1)))el('small',row,activityLabel(alerts.at(-1)));
  }
  if(!knownView()&&contacts.length&&!list.some(item=>['radio','alerts'].includes(item[2])))
    el('small',box,'No linked transmission recorded through this time.');
}
function drawAircraftActivity(c,X,Y,tag){
  const plane=inspectingPlane(), p=sample(plane);
  if(!plane||!visible(plane)||!p||!isOn('airNotes'))return;
  c.save();
  const events=activities(plane);
  const hold=log.scene?6500:60000;
  const labels=[];
  // Keep a copied smoke warning readable while both chaff and flares fire.
  // Preserve the speaker's frame of reference for a wingman's call.
  let warning;
  for(let i=events.length-1;i>=0&&events[i][1]>=now-8000;--i){
    const e=events[i];
    if(e[2]!=='radio'||e[4]!=='Pilot · Smoke in the air')continue;
    const who=e[3]===plane.id?'':(knownView()?'Received':airLabel(name(e[3]).split(' · ')[0]))+' · ';
    warning=e;
    labels.push(who+'Smoke in the air · '+e[5].split(' · ')[0]);
    break;
  }
  for(let i=events.length-1;i>=0&&events[i][1]>=now-hold;--i){
    const e=events[i], age=(now-e[1])/hold;
    if(e[2]==='countermeasures'&&e[7]!=null){
      const x=X(e[7]),y=Y(e[8]);
      c.globalAlpha=1-age*.8;
      c.fillStyle=e[10]==='flares'?gold:'#c9def9';
      for(let k=-2;k<=2;k++){
        const dx=k*(4+age*3),dy=(k%2)*5+2*age;
        if(e[10]==='flares'){
          c.beginPath();c.arc(x+dx,y+dy,2,0,Math.PI*2);c.fill();
        }else c.fillRect(x+dx,y+dy,1.4,4);
      }
      c.globalAlpha=1;
    }
    if(warning&&e[3]===warning[3]&&e[1]===warning[1]&&e[4]===warning[4])continue;
    if(labels.length<2){
      const direction=e[2]==='radio'&&e[5].match(/my [0-9]+ o'clock (?:low|level|high)/)?.[0];
      const origin=e[3]===plane.id?'':(knownView()?'Received':airLabel(name(e[3])))+' · ';
      const label=direction?origin+e[4].replace('Pilot · ','')+' · '+direction:activityLabel(e);
      if(!labels.includes(label))labels.push(label);
    }
  }
  if(activeJammers(events).size)labels.unshift('Jammer on');
  if(p[3]!=null&&labels.length)tag(X(p[3])+12,Y(p[4])+18,labels.slice(0,2).join(' · '),gold,25);
  // Circle the observer's estimated ground point. Only objective inspection may identify its owner.
  if(isOn('log/sightings')&&isOn('sensors'))for(const {s,a} of crewEvidence(plane)){
    if(s[3]==null||!sensorEnabled(a[19]))continue;
    const x=X(s[3]),y=Y(s[4]);
    c.strokeStyle='#f5d9b599';c.lineWidth=1;
    c.beginPath();c.arc(x,y,6,0,Math.PI*2);c.stroke();
    tag(x+9,y-12,s[6]+' · '+a[7],gold,13);
  }
  c.restore();
}
function arrangeEquipment(o,s,x,y,c){
  if(o.positioned)return [x,y];
  const parent=log.objects.get(o.parent);
  const siblings=parent?.parts;
  if(!siblings)return;
  const k=siblings.indexOf(o.id), angle=k*2*Math.PI/siblings.length-Math.PI/2;
  const radius=Math.min(105,Math.max(50,siblings.length*7));
  const u=x+radius*Math.cos(angle),v=y+radius*Math.sin(angle);
  c.save();c.lineWidth=1;c.strokeStyle='#b8c9cc4a';c.setLineDash([2,4]);
  c.beginPath();c.moveTo(x,y);c.lineTo(u,v);c.stroke();c.restore();
  return [u,v];
}
