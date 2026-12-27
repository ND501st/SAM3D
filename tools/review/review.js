'use strict';
// The raw records are immutable. Seeking never mutates a saved simulation.
const $ = id => document.getElementById(id);
function el(tag, parent, text, cls) {
  const n = document.createElement(tag);
  if (cls) n.className = cls;
  if (text != null) n.textContent = text;
  parent.append(n);
  return n;
}
function button(parent, text, click, cls) {
  const n = el('button', parent, text, cls);
  n.onclick = click;
  return n;
}
function options(id, values, active) {
  const s = $(id);
  s.replaceChildren();
  for (const [v, name] of values) s.add(new Option(name, v));
  s.value = String(active);
  if (s.selectedIndex < 0) s.selectedIndex = 0;
}
const H=3600000, D=24*H, mint='#68decf', red='#ff857a', gold='#f6c274', blue='#8cbfff';
const clamp=(x,a,b)=>Math.max(a,Math.min(b,x));
const pad=n=>String(Math.floor(n)).padStart(2,'0');
const faction={nato:'NATO',warsaw_pact:'Warsaw Pact',rebels:'Rebels',neutral:'Neutral',scenario:'Local action',world:'World'};
const runNames={
  ...Object.fromEntries(['pact','nato'].flatMap(key=>Array.from({length:14},(_,j)=>
    ['front-'+key+'-'+(j+1),(key==='pact'?'Pact':'NATO')+' · front comparison · day '+(j+1)]))),
  ...Object.fromEntries(Array.from({length:14},(_,j)=>
    ['front-nato13-'+(j+1),'NATO · seed 13 · day '+(j+1)])),
  'field-cycle':'Relief and rebuilding · 7 days',
  'rear-outage':'Rear outage drill · 7 days',
  'rear-pressure':'Pact · relief under fire · day 2',
  'ground-warfare':'Pact advance · 24 h','counterattack':'Noric front · 96 h',
  'nato-screen':'NATO covering force · 24 h','nato-advance':'NATO advance · day 5',
  'rava-line':'Rava Front · 24 h','pact-support':'Pact air support · day 2',
  'rava-aa':'Rava · vehicle AA · seed 13',
  'nato-cas':'NATO · A-10A support','pact-cas':'Pact · Su-25 support',
  'rocket-support':'Rocket attacks',
  'stores-nato':'NATO · Individual stores · 24 h','stores-warsaw pact':'Warsaw Pact · Individual stores · 24 h',
  'stores-neutral':'Noric Republic · Individual stores · 24 h','stores-rebels':'Rava Front · Individual stores · 24 h',
  'theatre-nato':'NATO · Outer theatre · 24 h','theatre-warsaw pact':'Warsaw Pact · Outer theatre · 24 h',
  'tactical-nato':'NATO · Pilot radio · 24 h','tactical-warsaw pact':'Warsaw Pact · Pilot radio · 24 h',
  'radar-7-nato':'NATO · Radar · Seed 7 · Coarse','radar-7-warsaw pact':'Warsaw Pact · Radar · Seed 7 · Coarse',
  'radar-9-nato':'NATO · Radar · Seed 9 · Coarse','radar-9-warsaw pact':'Warsaw Pact · Radar · Seed 9 · Coarse',
  'radar-nato':'NATO · Radar network · 24 h','radar-warsaw pact':'Warsaw Pact · Radar network · 24 h',
  'radar-neutral':'Noric Republic · Radar network · 24 h','radar-rebels':'Rava Front · Radar network · 24 h',
  'navigation-7-nato':'NATO · Seed 7 · Coarse tracks','navigation-9-nato':'NATO · Seed 9 · Coarse tracks',
  'navigation-7-warsaw pact':'Warsaw Pact · Seed 7 · Coarse tracks','navigation-9-warsaw pact':'Warsaw Pact · Seed 9 · Coarse tracks',
  'navigation-nato':'NATO · Navigation · 24 h','navigation-warsaw pact':'Warsaw Pact · Navigation · 24 h',
  'navigation-neutral':'Noric Republic · Navigation · 24 h','navigation-rebels':'Rava Front · Navigation · 24 h',
  'tasking-neutral':'Noric Republic · Coarse tracks','tasking-rebels':'Rava Front · Coarse tracks','s7-nato':'NATO · Seed 7 · Coarse tracks','s7-warsaw pact':'Warsaw Pact · Seed 7 · Coarse tracks','s9-nato':'NATO · Seed 9 · Coarse tracks','s9-warsaw pact':'Warsaw Pact · Seed 9 · Coarse tracks','tasking-nato':'NATO · Air planning · 24 h','tasking-warsaw pact':'Warsaw Pact · Air planning · 24 h','rwr-nato':'NATO · Radar warnings · 24 h','rwr-warsaw pact':'Warsaw Pact · Radar warnings · 24 h','merge-nato':'NATO · Individual engagements · 24 h','merge-warsaw pact':'Warsaw Pact · Individual engagements · 24 h','relay-nato':'NATO · Flight network · 24 h','relay-warsaw pact':'Warsaw Pact · Flight network · 24 h','u4-nato':'NATO · Ground vehicles · 14 days','u4-warsaw pact':'Warsaw Pact · Ground vehicles · 14 days','tracked-nato-6':'NATO · 14 days · Individual tracks','tracked-warsaw pact-6':'Warsaw Pact · 14 days · Individual tracks','arm':'Local · ARM drill','unreal-arm':'Unreal · ARM drill','agm':'Local · Air-to-ground','optics':'Local · Osa TV sight','guns':'Local · Gun crews','pu12m battery':'Local · PU-12M and launchers','osa battery fight':'Local · Osa radar','linked':'Linked · PU-12M and Osa 21','unreal':'Unreal · Air battle','unreal-tv':'Unreal · Osa TV sight','import':'Imported save · 14 hours','radio':'Local · Intercepts','scene':'Local · Air battle','ew':'Local · Radar jamming','played':'Headless · Battery 21',
  'bor':'Warsaw Pact · Bor impact review',
  'new-nato-6':'NATO · Revised','new-warsaw pact-6':'Warsaw Pact · Revised',
  'new-neutral-6':'Neutral · Revised','new-rebels-6':'Rebels · Revised',
  'baseline-nato':'NATO · Original','baseline-pact':'Warsaw Pact · Original'};
const labels={
  otherRadar:'All radar links',friendlyRadar:'Friendly radar returns',navOrders:'Flight orders',filedAir:'Filed route',intentAir:'Current route',nextAir:'Next fix',pastAir:'Flown track',
  briefAir:'Planning picture',pilotAir:'Pilot contacts',
  weaponPaths:'Show paths','path/ARM':'Anti-radiation','path/SAM':'Surface-to-air','path/AGM':'Air-to-ground','path/Rocket':'Rocket salvos','path/AAM':'Air-to-air','path/Missile':'Other missiles',
  equipment:'Equipment & sections',searchRing:'Search range',fireRing:'Engagement range',autoRings:'Aircraft in range',allRings:'All visible sites',
  countermeasures:'Chaff & flares',sightings:'Ground sightings',alerts:'Aircrew reports',airNotes:'Aircraft activity',radarTx:'Aircraft radar emissions',groundTx:'Ground radar emissions',
  sensors:'Show lines',unselected:'Unselected units',contacts:'Contact changes',outlines:'Contact outlines',jamming:'Jamming',intercepts:'Intercepts',elint:'Emissions',signals:'Signal paths',notices:'Notifications',
  own:'Pannonia',enemy:'Opponent',scene:'Local / unknown',terrain:'Geography',roads:'Roads',rail:'Railways',
  water:'Waterways',pipe:'Pipelines',towns:'Settlements',front:'Front line',routes:'Supply routes',
  fields:'Airfields',fleet:'Pannonian aircraft',air:'Enemy flights',army:'Ground assets',formations:'Formations',
  regiments:'Regiments',freight:'Transport',defence:'Air defence',command:'Command posts',civil:'Infrastructure',
  depots:'Depots',vehicles:'Ground vehicles',localAir:'Local aircraft',missiles:'Missiles',lost:'Destroyed / lost',
  trails:'Trails',names:'Map labels',kills:'Losses',operations:'Manoeuvres',plans:'Plans',orders:'Decisions',
  reports:'Reports',weapons:'Weapon releases',damage:'Damage',repairs:'Repairs',service:'Servicing',sorties:'Sorties',
  radio:'Radio',crew:'Crew',activity:'Event locations',group:'Group symbols'
};
const caption=k=>labels[k]||k;
const byTime=(a,b)=>a[1]-b[1];
function upper(rows,t){
  let lo=0,hi=rows.length;
  while(lo<hi){const m=(lo+hi)>>>1;if(rows[m][1]<=t)lo=m+1;else hi=m}
  return lo;
}
async function parseLog(stream,ticket){
  const objects=new Map(), events=[], front=[], comparison=[], routes=new Map(), tracks=new Map();
  const knowledge=[], motion=new Map(), navigation=new Map();
  let m, heartbeat, end, row=0, start=0;
  const read=(line,tail=false)=>{
    if(!line)return;
    ++row;
    let a;
    try{a=JSON.parse(line)}catch(e){if(tail && heartbeat!=null)return;throw Error('Unreadable recording at row '+row+' · '+e.message)}
    if(!Array.isArray(a))throw Error('Expected a .samlog recording.');
    const [,t,id]=a;
    // Early mixed-load recordings appended the stores verdict to a generic
    // warning lamp. The separate objective ARM journal still holds it.
    if(a[0]==='k'&&a[19]==='rwr'&&a[8]?.startsWith('SPO-')&&a[16]?.startsWith(a[8]+' · '+a[10]+' · Radar · '))
      a[16]=a[8]+' · '+a[10]+' · Radar';
    switch(a[0]){
      case 'm':m=a;start=m[6];break;
      case 'n':objects.set(t,{id:t,layer:id,side:a[3],name:a[4],kind:a[5],parent:a[6],ranges:a.length>7?a.slice(7):null,states:[]});break;
      case 'j':addTo(navigation,id,a);break;
      case 'a':addTo(motion,id,a);break;
      case 's':if(!tracks.has(id))tracks.set(id,[]);tracks.get(id).push(a);break;
      case 'e':events.push(a);break;
      case 'f':front.push(a);break;
      case 'comparison':comparison.push(a);break;
      case 'r':if(!routes.has(id))routes.set(id,[]);routes.get(id).push(a);break;
      case 't':heartbeat=t;break;
      case 'end':end=t;break;
      case 'k':case 'l':case 'v':case 'd':case 'b':case 'i':case 'q':knowledge.push(a);break;
      default:throw Error('Unknown record at row '+row);
    }
  }
  // Parse bounded chunks so long live recordings need no single multi-gigabyte string.
  let crc=-1;
  const reader=stream.pipeThrough(new TransformStream({transform(chunk,controller){
    crc=crcUpdate(crc,chunk);controller.enqueue(chunk);
  }})).pipeThrough(new TextDecoderStream()).getReader();
  let rest='';
  for(;;){
    const {done,value}=await reader.read();
    if(ticket!==version){await reader.cancel();return}
    if(done)break;
    const source=rest+value;
    let p=0,q;
    while((q=source.indexOf('\n',p))>=0){read(source.slice(p,q).trim());p=q+1}
    rest=source.slice(p);
  }
  read(rest.trim(),true);
  const finish=end??heartbeat;
  if(m?.[1]!==1 || !Number.isFinite(finish) || !(finish>=start))throw Error('Missing header or complete time step.');
  for(const [id,rows] of tracks){
    if(!objects.has(id))throw Error('Missing track definition for '+id);
    objects.get(id).states=rows.sort(byTime);
  }
  for(const [id,rows] of motion){
    rows.sort(byTime);
    const o=objects.get(id);
    if(o)o.motion=rows;
  }
  for(const list of navigation.values()){
    list.sort(byTime);
    let first=-1;
    list.forEach((row,i)=>{if(row[3]==='Filed')first=i;row.first=first});
  }
  for(const list of routes.values())list.sort(byTime);
  // The campaign journal may include mobilisation orders issued before first deployment.
  // Keep their own timestamps, without backfilling positions from the first observed frame.
  for(const event of events)start=Math.min(start,event[1]);
  const scene=!front.length && !objects.has('stores');
  return {fingerprint:hex32(~crc),m,start,end:finish,partial:end==null,scene,objects,knowledge,events:events.filter(a=>a[1]>=start&&a[1]<=finish).sort(byTime),
          front:front.sort(byTime),comparison:comparison.sort(byTime),routes,motion,navigation};
}
let log, now=0, span=0, left=0, selected='', focusEvent=null, tab='events', cause='', matches=[], items=[];
let previousView=null;
let disabled=new Set(), matrix=[], version=0, index=-1, scrollTopIndex=0, rowCount=0, current=null;
let cx=0,cy=0,z=1,fitZoom=1,follow=false, hits=[];
const isOn=k=>!disabled.has(k);
const name=id=>log.objects.get(id)?.name||id;
// Older campaigns stamped the kill at the next snapshot. Move only a matching
// terminal hit with the same attacker and no intervening state change.
function reconcileImpacts(raw){
  // Match the controller, observation time and complete transmitted plot.
  // No nearest-event fallback: a different return may be only seconds away.
  const reports=new Map();
  for(const e of raw.events){
    if(e[2]!=='radio')continue;
    const role=dutyRole(e);
    if(role!=='Radar reports'&&role!=='Ground control')continue;
    const m=/^(Group .+) · (?:received after|plot) (\d+) s(?: old)?$/.exec(e[5]);
    if(!m)continue;
    const post=role==='Radar reports'?e[6]:e[3];
    const key=JSON.stringify([post,e[1]-Number(m[2])*1000,m[1]]);
    if(role==='Radar reports')reports.set(key,e);
    else e.radarReport=reports.get(key);
  }
  const hits=new Map();
  for(const e of raw.events){
    const id=e[3];
    if(e[2]==='damage'&&e[4].startsWith('Hit · ')){
      // The recorder titles a site receipt with the package name. Its
      // first detail field identifies the flight that actually caused it.
      if(/^raid\/\d+\/\d+$/.test(e[6])&&e[5].includes(' → ')){
        const flight=e[5].split(' · ')[0],group=e[4].slice('Hit · '.length);
        if(flight&&flight!==group)e[4]='Hit · '+flight+' · package '+group;
      }
      hits.set(id,e);
      continue;
    }
    if(e[2]!=='kills'||e[10]!=='asset')continue;
    const hit=hits.get(id), o=raw.objects.get(id);
    hits.delete(id);
    if(!hit||!o||hit[1]>=e[1]||!hit[6]||hit[6]!==e[6]||!hit[5].endsWith(' → 0%')||!e[5].includes(hit[5]))continue;
    const index=upper(o.states,hit[1]), end=o.states[index], prior=o.states[index-1];
    if(!prior||isDead(prior)||end?.[1]!==e[1]||end[6]!=='Destroyed')continue;
    // Keep the original snapshot for staff views and for old PCR1 event references.
    raw.originalEvents??=raw.events.slice();
    e.snapshotTime=e[1];e[1]=hit[1];
    o.states.splice(index,0,['s',hit[1],id,...hit.slice(7,10),'Destroyed',0,'Impact · recorded strike','',0]);
  }
  if(raw.originalEvents)raw.events.sort(byTime);
  // Older logs included a strike receipt for every terminal hit and a damage
  // entry for each change in aggregate function, even supply attrition.
  for(const e of raw.events)if(e[2]==='damage'){
    if(e[4].startsWith('Hit · ')&&e[5].endsWith(' → 0%'))e[2]='impacts';
    else if(e[4].startsWith('Damage · ')){
      e[2]='condition';e[4]=e[4].replace('Damage · ','Function reduced · ');
    }else if(e[4].startsWith('Strike · '))e[2]='reports';
  }
}
const isDead=s=>['Lost','Destroyed','Abandoned','Overrun','Assessed destroyed'].includes(s[6]);
const inactive=s=>['Exited','Aborted','Dormant','Contact lost'].includes(s[6]);
const views=new Set();
const signals=new Set(['intercepts','jamming','elint','radio']);
const mapLayers={
  air:['fields','fleet','air','defence','equipment','missiles','localAir'],
  ground:['army','formations','regiments','vehicles','command','defence','fields'],
  logistics:['depots','freight','civil','fields'],
  signals:['elint']
};
const eventLayers={
  air:['navOrders','sorties','service','missiles','weapons','plans','countermeasures','sightings','alerts'],
  ground:['operations','army','crew'],
  logistics:['freight','depots','repairs','service'],
  signals:[...signals]
};
const topic=k=>!views.size||views.has(k);
const positionKey='sam3d.review.groundAll';
try{$('groundAll').checked=localStorage.getItem(positionKey)!=='off'}catch{}
const groundOverview=()=>!!log&&views.has('ground')&&!knownView();
const exactGround=()=>groundOverview()&&$('groundAll').checked;
const onGround=o=>mapLayers.ground.includes(o.layer)||o.layer==='equipment'||o.layer==='freight';
$('groundAll').onchange=()=>{
  try{localStorage.setItem(positionKey,$('groundAll').checked?'on':'off')}catch{}
  paintViews();refresh();
};
$('groundFit').onclick=fitMap;
// Follow an individual formation across changes of duty, without jumping to
// the first event for that movement type or changing the review clock.
$('groundUnit').onchange=()=>{
  const unit=log?.objects.get($('groundUnit').value);
  if(!unit||!groundOverview())return;
  for(const key of [unit.side,unit.layer,'formations'])disabled.delete(key);
  filterPanel();inspect(unit.id);
  z=Math.max(z,fitZoom*3);seek(now,true);
};
function groundRoster(){
  const select=$('groundUnit');
  select.replaceChildren(new Option('Follow unit…',''));
  for(const side of ['own','enemy']){
    const group=document.createElement('optgroup');
    group.label=side==='own'?'Pannonia':(faction[log.m[2]]||'Opposing forces');
    const members=Array.from(log.objects.values()).filter(o=>o.side===side&&o.states.length);
    const parents=members.filter(o=>o.layer==='formations');
    for(const unit of parents){
      group.append(new Option(unit.name,unit.id));
      for(const child of members)if(child.layer==='regiments'&&child.parent===unit.id)
        group.append(new Option('↳ '+child.name,child.id));
    }
    if(parents.length)select.append(group);
  }
  select.hidden=select.options.length<2;
}
$('showControl').onchange=()=>drawMap();
function peakGap(){
  if(!groundOverview()||!log.comparison?.length)return;
  const peak=log.comparison.reduce((a,b)=>Math.abs(b[3])>Math.abs(a[3])?b:a);
  const p=log.front[upper(log.front,peak[1])-1]?.[2],q=peak[2],i=2*peak[4];
  if(!p||p.length!==q.length)return;
  pause();clearSelection();followEye=false;
  if(tab==='inspect')setTab('events');
  $('showControl').checked=true;disabled.delete('front');
  if(Math.abs(peak[3])<1){seek(peak[1],true);fitMap();return}
  cx=(p[i]+q[i])/2;cy=(p[i+1]+q[i+1])/2;
  z=Math.max(fitZoom,Math.min(map.clientWidth,map.clientHeight)/Math.max(1200,Math.min(16000,Math.abs(peak[3])*35),Math.abs(peak[3])*3.5));
  seek(peak[1],true);
}
$('frontPeak').onclick=peakGap;
function visible(o){
  if(!o)return true;
  if(o.plot&&o.states[0]?.[11]?.[19]==='rwr'&&views.has('air'))return isOn('sense/rwr');
  if(o.path&&!isOn('path/'+o.path.family))return false;
  if(!isOn(o.side)||!isOn(o.layer))return false;
  if(views.has('ground')&&focusEvent&&
     ((o.id===focusEvent[6]&&focusEvent[4].startsWith('Vehicle AA · '))||
      (o.id===focusEvent[3]&&focusEvent.groundRelease))&&!knownView())return true;
  if(groundOverview()&&selected===o.id&&(log.supportTails?.has(o.id)||focusEvent?.interdiction))return true;
  if(o.layer==='equipment'&&o.parent&&o.parent!==o.id)return visible(log.objects.get(o.parent));
  if(o.layer==='freight'&&exactGround())return true;
  if(!views.size||[...views].some(k=>mapLayers[k].includes(o.layer)))return true;
  if(views.has('air')&&o.layer==='vehicles'&&(o.ranges||o.id.includes('/launcher/')||o.id.endsWith('/post')||
     recording.observers.get(o.id)?.sensor))return true;
  return views.has('signals')&&o.plot&&/ELINT|RWR|radio intercept/i.test(o.kind);
}
function relevant(e){
  if(e.path&&!isOn('path/'+e.path.family))return false;
  if(!views.size)return true;
  if(e.rearOrder&&groundOverview()&&supportVisible(e))return true;
  const a=log.objects.get(e[3]), b=log.objects.get(e[6]);
  for(const k of views){
    if(eventLayers[k].includes(e[2]))return true;
    if(k==='air'&&e[2]==='radio'&&(isAirCall(e)||/^(Sent|Received) · (Pilot|GCI) · /.test(e[4])))return true;
    if(k==='signals'&&e[2]==='contacts'&&/ELINT|RWR|radio intercept/i.test(e[5]))return true;
    if(signals.has(e[2])||k==='signals')continue;
    if(k==='ground'&&e.groundRelease&&!knownView())return true;
    const layers=mapLayers[k];
    if(layers.includes(a?.layer)||layers.includes(b?.layer))return true;
  }
  return false;
}
const standardKey=$('key').innerHTML;
// Use the active perspective only. Never seek into an observer's future picture.
function ownFlightEvents(){
  return log.events.filter(e=>e[2]==='sorties'&&e[3].startsWith('tail/')&&
    (e[4].includes(' · Takeoff · ')||e[4].includes(' · Lift · ')||
     /^(Intercept|Support|Ferry) · /.test(e[4])&&e[5].includes('Strategic estimate')));
}
$('ownFlight').onclick=()=>{
  if(!log||knownView())return;
  const role=$('ownRole').value;
  const flights=role==='all'?ownFlightEvents():role==='MiG-23ML departures'?log.events.filter(migDeparture):role.endsWith(' sightings')||role==='RWR warnings'?
    log.changes.filter(e=>e.visualRole===role):log.events.filter(e=>dutyRole(e)===role||e.assignment===role);
  const e=flights.find(e=>e[1]>now)||flights[0];
  if(!e)return;
  if(e[3].startsWith('raid/')){disabled.delete('enemy');disabled.delete('air')}
  disabled.delete('own');disabled.delete('fleet');
  if(views.size)views.add('air');
  if(e[2]==='sightings'||e[2]==='operations'){
    for(const key of [e[2],'sensors','sense/eye','contacts','enemy','formations'])disabled.delete(key);
    if(views.size)views.add('ground');
  }
  if(e.visualRole==='RWR warnings'){
    for(const key of ['sensors','sense/rwr','contacts','enemy','air','elint'])disabled.delete(key);
    paintViews();filterPanel();inspect(e[6],e);return;
  }
  if(e.visualRole){
    for(const key of ['sensors','sense/eye','contacts','enemy','formations'])disabled.delete(key);
    if(views.size)views.add('ground');
    paintViews();filterPanel();inspect(e[6],e);return;
  }
  if(e[2]==='radio'||e[2]==='intercepts'){
    disabled.delete(e[2]);disabled.delete('signals');
    if(views.size)views.add('signals');
  }
  paintViews();filterPanel();showEvent(e);
};
// Index by flight departure, not the instant the staff issued the whole order.
function indexTasking(raw){
  raw.tasking=new Map();
  for(const e of raw.events)if(e[2]==='plans')raw.tasking.set(e[3],{order:e,departures:[]});
  for(const e of raw.events){
    if(e[2]!=='sorties')continue;
    if(e[4].startsWith('CAP · Takeoff')){
      if(e[5].includes('Reported activity'))e.assignment='CAP · Reported activity';
      if(e[5].includes('Coverage gap'))e.assignment='CAP · Coverage gap';
      if(e[5].includes('Alert pair'))e.assignment='CAP · Alert pair';
      continue;
    }
    const group=raw.tasking.get(e[6]);
    if(!group||!e[4].includes(' × '))continue;
    group.departures.push(e);
    const role=raw.objects.get(e[3])?.kind;
    if(role==='decoy')e.assignment='Diversions and decoys';
    else if(role==='recce')e.assignment='Reconnaissance';
    else if(['dead','strike'].includes(role)){
      const order=group.order[5];
      if(order.includes('Coordinated wave'))e.assignment='Coordinated waves';
      else if(order.includes('Small detachment'))e.assignment='Small detachments';
      else if(order.includes('Independent task'))e.assignment='Independent strikes';
    }
  }
}
const migDeparture=e=>e[2]==='sorties'&&e[3].startsWith('tail/')&&e[4].includes(' · Takeoff · mig23ml');
function dutyRole(e){
  if(e[2]==='sorties'&&['Friendly fire','Friendly loss'].includes(e[4]))return 'Friendly fire';
  if(e[2]==='sorties'&&e[4]==='Air identity')return 'Air identity';
  if(e[2]==='sorties'&&['Acquire','Switch target','Reacquire','Hold fire','Defensive break','Screen package','End screen','Request escort relief','Accept escort relief','Return to base'].includes(e[4]))return e[4];
  if(e[2]==='sorties'&&e[3].startsWith('raid/')){
    if(e[4]==='Air encounter')return 'Air encounters';
    if(['Monitor','Evade','Investigate','Defend','Contact faded'].includes(e[4]))return 'Opponent · '+e[4];
  }
  if(e[2]==='sightings'){
    if(e[4]==='Misidentification')return 'Misidentifications';
    if(e[4]==='Identification corrected')return 'Corrected IDs';
    if(e[4].startsWith('Uncertain CAS · '))return 'Uncertain CAS';
  }
  if(e[2]==='operations'&&e[4]==='Friendly fire · CAS')return 'Friendly fire';
  if(e[2]==='intercepts'&&e[4].startsWith('Voice intercept · '))return 'Voice intercepts';
  if(e[2]==='radio'){
    if(e[4].startsWith('No copy · '))return 'Missed calls';
    if(['Flight net','Ground control warning','AWACS warning'].includes(e[4]))return e[4];
    if(e[4]==='Flight lead · visual report')return 'Visual reports';
    if(/^(Automated plot|Manual board) · report$/.test(e[4]))return 'Radar reports';
    if(/^(Voice|Command link) · vector$/.test(e[4]))return 'Ground control';
    if(e[4].startsWith('Pilot · '))return 'Pilot calls';
    if(e[4].startsWith('GCI · '))return 'Controller replies';
    if(e[4].startsWith('Flight lead · '))return 'Flight reports';
    if(e[4].startsWith('Air liaison · '))return 'Air liaison';
    return '';
  }
  if(e[2]!=='sorties'||!e[3].startsWith('tail/'))return '';
  const [order,phase]=e[4].split(' · ');
  if(order==='CAS'&&phase==='Recall'&&e[5].includes('No visual identification'))return 'No visual ID';
  if(['Monitor','Continue recovery','Evade','Defend','Investigate'].includes(order))return order;
  if(['Switch target','Reacquired','Search','Scramble','Vector','Investigate','Resume','Break off','Intercept','CAS pass','Refuel','Delivery','Divert'].includes(phase))return phase;
  if(phase==='Takeoff'||phase==='Lift'||e[5].includes('Strategic estimate'))return order;
  return '';
}
// One example per hour, parent and location. Visit a bridge only when
// the recorder actually saw a vehicle on the deck. A cut or a hit on
// the approach must never manufacture a successful crossing.
function groundExamples(){
  const rows=new Map(),seen=new Set();
  for(const o of log.objects.values()){
    if(!o.id.startsWith('gv/'))continue;
    for(let j=0;j<o.states.length;j++){
      const s=o.states[j];
      if(s[1]>log.end||s[3]==null||isDead(s)||inactive(s))continue;
      const response=['Consolidating','Breaking contact','Pocket defence'].includes(s[6]);
      const kind=response?s[6]:s[8]?.slice(s[8].lastIndexOf('\n')+1);
      if(!response&&!['Bridge crossing','Road march','Forest cover','Town cover','Crossing blocked'].includes(kind))continue;
      if(response&&kind!=='Pocket defence'&&!groundLeg(o,s,o.states[j+1]))continue;
      if(kind==='Bridge crossing'&&!geo?.decks?.some(([x,y])=>Math.hypot(x-s[3],y-s[4])<=52))continue;
      if(kind==='Road march'&&(!(s[1]%H)||!groundLeg(o,s,o.states[j+1])))continue;
      const key=[kind,Math.floor(s[1]/H),o.parent,Math.floor(s[3]/5000),Math.floor(s[4]/5000)].join('/');
      if(seen.has(key))continue;
      seen.add(key);
      if(!rows.has(kind))rows.set(kind,[]);
      rows.get(kind).push(s);
    }
  }
  for(const entries of rows.values())entries.sort((a,b)=>a[1]-b[1]);
  return rows;
}
function nextGroundExample(entries){
  const current=entries.findIndex(s=>s[1]===now&&s[2]===selected);
  const row=entries[current>=0?current+1:entries.findIndex(s=>s[1]>=now)]||entries[0];
  const unit=log.objects.get(row[2]);
  for(const layer of ['terrain','water','roads','towns','trails','vehicles',unit.side])disabled.delete(layer);
  filterPanel();
  now=row[1];
  inspect(unit.id);
  z=Math.max(fitZoom,Math.min(map.clientWidth,map.clientHeight)/4800);
  seek(now,true);
}
let dutyRecording,passOrigin=null;
function openMovement(e){
  disabled.delete('formations');
  disabled.delete(log.objects.get(e[3]).layer);
  disabled.delete(log.objects.get(e[3]).side);
  filterPanel();
  now=e[1];
  inspect(e[3]);
  z=Math.max(z,fitZoom*3);
  seek(now,true);
}
// Centre the actual member's delivery, including a stand-off weapon's endpoint.
function frameSupportPath(id,time){
  const path=recording.byWeapon.get(id)?.find(p=>p.start===time&&p.source===id&&
    (p.family==='Rocket'||p.family==='AGM')&&pathVisible(p));
  if(!path)return;
  const [x,y]=path.from,[u,v]=path.to;
  cx=(x+u)/2;cy=(y+v)/2;
  z=Math.max(fitZoom,Math.min(z,map.clientWidth/(Math.abs(x-u)+1800),map.clientHeight/(Math.abs(y-v)+1800)));
}
$('nextMovement').onclick=()=>{
  if(!log||knownView())return;
  $('groundStatus').textContent='';
  const kind=$('movementType').value;
  if(log.groundExamples?.has(kind))return nextGroundExample(log.groundExamples.get(kind));
  const encounters=log.groundSupport?.get(kind)?.filter(supportVisible);
  if(encounters?.length){
    const current=focusEvent?.[1]===now?encounters.indexOf(passOrigin||focusEvent):-1;
    const e=encounters[current>=0?current+1:encounters.findIndex(row=>row[1]>=now)]||encounters[0];
    const unit=log.objects.get(e[3]);
    if(!unit)return;
    $('groundStatus').textContent=kind+' · '+(encounters.indexOf(e)+1)+' of '+encounters.length+' · '+unit.name+' · '+clock(e[1]);
    if(e[10]==='Rocket'||e[4]==='Helicopter profile'||e[4]==='Release decision')$('speed').value='1';
    inspect(unit.id,e);
    follow=false;
    z=Math.max(fitZoom,Math.min(map.clientWidth,map.clientHeight)/6200);
    if(e[2]==='kills'&&disabled.delete('lost'))filterPanel();
    if(e.groundKill){
      const source=sample(log.objects.get(e[6]),e[1]);
      if(source?.[3]!=null){
        cx=(source[3]+e[7])/2;cy=(source[4]+e[8])/2;
        z=Math.max(fitZoom,Math.min(map.clientWidth/(Math.abs(source[3]-e[7])+1500),
          map.clientHeight/(Math.abs(source[4]-e[8])+1500)));
      }
    }else frameSupportPath(unit.id,e[1]);
    seek(e[1],true);
    return;
  }
  if(log.groundSupport?.has(kind))return;
  const rows=log.movements.filter(e=>kind==='all'||e[4]===kind);
  const current=rows.findIndex(e=>e[1]===now&&e[3]===selected);
  const next=rows[current<0?rows.findIndex(e=>e[1]>=now):current+1]||rows[0];
  if(next)openMovement(next);
};
function supportVisible(e){
  const unit=log.objects.get(e[3]);
  if(e.groundKill){
    const other=log.objects.get(e[6]);
    if(knownView()||!other||!isOn(other.side)||!isOn(other.layer))return false;
  }
  return unit&&isOn(unit.side)&&isOn(unit.layer)&&isOn('log/'+e[2])&&
    (!e.path||isOn('missiles')&&isOn('weaponPaths')&&isOn('path/'+e.path.family)&&
      (!e.path.target||isOn(log.objects.get(e.path.target)?.side)));
}
function groundOptions(){
  if(!log||knownView()){
    passOrigin=null;$('movementType').replaceChildren();$('groundStatus').textContent='';
    return;
  }
  if(!log.groundSupport)return;
  const active=$('movementType').value;
  const support=[];
  for(const [kind,events] of log.groundSupport){
    const count=events.filter(supportVisible).length;
    if(count)support.push([kind,kind+' ('+count+')']);
  }
  options('movementType',[...log.groundOptions,...support],active);
}
$('groundControls').addEventListener('focusin',()=>pause());
function paintViews(){
  if(log&&!knownView()&&dutyRecording!==log){
    dutyRecording=log;
    groundRoster();
    log.movements=log.events.filter(e=>e[2]==='operations'&&e[1]<=log.end&&
      ['formations','regiments'].includes(log.objects.get(e[3])?.layer)&&e[5]?.includes(' → '));
    const kinds=[...new Set(log.movements.map(e=>e[4]))].sort();
    log.groundExamples=groundExamples();
    const terrain=[...log.groundExamples.keys()].sort();
    passOrigin=null;
    log.groundSupport=new Map();
    log.supportTails=new Set();
    log.supportWeapons=new Map();
    log.supportPlans=new Map();
    $('groundStatus').textContent='';
    for(const e of log.events){
      if(e[1]>log.end||e[1]<log.start||!log.objects.has(e[3]))continue;
      if(e[2]==='operations'&&e[4].startsWith('Interdiction hit · ')){
        e.interdiction=true;
        addTo(log.groundSupport,'Interdiction hits',e);
        addTo(log.groundSupport,e[4],e);
      }
      if(e[2]==='kills'&&e[3].startsWith('gv/')){
        if(e[6]?.startsWith('gv/')&&e[5].includes('Ground fire · ')){
          e.groundKill=true;
          addTo(log.groundSupport,'Ground fire',e);
        }else if(e[4].startsWith('Abandoned · '))addTo(log.groundSupport,'Abandoned vehicles',e);
        else if(e[5].includes('Surrendered in pocket'))addTo(log.groundSupport,'Surrenders',e);
        else if(e[5].includes('Assembly area hit · '))addTo(log.groundSupport,'Assembly losses',e);
      }
      if(e[2]==='plans'&&e[3].startsWith('raid/')){
        log.supportPlans.set(e[3],e);
        const order=e[5].match(/(?:^|\n)Interdiction · ([^\n]+?) · ([^\n]+)/);
        if(order){
          e.rearOrder=order[1];e.reportSource=order[2];
          // Plans carried over into a later chapter have the chapter's
          // opening timestamp. Retain their evidence without reissuing them.
          if(!log.m[6]||e[1]>log.m[6]){
            addTo(log.groundSupport,'Interdiction orders',e);
            if(order[1].includes('reserve'))addTo(log.groundSupport,order[1]+' orders',e);
          }
        }
      }
      if(e[2]==='weapons'&&e[4].startsWith('Vehicle AA · ')&&e[3].startsWith('gv/')){
        addTo(log.groundSupport,'Vehicle AA',e);
        if(e[4].endsWith('Pass broken off'))addTo(log.groundSupport,'Pass broken off',e);
        if(e[4].endsWith('Aircraft lost'))addTo(log.groundSupport,'Aircraft lost to vehicles',e);
      }
      if(e[2]==='weapons'&&e[3].startsWith('raid/')&&/^(Release|Hit|Miss|No effect) · /.test(e[4]))
        addTo(log.supportWeapons,e[3],e);
      if(e[2]==='missiles'&&e[10]==='Rocket'){
        e.groundRelease='Rocket salvos';
        addTo(log.groundSupport,e.groundRelease,e);
        log.supportTails.add(e[3]);
      }
      if(e[2]!=='sorties')continue;
      if(e[4]==='Helicopter profile')e.groundRelease=e[5].split(' · ')[0];
      if(e[4].startsWith('CAS · CAS pass · '))e.groundRelease='Pannonian CAS';
      if(e[4]==='Release decision'||e[4]==='Pass cancelled'){
        const flight=log.objects.get(log.objects.get(e[3]).parent);
        const task=log.objects.get(flight?.parent)?.kind;
        if(task==='cas'&&flight.kind==='strike'){
          const fired=e[4]==='Release decision';
          e.groundRelease=fired?'Opposing CAS':'Cancelled CAS';
          const type=flight.name.split(' · ').at(-1);
          const model=type==='su25'?'Su-25':type==='a10a'?'A-10A':'';
          if(model)addTo(log.groundSupport,model+(fired?' releases':' cancellations'),e);
        }
        if(task==='helo_raid'&&flight.kind==='helicopter'&&e[4]==='Release decision')e.groundRelease='Helicopter raid';
      }
      if(e.groundRelease){
        addTo(log.groundSupport,e.groundRelease,e);
        log.supportTails.add(e[3]);
      }
    }
    log.groundOptions=[['all','All movements'],...kinds.map(k=>[k,k]),...terrain.map(k=>[k,k])];
    $('movementType').replaceChildren();
    const roles=new Set(log.events.map(dutyRole).filter(Boolean));
    for(const e of log.events)if(e.assignment)roles.add(e.assignment);
    if(log.events.some(migDeparture))roles.add('MiG-23ML departures');
    for(const e of log.changes)if(e.visualRole)roles.add(e.visualRole);
    options('ownRole',[['all','All flights'],...[...roles].sort().map(k=>[k,k])],'all');
  }
  groundOptions();
  $('groundOverview').hidden=!groundOverview();
  if(!groundOverview()){
    $('groundCount').textContent='';
    $('groundStack').replaceChildren();
  }
  $('groundCount').hidden=!exactGround();
  $('groundStack').hidden=true;
  const groundOnly=views.size===1&&views.has('ground');
  $('groundControls').hidden=!groundOnly||knownView()||(!log?.movements?.length&&!log?.groundExamples?.size&&!log?.groundSupport?.size);
  $('ownControls').hidden=groundOnly||!log||knownView()||!ownFlightEvents().length;
  $('key').innerHTML=log?.obs||log?.side?
    '<span>● Pannonia</span><span>◆ Opponent</span><span style="color:#c5b2ff">◇ Unclassified</span><span style="color:#adc9d0">◌ Report</span>':
    views.size===1&&views.has('signals')?
    '<span style="color:#8cbfff">→ Message</span><span style="color:#c6a4ff">┄ Intercept</span><span>→ Jamming</span>':standardKey;
  document.querySelectorAll('[data-view]').forEach(b=>{
    const on=b.dataset.view==='all'?!views.size:views.has(b.dataset.view);
    b.classList.toggle('active',on);b.setAttribute('aria-pressed',String(on));
  });
}
document.querySelectorAll('[data-view]').forEach(b=>b.onclick=e=>{
  if(!log)return;
  const v=b.dataset.view, combine=e.shiftKey||$('mix').checked;
  if(v==='all'||!combine)views.clear();
  if(v!=='all'){
    if(views.has(v))views.delete(v);else views.add(v);
  }
  paintViews();
  if(v==='ground'&&!combine&&exactGround())fitMap();
  if(tab==='inspect'&&selected&&visible(log.objects.get(selected)))refresh();
  else setTab('events');
});
paintViews();
const coord=(x,y)=> (x/1000).toFixed(2)+' E   '+(y/1000).toFixed(2)+' N  km';
function clock(t,brief=false,precise=false){
  if(t<0){
    const dt=Math.abs(Math.round(t));
    return 'T−'+pad(dt/H)+':'+pad(dt%H/60000)+(brief?'':':'+pad(dt%60000/1000));
  }
  const value=Math.round(t)+log.m[4], hr=value% D;
  return (log.scene?'':'D'+pad(1+value/D)+' ')+pad(hr/H)+':'+pad(hr%H/60000)+
    (brief?'':':'+pad(hr%60000/1000)+(precise||span<=60000?'.'+String(value%1000).padStart(3,'0'):''));
}
// Animate a known convoy movement only along the recorded route. Never bridge a hold,
// a route replacement or a gap in the hourly snapshots with a straight line.
function freightPosition(a,b,t){
  if(!b||b[1]>log.end||b[1]-a[1]>H+1||a[8].includes('Held ·'))return a;
  const outbound=a[6]==='Outbound'&&['Outbound','Unloading'].includes(b[6]);
  const returning=a[6]==='Returning'&&['Returning','Loading'].includes(b[6]);
  if(!(outbound||returning)||a[3]===b[3]&&a[4]===b[4])return a;
  const paths=log.routes.get(a[8].match(/Route (\S+)/)?.[1]);
  if(!paths||upper(paths,a[1])!==upper(paths,b[1]))return a;
  const path=paths[upper(paths,t)-1]?.[3];
  if(!path?.length)return a;
  function project(state){
    let distance=0,along=0,best=3;
    for(let j=2;j<path.length;j+=2){
      const x=path[j-2],y=path[j-1],dx=path[j]-x,dy=path[j+1]-y;
      const length=Math.hypot(dx,dy);
      if(length===0)continue;
      const f=clamp(((state[3]-x)*dx+(state[4]-y)*dy)/(length*length),0,1);
      const gap=Math.hypot(state[3]-x-f*dx,state[4]-y-f*dy);
      if(gap<best){best=gap;along=distance+length*f}
      distance+=length;
    }
    return best<3?along:null;
  }
  const start=project(a),end=project(b);
  if(start===null||end===null||(outbound?end<start:end>start))return a;
  let metres=start+(end-start)*(t-a[1])/(b[1]-a[1]);
  for(let j=2;j<path.length;j+=2){
    const dx=path[j]-path[j-2],dy=path[j+1]-path[j-1],length=Math.hypot(dx,dy);
    if(length&&metres<=length){
      const p=a.slice();
      p[3]=path[j-2]+dx*metres/length;p[4]=path[j-1]+dy*metres/length;
      p[10]=1;
      return p;
    }
    metres-=length;
  }
  return a;
}
// Ground flag 2 describes the outgoing leg only. A stop or hit closes
// that leg. A subsequent hold must never slide toward the next order.
function groundLeg(o,s,b){
  if(knownView()||!s||s[10]!==2||!b||b[1]>log.end||b[1]<=s[1]||isDead(s)||inactive(s))return false;
  // Fast-forward emits whole hours. A played session can sample within a leg.
  return b[1]-s[1]<=H+1000&&(o.layer==='formations'||o.layer==='regiments'||
    o.layer==='vehicles'&&o.id.startsWith('gv/'));
}
function sample(o,t=now){
  if(!o)return;
  const n=upper(o.states,t), s=o.states[n-1], b=o.states[n];
  // A tied troops marker carries the campaign site's condition but shares
  // the regiment's physical track, including before the first hourly return.
  if(s&&o.layer==='army'&&o.kind==='troops'&&groundOverview()){
    const unit=log.objects.get(geo?.troopTracks?.[o.id]);
    if(unit?.layer==='regiments'){
      const at=sample(unit,t);
      if(at?.[3]!=null)return [...s.slice(0,3),...at.slice(3,6),...s.slice(6)];
    }
  }
  // A filed route can diverge kilometres from the aircraft in flight.
  // Follow the first live recorded member, retaining parent state and identity.
  if(s&&o.members&&!knownView()&&airborne(o,s)){
    for(const id of o.members){
      const member=log.objects.get(id);
      if(!member?.slot||member.shared)continue;
      const at=sample(member,t);
      if(!airborne(member,at))continue;
      const p=s.slice();
      for(let k=3;k<=5;k++)p[k]=at[k];
      p.yaw=at.yaw;p.motionTime=at.motionTime;p.motionEnd=at.motionEnd;p.leadId=id;
      return p;
    }
  }
  // Motion is objective telemetry. Never substitute it for an observer's plot.
  if(s&&o.motion&&!knownView()&&airborne(o,s)){
    const j=upper(o.motion,t), a=o.motion[j-1], next=o.motion[j];
    if(a&&a[1]>=s[1]-2000&&t-a[1]<=10000){
      const p=s.slice();
      const end=next&&next[1]-a[1]<=10001&&(!b||next[1]<=b[1])?next:b;
      const f=end&&end[1]>a[1]&&end[1]-a[1]<=10001?(t-a[1])/(end[1]-a[1]):0;
      for(let k=3;k<=5;k++)p[k]=a[k]+(f?f*(end[k]-a[k]):0);
      const delta=end===next&&next?next[6]-a[6]:0;
      p.motionTime=a[1];
      p.motionEnd=end;
      p.yaw=a[6]+f*Math.atan2(Math.sin(delta),Math.cos(delta));
      return p;
    }
  }
  if(s&&o.role==='section'&&log.objects.get(o.parent)?.layer==='freight'){
    const at=sample(log.objects.get(o.parent),t);
    if(at)return [...s.slice(0,3),...at.slice(3,6),...s.slice(6)];
  }
  if(s && !o.plot&&!o.self&&o.layer==='freight' && t!==s[1])return freightPosition(s,b,t);
  if(s?.[10]===2){
    if(!groundLeg(o,s,b))return s;
  }else if(!s || !s[10] || !b?.[10] || b[1]>log.end || b[1]===s[1] || isDead(s) || inactive(s))return s;
  const p=s.slice(), f=(t-s[1])/(b[1]-s[1]);
  for(let k=3;k<=5;k++)p[k]+=f*(b[k]-s[k]);
  return p;
}
function signalText(e){
  if(!e?.[11])return '';
  const roles=e[2]==='jamming'?['Jammer','Affected','Listener']:['From','To','Intercepted by'];
  return e[11].slice(0,3).map(([label,x,y],i)=>label?roles[i]+' · '+[...new Set(label.split(' · '))].join(' · ')+'   '+(x==null?'(location unknown)':coord(x,y)):'').filter(Boolean).join('\n');
}
function color(o){
  return o?.side==='enemy'?red:o?.layer==='freight'?gold:o?.side==='scene'?'#c5b2ff':
    o?.layer==='civil'?'#a1b5c3':o?.layer==='depots'?'#bba4f6':mint;
}
const eventColor=k=>k==='contacts'?'#91afbd':k==='jamming'?gold:signals.has(k)?'#c6a4ff':k==='kills'?red:['damage','freight','weapons','missiles'].includes(k)?gold:
  ['plans','orders','operations'].includes(k)?'#c3acff':blue;
function filterPanel(){
  const box=$('filters');
  box.replaceChildren();
  const group=(title,keys,events=false)=>{
    el('h4',box,title);
    const list=el('div',box,null,'group');
    for(const k of keys){
      const id=events?'log/'+k:k, label=el('label',list);
      const cb=el('input',label);cb.type='checkbox';cb.checked=isOn(id);
      cb.onchange=()=>{if(cb.checked)disabled.delete(id);else disabled.add(id);groundOptions();refresh()};
      if(k.startsWith('sense/'))swatch(label,k.slice(6),false);
      else el('span',label,caption(k));
    }
  };
  button(box,'Show all',()=>{disabled.clear();views.clear();paintViews();filterPanel();refresh()});
  button(box,'Reset',()=>{disabled=new Set(['routes','allRings','briefAir','pilotAir','otherRadar','friendlyRadar']);views.clear();paintViews();filterPanel();refresh()});
  button(box,'Hide events',()=>{for(const k of matrix)disabled.add('log/'+k);groundOptions();filterPanel();refresh()});
  group('Sides',['own','enemy','scene']);
  group('Map symbols',[...new Set([...log.objects.values()].map(o=>o.layer))].filter(k=>k!=='plans').sort());
  group('Missile paths',['weaponPaths',...Object.keys(pathColour).map(k=>'path/'+k)]);
  group('Air defence ranges',['searchRing','fireRing','autoRings','allRings']);
  if(recording.sensors.length)group('Sensor lines',['sensors','unselected','otherRadar','friendlyRadar',...Object.keys(sensorStyle).map(k=>'sense/'+k)]);
  if(recording.navigation.size)group('Selected aircraft',['filedAir','intentAir','nextAir','pastAir','briefAir','pilotAir']);
  group('Display',['airNotes','radarTx','groundTx','outlines','signals','notices','lost','activity','trails','names','group','front','routes']);
  if(!log.scene)group('Base map',['terrain','water','towns','roads','rail','pipe']);
  group('Timeline and log',matrix,true);
}
async function loadRecording(i){
  const ticket=++version;
  const groundChapter=groundOverview()&&views.size===1;
  direction=1;
  pause();
  $('intro').hidden=false;$('intro').textContent='Reading recording…';
  try{
    let [,data]=library[i];
    if(data.file){
      $('intro').textContent='Reading '+library[i][0]+'…';
      data=await new Promise((resolve,reject)=>{
        const script=document.createElement('script');
        script.src=data.file;
        script.onload=()=>{const raw=script.week;script.week=null;script.remove();resolve(raw)};
        script.onerror=()=>{script.remove();reject(Error('Keep the days folder beside this review.'))};
        document.head.append(script);
      });
      if(ticket!==version)return;
    }
    let blob=data;
    if(typeof data==='string'){
      const raw=atob(data);
      const bytes=new Uint8Array(raw.length);
      for(let j=0;j<raw.length;j++)bytes[j]=raw.charCodeAt(j);
      blob=new Blob([bytes]);
    }
    let stream=blob.stream();
    if(typeof data==='string'||/\.gz$/i.test(blob.name))stream=stream.pipeThrough(new DecompressionStream('gzip'));
    const next=await parseLog(stream,ticket);
    if(ticket!==version)return;
    if(library[i][1].crc&&next.fingerprint!==library[i][1].crc)throw Error('Recording checksum mismatch');
    // Chapter snapshots can include yesterday's original briefing or a stock
    // balance last updated several days ago. Keep them for the indices, but
    // never stretch a day into a mostly empty timeline. Day one keeps mobilisation.
    if((library[i][1].file||next.comparison.length)&&next.m[6]>0)next.start=next.m[6];
    next.index=i;fingerprints[i]=next.fingerprint;
    log=recording=next;perspective='';pictureLimit=-1;pinAsset('');rangeHeight='auto';
    span=Math.max(1,log.end-log.m[6]);
    reconcileImpacts(log);indexAircraft(log);indexWeapons(log);
    log.vectorOrders=new Map();
    for(const e of log.events)if(e[2]==='sorties'&&['Projected intercept','Last reported area'].includes(e[4])){
      if(!log.vectorOrders.has(e[3]))log.vectorOrders.set(e[3],[]);
      log.vectorOrders.get(e[3]).push(e);
    }
    indexTasking(log);
    indexAwareness(log,log.knowledge);delete log.knowledge;
    // Index changes of intent once. Steering samples remain available on the map.
    for(const [id,rows] of log.navigation){
      if(!log.objects.has(id))continue;
      for(let j=1;j<rows.length;j++){
        const r=rows[j],prev=rows[j-1];
        if(r[1]>log.end||r[3]==='Filed'||r[3]===prev[3]&&r[4]===prev[4])continue;
        const lead=r[4]&&r[4]!==id?r[4]:'';
        const [x,y]=r[5][0];
        log.events.push(['e',r[1],'navOrders',id,r[3],'Next fix · '+coord(x,y),lead,null,null,null,'']);
      }
    }
    log.events.sort(byTime);
    log.bursts=new Map();
    for(const e of log.events)if(e[2]==='countermeasures'){
      addTo(log.bursts,e[3],e);
      const parent=log.objects.get(e[3])?.parent;
      if(parent&&e[3].includes('/member/'))addTo(log.bursts,parent,e);
    }
    log.hulls=new Map();
    for(const v of log.objects.values())if(v.id.startsWith('gv/')){
      const parent=log.objects.get(v.parent);
      for(const id of [v.parent,parent?.parent])if(id){
        if(!log.hulls.has(id))log.hulls.set(id,[]);
        log.hulls.get(id).push(v);
      }
    }
    followEye=false;
    $('perspective').hidden=!log.aware;
    $('perspective').classList.remove('active');
    $('povName').textContent='Objective truth';
    $('mode').hidden=$('tip').hidden=true;
    document.querySelector('[data-tab="losses"]').hidden=false;
    document.querySelector('[data-tab="damage"]').hidden=false;
    $('intro').hidden=true;
    $('meta').textContent=log.m[5]+'  /  '+(faction[log.m[2]]||log.m[2])+(log.scene?'':'  /  Seed '+log.m[3])+(log.partial?'  /  Partial':'');
    const duration=log.end-log.m[6], history=log.end-log.start;
    span=Math.max(1,duration);left=log.m[6];
    const full=history>duration?[[history,'Full history'],[span,log.m[6]?'Session':'Campaign']]:[[span,'Full run']];
    options('window',[...full,...[ [D,'24 hours'],[6*H,'6 hours'],[H,'1 hour'],[1800000,'30 min'],[300000,'5 min'],[60000,'1 min'],[10000,'10 sec'],[1000,'1 sec'] ].filter(a=>a[0]<duration)],span);
    options('speed',[.1,.25,.5,1,2,5,10,30,60,300,900,1800,3600,7200,21600].map(s=>[s,s+'×']),duration>D?1800:duration>300000?5:1);
    matrix=[...new Set(log.events.map(e=>e[2]))].sort();
    if(log.changes.length)matrix.push('contacts');
    previousView=null;views.clear();paintViews();disabled=new Set(['routes','allRings','briefAir','pilotAir','otherRadar','friendlyRadar']);selected='';follow=false;focusEvent=null;cause='';
    const losses=log.events.filter(e=>e[2]==='kills' && e[3].startsWith('tail/'));
    const interference=log.scene&&log.events.find(e=>e[2]==='jamming'&&e[11]?.[1][1]!=null);
    const intercept=log.scene&&log.events.find(e=>e[2]==='intercepts'&&e[11]?.[2][1]!=null);
    const first=intercept||log.events.find(e=>e[2]==='kills')||interference||log.events.find(e=>e[2]==='weapons');
    const armDemo=['arm','unreal-arm'].includes(library[i]?.[0])&&log.paths.find(p=>p.family==='ARM'&&p.stop>p.start);
    const demoStart={optics:'optic','unreal-tv':'optic',guns:'eye'}[library[i]?.[0]];
    const demo=demoStart&&log.sensors.find(o=>o.states[0][11][19]===demoStart&&
      (demoStart==='optic'||o.observer.includes('/gun/')));
    now=demo?.states[0][1]??losses.find(e=>e[10].includes('parking'))?.[1]??first?.[1]??(log.m[6]+Math.round(duration*.25));
    filterPanel();fitMap();setTab(losses.length?'losses':'events',intercept?'intercepts':interference?'jamming':undefined);
    if(demo)frameSensorExample(demo);
    const patrol=log.events.find(e=>e[2]==='sorties'&&e[3].startsWith('tail/')&&e[4].startsWith('CAP · ')&&
      sample(log.objects.get(e[3]),e[1])?.[6]==='CAP');
    const duty=patrol||ownFlightEvents().find(e=>e[4].startsWith('Intercept · '));
    if(duty){
      views.add('air');paintViews();showEvent(duty);
    }
    // Open the engagement comparison recordings at a live firing window.
    if(/^(tasking|s7|s9)-/.test(library[i]?.[0])){
      const first=log.events.find(e=>e.assignment==='Diversions and decoys'&&log.tasking.get(e[6])?.departures.length>1)
        ||log.events.find(e=>e.assignment==='Reconnaissance')||log.events.find(e=>e.assignment==='Independent strikes');
      if(first){
        views.add('air');paintViews();showEvent(first);
        z=Math.max(z,.004);$('speed').value='10';seek(first[1],true);
      }
    }
    if(library[i]?.[0].startsWith('stores-')){
      const action=log.events.find(e=>e[4]==='Reassess'&&e[5].startsWith('No ARM'))||
        log.events.find(e=>e[4]==='Emitter selected')||
        log.events.find(e=>e[4]==='Ground weapons remaining'&&e[3].startsWith('raid/'));
      if(action){
        views.add('air');paintViews();now=action[1];
        span=300000;$('window').value=String(span);centreTime();$('speed').value='2';
        inspect(action[3]);z=Math.max(fitZoom,.007);seek(now,true);
      }
    }
    if(library[i]?.[0].startsWith('theatre-')){
      const launch=log.events.find(e=>e[4]==='Departure'&&log.objects.get(e[3])?.layer==='fields');
      if(launch){
        views.add('air');paintViews();now=Math.min(log.end,launch[1]+90000);
        span=1800000;$('window').value=String(span);centreTime();$('speed').value='10';
        inspect(launch[3],null,false);fitMap();seek(now,true);
      }
    }
    if(library[i]?.[0].startsWith('tactical-')){
      const tracks=[];
      for(const plot of log.sensors){
        const receiver=log.objects.get(plot.observer);
        if(receiver?.layer!=='equipment')continue;
        const hit=plot.states.find(s=>s[11]?.[19]==='track'&&s[11][7]==='Air return'&&
          !away(s)&&sample(receiver,s[1])?.[6]==='In position');
        if(hit)tracks.push({plot,time:hit[1]});
      }
      tracks.sort((a,b)=>a.time-b.time);
      const example=tracks.find(t=>t.plot.observer.includes('/osa_9a33/'))||tracks[0];
      if(example){
        const chosen=example.plot;
        now=example.time;
        views.add('air');paintViews();frameSensorExample(chosen);
        span=300000;$('window').value=String(span);centreTime();$('speed').value='5';seek(now,true);
      }
    }
    if(library[i]?.[0].startsWith('radar-')){
      const plots=log.sensors.filter(o=>o.observer.endsWith('/p18/1')&&o.states[0][11][7]==='Air return');
      const wolf=library[i][0]==='radar-nato'&&plots.find(o=>o.observer==='rc_hradec/p18/1'&&o.states[0][11][4].startsWith('raid/19/1/'));
      const chosen=wolf||plots[0]||log.sensors.find(o=>o.observer.endsWith('/p14/1'));
      if(chosen){
        now=chosen.states[0][1];
        if(wolf){
          const last=sample(wolf,7729029);
          if(last&&!away(last))now=7729029;
        }
        views.add('air');paintViews();frameSensorExample(chosen);
        span=300000;$('window').value=String(span);centreTime();$('speed').value='5';seek(now,true);
      }
    }
    if(library[i]?.[0].startsWith('navigation-')){
      // Open at a recorded revision with the previous order in easy reach.
      const choices=[...recording.navigation.values()].flatMap(rows=>rows.filter((r,j)=>
        j>1&&r[1]<=log.end&&r[3]!==rows[j-1][3]&&/^(Evade|Rejoin|Pursue|Intercept)/.test(r[3])&&
        airborne(log.objects.get(r[2]),sample(log.objects.get(r[2]),r[1]))));
      const choice=choices.find(r=>r[3].startsWith('Evade'))||choices[0];
      if(choice){
        views.add('air');paintViews();now=choice[1];inspect(choice[2]);
        z=Math.max(z,.008);span=300000;$('window').value=String(span);
        $('speed').value='5';centreTime();seek(now,true);
      }
    }
    if(library[i]?.[0].startsWith('rwr-')){
      const alerts=log.changes.filter(e=>e.visualRole==='RWR warnings'&&e[3]&&log.objects.get(e[6])?.name.startsWith('mig23ml'));
      const first=alerts.find(e=>e[5].includes(' · Lock · '))||alerts[0];
      if(first){
        views.add('air');paintViews();inspect(first[6],first);seek(first[1],true);
        span=60000;$('window').value=String(span);$('speed').value='1';centreTime();
        const point=sample(log.objects.get(selected));
        if(point){cx=point[3];cy=point[4];z=Math.max(z,.009);follow=true}
        seek(now,true);
      }
    }
    if(library[i]?.[0].startsWith('merge-')){
      const shots=log.paths.filter(p=>p.family==='AAM'&&p.finish);
      const shot=shots.find(p=>p.source==='tail/2'&&p.target.startsWith('raid/2/2/'))||shots.find(p=>p.outcome==='lethal');
      if(shot){
        views.add('air');paintViews();
        inspectWeapon(shot);pinAsset(shot.target);seek(shot.start,true);
        span=60000;$('window').value=String(span);centreTime();seek(shot.start,true);
      }
    }
    if(library[i][1].file){
      views.clear();views.add(groundChapter?'ground':'air');paintViews();selected='';focusEvent=null;follow=false;pinAsset('');fitMap();
      span=log.end-log.m[6];left=log.m[6];$('window').value=String(span);$('speed').value='60';
      setTab('events');seek(log.m[6],true);
      $('meta').textContent=library[i][0]+' / Seed '+log.m[3]+' / 7 days';
    }
    if(library[i]?.[0]==='counterattack'&&log.movements.length){
      views.clear();views.add('ground');paintViews();pinAsset('');
      $('speed').value='1800';
      openMovement(log.movements.find(e=>e[4]==='Counterattack')||log.movements[0]);
    }
    if(library[i]?.[0]==='ground-warfare'&&log.movements.length){
      views.clear();views.add('ground');paintViews();pinAsset('');
      $('speed').value='900';
      const advance=log.movements.find(e=>e[4]==='Advancing')||log.movements[0];
      openMovement(advance);
      // Start the example where the first push has visibly changed the front.
      const change=log.front.find(f=>f[1]>=advance[1]&&f[1]>log.front[0][1]);
      if(change)seek(Math.min(log.end,change[1]+H/2),true);
    }
    const example=library[i]?.[0];
    if(log.comparison.length){
      views.clear();views.add('ground');paintViews();pinAsset('');
      $('speed').value='1800';
      const hit=log.groundSupport.get('Interdiction hits')?.find(supportVisible);
      const order=['Moving reserve orders','Mustering reserve orders','Interdiction orders'].find(kind=>
        log.groundSupport.get(kind)?.some(supportVisible));
      if(hit||order)$('movementType').value=hit?'Interdiction hits':order;
      if(log.comparison.some(row=>Math.abs(row[3])>=1))peakGap();
      else if(hit||order)$('nextMovement').click();
      else fitMap();
    }
    if(example==='rear-outage'){
      views.clear();views.add('ground');paintViews();pinAsset('');
      $('speed').value='1800';
      const muster=log.movements.find(e=>e[4]==='Mustering'&&e[3]==='force/tank_brigade');
      if(muster)openMovement(muster);else fitMap();
      if(log.groundSupport.has('Assembly losses'))$('movementType').value='Assembly losses';
    }
    if(example==='field-cycle'||example==='rear-pressure'){
      views.clear();views.add('ground');paintViews();pinAsset('');
      $('speed').value='1800';
      const relief=log.movements.find(e=>e[4]===(example==='rear-pressure'?'Withdrawing':'Relief column'));
      if(relief)openMovement(relief);else fitMap();
      if(log.groundSupport.has('Ground fire'))$('movementType').value='Ground fire';
    }
    if(['pact-support','rava-aa','nato-cas','pact-cas','rocket-support'].includes(example)){
      views.clear();views.add('ground');paintViews();pinAsset('');
      $('speed').value='60';
      const choices=example==='rava-aa'?['Aircraft lost to vehicles','Vehicle AA']:
        example==='rocket-support'?['Rocket salvos']:
        [example==='nato-cas'?'A-10A releases':'Su-25 releases','Opposing CAS','Cancelled CAS','Vehicle AA','Helicopter raid','Pannonian CAS'];
      const kind=choices.find(k=>log.groundSupport.has(k));
      if(kind){
        $('movementType').value=kind;
        $('nextMovement').click();
      }else fitMap();
    }
    if(['nato-screen','nato-advance','rava-line'].includes(example)){
      views.clear();views.add('ground');paintViews();pinAsset('');
      $('speed').value='900';
      const id=example==='nato-screen'?'force/nato_acr_2':example==='nato-advance'?'force/nato_ad_1':'force/rlf_bde_1';
      const change=log.movements.find(e=>e[4]==='Advancing'&&e[1]>=log.m[6]&&
        (example==='rava-line'?log.objects.get(e[3])?.side==='enemy':e[3]===id));
      if(change){
        openMovement(change);
        // The attack order can precede movement at a defended crossing.
        const motion=example==='nato-advance'&&log.objects.get(id)?.states.find(s=>s[1]>=change[1]&&s[10]===2);
        seek(Math.min(log.end,motion?motion[1]+H/2:change[1]+H),true);
      }else if(log.objects.has(id)){
        seek(log.m[6],true);
        inspect(id,null,false);
      }
    }
    if(exactGround())fitMap();
    if(armDemo){
      inspectWeapon(armDemo);seek(Math.round(armDemo.start+.8*(armDemo.stop-armDemo.start)));
    }
  }catch(e){$('intro').textContent=e.message; console.error(e)}
}
function choose(i){
  options('runs',library.map(([label],j)=>[j,runNames[label]||faction[label.replaceAll(' ','_')]||label]),i);
  return loadRecording(i);
}
function files(list){
  if(!list.length)return;
  const first=library.length;
  for(const f of list)library.push([f.name,f]);
  choose(first);
}
$('runs').onchange=e=>loadRecording(+e.target.value);
$('open').onclick=()=>$('file').click();
$('file').onchange=e=>{files(e.target.files);e.target.value=''};
window.ondragover=e=>e.preventDefault();
window.ondrop=e=>{e.preventDefault();files(e.dataTransfer.files)};
$('help').onclick=()=>$('guide').showModal();
$('clock').onclick=()=>{
  if(!log)return;
  pause();
  $('timeHint').textContent=(log.scene?'':'Day and ')+'HH:MM:SS · optional milliseconds';
  $('timeInput').value=clock(now,false,true).replace('−','-');
  $('timeBounds').textContent=clock(log.start)+'   –   '+clock(log.end);
  $('goTime').showModal();$('timeInput').select();
};
$('closeTime').onclick=()=>$('goTime').close();
$('timeForm').onsubmit=e=>{
  e.preventDefault();
  const text=$('timeInput').value.trim();
  const parts=/^(?:D(\d+)\s+|T?[-−])?(\d+):([0-5]?\d)(?::([0-5]?\d)(?:\.(\d{1,3}))?)?$/i.exec(text);
  if(parts){
    const [,day,h,m,s=0,ms='']=parts;
    const negative=/^T?[-−]/i.test(text);
    const dayStart=day?(+day-1)*D:Math.max(0,Math.floor((now+log.m[4])/D))*D;
    const value=+h*H + +m*60000 + +s*1000 + +ms.padEnd(3,'0');
    const t=negative?-value:(log.scene?0:dayStart)+value-log.m[4];
    if(!(log.scene&&day)&&(!day||+day>0)&&(negative||log.scene||+h<24)&&t>=log.start&&t<=log.end){
      $('goTime').close();seek(t,true);return;
    }
  }
  $('timeBounds').textContent='Enter a time from '+clock(log.start)+' to '+clock(log.end);
  $('timeInput').select();
};
$('dismiss').onclick=()=>$('guide').close();
$('layers').onclick=()=>{if(log)$('filters').hidden=!$('filters').hidden};
$('panel').onclick=()=>{$('sidebar').hidden=!$('sidebar').hidden};


// Event and entity indexes are independent. A report can concern a site and a raid.
const categories=[['all','All losses'],['fleet','Our aircraft'],['enemy','Enemy aircraft'],['missiles','Missiles'],['hulls','Ground vehicles'],['sites','Other ground assets'],['scene','Local kills']];
function damageGroup(e){
  const layer=log.objects.get(e[3])?.layer;
  if(['air','localAir','fleet'].includes(layer)||e[10]==='aircraft')return 'aircraft';
  if(['defence','army','command','vehicles','formations','regiments'].includes(layer))return 'units';
  if(layer==='freight')return 'transport';
  return 'infrastructure';
}
const damageScopes=[['all','All damage'],['aircraft','Aircraft'],['units','Ground units'],
  ['infrastructure','Infrastructure'],['transport','Transport']];
const eventCause=e=>e[2]==='damage'?damageGroup(e):e[10];
function lossGroup(e){
  if(e[3].startsWith('gv/'))return 'hulls';
  return e[10]==='scene'?'scene':e[10]==='missile'||log.objects.get(e[3])?.layer==='missiles'?'missiles':e[3].startsWith('tail/')?'fleet':e[3].startsWith('raid/')?'enemy':'sites';
}
function setTab(k,scope){
  if(!log)return;
  tab=k;cause='';$('search').value='';
  $('sidebar').hidden=false;
  document.querySelectorAll('[data-tab]').forEach(b=>b.setAttribute('aria-selected',String(b.dataset.tab===tab)));
  const types=[...new Set([...log.objects.values()].map(o=>o.layer))].sort();
  if(tab==='losses')options('scope',categories,scope||(log.events.some(e=>e[2]==='kills'&&lossGroup(e)==='fleet')?'fleet':'all'));
  else if(tab==='damage')options('scope',damageScopes,scope||'all');
  else if(tab==='inspect')options('scope',[['all','All units'],...types.map(k=>[k,caption(k)])],scope||'all');
  else options('scope',[['all','All events'],...matrix.map(k=>[k,caption(k)])],scope||'all');
  $('search').placeholder=tab==='inspect'?'Find unit or site…':'Search log…';
  refresh();
}
document.querySelectorAll('[data-tab]').forEach(b=>b.onclick=()=>setTab(b.dataset.tab));
$('scope').onchange=$('search').oninput=()=>{cause='';if(tab==='inspect')clearSelection();refresh()};
function clearSelection(){selected='';focusEvent=null;passOrigin=null;follow=false}
function related(e,id){
  if(id&&(e.member===id||e.path?.o?.id===id))return true;
  const member=log.objects.get(id);
  if(member?.slot&&e[3]===member.parent&&!e.member&&['sorties','weapons','alerts','jamming'].includes(e[2]))return true;
  if(e[2]==='missiles'&&e[5].split('\n').includes('Fired by '+id))return true;
  const eye=recording.observers.get(id)?.sensor;
  return id && (e[3]===id||e[6]===id||eye&&e[6]===eye||log.objects.get(e[3])?.parent===id||
    knownView()&&e[2]==='contacts'&&[id,eye].filter(Boolean).includes(log.objects.get(e[3])?.observer));
}
function refresh(){
  if(!log)return;
  const q=$('search').value.toLowerCase().trim(), k=$('scope').value;
  syncPicture();
  const auxiliary=!knownView()&&log.changes.length;
  const events=auxiliary&&tab==='events'&&k==='contacts'?log.changes:
    auxiliary&&tab==='inspect'&&selected?[...log.events,...log.changes].sort(byTime):log.events;
  const filter=events.filter(e=>{
    if(e[1]<log.start||knownView()&&e[1]>now)return false;
    // Keep repeated compatibility checks in the aircraft history, scoped
    // sorties and searches without flooding the unfiltered event feed.
    if(tab==='events'&&k==='all'&&!q&&['Incompatible seeker','Compatible weapon expended',
        'Signal differs from briefing','ARM emission ceased','ARM emission resumed'].includes(e[4]))return false;
    if(knownView()&&!log.obs&&tab==='events'&&k==='all'&&e.quiet&&!q)return false;
    if(!relevant(e)||!isOn('log/'+e[2])||!isOn(log.objects.get(e[3])?.side))return false;
    if(tab==='damage'&&(e[2]!=='damage'||k!=='all'&&k!==damageGroup(e)))return false;
    if(tab==='losses'&&(e[2]!=='kills'||k!=='all'&&k!==lossGroup(e)))return false;
    if(tab==='events'&&k!=='all'&&k!==e[2])return false;
    if(tab==='inspect')return !selected||related(e,selected)||e===focusEvent;
    return !q||[e[3],e[4],e[5],e[5].includes('_class')?armDescription(e[5]):'',e[6],e[10],name(e[3]),name(e[6]),e.member&&name(e.member)].join(' ').toLowerCase().includes(q);
  });
  if(tab==='losses'||tab==='damage')drawBreakdown(filter);
  matches=cause?filter.filter(e=>eventCause(e)===cause):filter;
  if(tab==='inspect'&&!selected&&!focusEvent){
    items=[...log.objects.values()].filter(o=>visible(o)&&(!knownView()||sample(o)&&!inactive(sample(o)))&&(k==='all'||o.layer===k)&&
      (!q||[o.name,o.kind,o.id,o.parent].join(' ').toLowerCase().includes(q))).sort((a,b)=>a.name.localeCompare(b.name));
  }else items=matches;
  current=null;
  index=-1;
  seek(now,true);
}
function drawBreakdown(list){
  const box=$('summary');box.replaceChildren();
  const damage=tab==='damage';
  const title=el('h2',box,list.length+(damage?(list.length===1?' damage event ':' damage events '):(list.length===1?' loss ':' losses ')));
  el('span',title,'full recording');
  const counts=new Map();
  for(const e of list)counts.set(eventCause(e),1+(counts.get(eventCause(e))||0));
  const palette=damage?[gold,blue,mint,'#c5afff']:[red,gold,blue,mint,'#c5afff','#da939f'];
  const bar=el('div',box,null,'counts');
  [...counts].sort((a,b)=>b[1]-a[1]).forEach(([kind,n],i)=>{
    const col=palette[i%palette.length], segment=el('div',bar);
    segment.style.background=col;segment.style.flex=n;
    const b=button(box,n+' '+(kind||'unspecified'),()=>{cause=cause===kind?'':kind;refresh()},'cause'+(cause===kind?' active':''));
    b.style.color=col;
  });
}
function inspect(id,event=null,centre=true){
  if(tab!=='inspect'||!selected){
    previousView={tab,scope:$('scope').value,query:$('search').value,cause,cx,cy,z,span,left,now};
  }
  pause();clearSelection();selected=id;focusEvent=event;
  if(event)now=event[1];
  const obj=log.objects.get(id);
  if(obj?.id.startsWith('gv/')&&views.size&&!views.has('ground')){
    views.add('ground');paintViews();
  }
  if(!knownView()&&!event && obj?.states.length && now<obj.states[0][1])now=Math.min(log.end,obj.states[0][1]);
  const s=sample(obj);
  const x=event?.[7]??s?.[3], y=event?.[8]??s?.[4];
  if(centre && x!=null){cx=x;cy=y}
  if(centre)followEye=false;
  if(centre && s?.[3]!=null && !inactive(s) && !event?.[11])follow=true;
  if(centre && event?.[11]){
    const pts=event[11].slice(0,3).filter(a=>a[1]!=null);
    if(pts.length>1){
      const xx=pts.map(p=>p[1]),yy=pts.map(p=>p[2]);
      const left=Math.min(...xx),right=Math.max(...xx),top=Math.max(...yy),bottom=Math.min(...yy);
      cx=(left+right)/2;cy=(top+bottom)/2;
      z=Math.min(z,.75*map.clientWidth/Math.max(1,right-left),.6*map.clientHeight/Math.max(1,top-bottom));
    }
  }
  if(!selected && !event)return;
  if(centre&&event?.[2]==='kills'&&!knownView()){
    const shooter=defenceSite(log.objects.get(event[6]));
    const profile=rangeProfile(shooter,sample(shooter));
    if(profile?.fire&&isOn('fireRing')&&visible(shooter)){
      const radius=Math.max(profile.fire,Math.hypot((x??profile.s[3])-profile.s[3],(y??profile.s[4])-profile.s[4]));
      follow=false;cx=profile.s[3];cy=profile.s[4];z=.365*Math.min(map.clientWidth,map.clientHeight)/radius;
    }
  }
  if(centre&&event?.path&&pathVisible(event.path))frameWeapon(event.path);
  setTab('inspect');
}
function showEvent(e){
  const emitter=e[2]==='jamming'&&airAsset(log.objects.get(e[6]));
  const id=e.member??e.path?.o?.id??(emitter?e[6]:log.objects.has(e[3])?e[3]:log.objects.has(e[6])?e[6]:e[3]);
  inspect(id,e);
}
// The inspector changes while the clock runs. Hold the displayed row between press and click.
$('summary').addEventListener('pointerdown',e=>{
  if(e.target.closest('button,summary'))pause();
});
// Each enemy member ID belongs to a single sortie. Match its actual
// weapons events, never the package result or a neighbour's impact.
function passDetails(box,o,e){
  if(!groundOverview()||!e?.groundRelease||e[3]!==o.id||!supportVisible(e))return;
  const row=el('div',box,null,'observed weapon supportPass');
  el('div',row,e[4]+' · '+clock(e[1],false,true));
  el('small',row,e[5]);
  if(!o.id.startsWith('raid/')||!isOn('log/weapons')||e[4]==='Pass cancelled'||e[4]==='Helicopter profile')return;
  const events=log.supportWeapons.get(o.id)||[];
  const fired=events.find(r=>r[2]==='weapons'&&r[4].startsWith('Release · '));
  if(!fired)return;
  const impact=events.find(r=>r[2]==='weapons'&&r[1]>=fired[1]&&r[1]<=log.end&&/^(Hit|Miss|No effect) · /.test(r[4]));
  el('small',row,fired[5]);
  // The filed report can predate both the sortie and the start of this recording.
  // Only describe the report at planning time. A later FAC call may change the aim.
  if(isOn('log/plans')){
    const raid=log.objects.get(o.parent)?.parent;
    const plan=log.supportPlans.get(raid);
    const age=plan&&plan[1]<=e[1]&&plan[5].match(/Ground contact · reported grid · ([\d.]+) h old/);
    if(age)el('small',row,'Ground report was '+age[1]+' h old when the mission was planned.');
  }
  const link=(label,r)=>button(row,label,()=>{
    const origin=passOrigin||e;
    r.groundRelease=e.groundRelease;
    inspect(o.id,r);passOrigin=origin;follow=false;
    frameSupportPath(o.id,fired[1]);seek(r[1],true);
  });
  if(now>fired[1])link('Back to release',fired);
  if(!impact)el('small',row,'Outcome outside this recording');
  else if(impact[1]>now)link('Go to impact · +'+((impact[1]-fired[1])/1000).toFixed(1)+' s',impact);
  else if(impact!==e)el('small',row,impact[4]);
}
function details(){
  if(tab==='losses'||tab==='damage')return;
  const box=$('summary');
  const o=log.objects.get(selected), s=sample(o);
  if(tab==='events'||!selected&&!focusEvent){
    const str=items.length.toLocaleString()+(tab==='events'?' events':' units and sites')+(knownView()?'  ·  Through cursor':'  ·  Full recording');
    if(box.textContent!==str){box.replaceChildren();el('small',box,str)}
    return;
  }
  const losses=!knownView()&&s&&isDead(s)&&recording.casualties.get(selected);
  const e=focusEvent||(o?.loss&&o.loss[1]<=now?o.loss:null)||(losses?losses[upper(losses,now)-1]:null);
  const sensorOwner=recording.observers.get(selected)?.sensor||selected;
  if(current && (!log.hulls?.has(selected)||current[5]===now) && !pinned && !o?.parts && !o?.path && !o?.plot && !airAsset(o) && !recording.sensorOwners.has(sensorOwner) && current[3]===upper(recording.bySubject.get(selected)||[],now) &&
     current[4]===Math.floor(now/60000) && current[0]===s?.[1] && current[1]===e && current[2]===follow && !s?.[10])return;
  current=[s?.[1],e,follow,upper(recording.bySubject.get(selected)||[],now),Math.floor(now/60000),now];
  const same=box.dataset.id===selected;
  const open=new Set(same?[...box.querySelectorAll('.airFold[open]')].map(x=>x.dataset.fold):[]);
  const navExpanded=same&&box.querySelector('.navHistory[open]');
  const radarExpanded=same&&box.querySelector('.radarReturns[open]');
  const expanded=same&&box.querySelector('details[open]:not(.navHistory):not(.radarReturns):not(.airFold)');
  const top=same?box.scrollTop:0;box.dataset.id=selected;
  box.replaceChildren();
  const b=button(box,'×',()=>{clearSelection();setTab('inspect')});b.style.float='right';
  if(previousView)button(box,'‹ Back to '+previousView.tab,()=>{
    pause();clearSelection();
    const v=previousView;previousView=null;
    cx=v.cx;cy=v.cy;z=v.z;span=v.span;left=v.left;now=v.now;$('window').value=String(span);
    setTab(v.tab,v.scope);$('search').value=v.query;cause=v.cause;refresh();
  });
  const showFlight=s&&!knownView()&&airAsset(o)&&o.kind!=='missile';
  const title=el('h2',box,o?.name||e?.[4]||selected);
  if(showFlight){
    title.textContent=airLabel(o.name);
    title.className='airTitle';
    el('span',title,caption(o.side));
  }
  if(showFlight)passDetails(box,o,e);
  const actions=showFlight?flightPanel(box,o,s,open):null;
  if(showFlight)pilotPanel(box,o,s,open);
  const technical=showFlight?airFold(box,'data','Telemetry & condition',open):box;
  if(o)el('small',technical,[caption(o.side),caption(o.layer),o.kind===o.layer?'':o.kind].filter(Boolean).join('  /  '));
  if(s){
    if(Number.isFinite(s.yaw)){
      const heading=(Math.round(90+s.yaw*180/Math.PI)+360)%360;
      el('small',technical,'Track '+String(heading).padStart(3,'0')+'°');
      const history=recording.airDecisions?.get(o.id);
      const recent=history?.[upper(history||[],now)-1];
      if(recent&&now-recent[1]<=20000){
        const text=recent[5].replace(/^(raid[\d/]+member\/\d+|tail\/\d+)/,id=>name(id)).replaceAll('_',' ');
        button(technical,recent[4]+' · '+text,()=>showEvent(recent)).title=clock(recent[1],false,true);
      }
    }
    const finished=!knownView()&&o.path?.finish&&o.path.stop<=now;
    const state=finished?'Flight ended · '+o.path.outcome.replaceAll('_',' '):s[6];
    let info=o.plot&&supportingSources(s).length>2?
      s[8].replace(/^Presence corroborated by .+\n/m,''):equipmentReadout(o,s);
    const sectors=[];
    if(!knownView()&&o.layer==='formations'){
      info=info.replace(/\n([^\n]+) · flank \/ centre \/ flank \(m\) (\d+) \/ (\d+) \/ (\d+)/g,
        (_,axis,a,b,c)=>{sectors.push([axis,[+a,+b,+c]]);return ''});
      info=info.replace('Moving body · 0 km/h',s[10]===2?'Speed · <1 km/h':'Stationary')
               .replace('Moving body · ','Speed · ');
    }
    const body=o.members?info.split('\n').filter(line=>!line.includes(' remaining · ')&&!line.startsWith('Damage reports in flight')).join('\n'):info;
    const health=o.plot||o.layer==='missiles'||o.layer==='localAir'||o.members||o.slot||o.layer==='equipment'?'':'   ·   '+Math.round(s[7]/10)+'%';
    el('div',technical,state+(showFlight&&health?'   ·   Condition '+Math.round(s[7]/10)+'%':health)+(s[5]?'  ·  '+Math.round(s[5])+' m':'')+'\n'+body,'detail');
    for(const [axis,depths] of sectors){
      const section=el('div',technical,'','groundDepth');
      el('small',section,axis+' · depth from border');
      const scale=Math.max(1,...depths);
      depths.forEach((v,j)=>{
        const row=el('div',section);
        el('span',row,['Flank A','Centre','Flank B'][j]);
        const bar=el('span',row);
        el('i',bar).style.width=100*v/scale+'%';
        el('span',row,(v/1000).toFixed(2)+' km');
      });
    }
    if(o.layer==='fleet'&&!knownView()&&!isDead(s)){
      const base=log.objects.get(s[9]),field=sample(base);
      if(base?.layer==='fields'&&field){
        const atBase=['Ready','Servicing','Recovery'].includes(s[6]);
        el('small',technical,(atBase?'Station':'Assigned field')+' · '+base.name+' · '+field[6]+' '+Math.round(field[7]/10)+'%');
        if(atBase&&field[7]===0)el('div',technical,'Airfield unavailable. Aircraft condition is tracked separately.','detail');
        if(atBase){
          const stocks=field[8].split('\n').find(line=>/jet_kg|air_loads|parts/.test(line)&&!line.startsWith('Inbound'));
          if(stocks)el('small',technical,'On hand · '+stocks);
        }
      }
    }
    if(s[3]!=null&&!knownView()){
      const next=o.states[upper(o.states,now)];
      const measured=s.motionTime??s[1];
      const between=s[10]===2?groundLeg(o,s,next):s.motionEnd||s[10]&&next?.[10];
      const mode=measured===now?'Recorded':between?'Interpolated':'Last recorded';
      const vertical=altitudeLeg(o,s);
      el('small',technical,positionText(s)+(vertical?' · '+vertical:'')+' · '+mode+' '+clock(measured,false,true),'position');
    }
    if(!knownView()&&airAsset(o)){
      navigationCard(showFlight&&navigationAt(o)?airFold(box,'navigation','Route & order history',open):box,o);
      if(navExpanded)box.querySelector('.navHistory')?.setAttribute('open','');
    }
    if(o.memberDamage&&!knownView()){
      const last=o.memberDamage[upper(o.memberDamage,now)-1];
      if(last&&last!==e)button(box,'Damage · '+clock(last[1]),()=>showEvent(last));
    }
    if(s[3]!=null&&knownView())el('small',box,coord(s[3],s[4])+'  ·  '+(s[10]&&s[1]<now&&o.states[upper(o.states,now)]?.[10]?'between samples, last ':'')+clock(s[1]));
  }else if(o?.states.length)el('div',box,'No position at this time.','detail');
  if(e){
    el('h4',box,caption(e[2])+'    '+clock(e[1],false,true));
    if(!knownView()&&e[7]!=null)el('small',box,positionText(['',0,'',e[7],e[8],e[9]]),'position');
    if(groundOverview()&&(e.interdiction||e.rearOrder)){
      if(e.interdiction&&e[4].includes('reserve')){
        el('small',box,'The impact percentage measures the reported site. The next ground update applies the loss to unit strength and equipment.');
      }
      const plan=e.rearOrder?e:log.supportPlans?.get(log.objects.get(e[6])?.parent);
      if(plan?.rearOrder&&supportVisible(plan)){
        el('div',box,plan.rearOrder+' · '+plan.reportSource,'detail mint');
        if(e.rearOrder){
          el('small',box,'Reported aim point at planning time. A mission order does not confirm a hit.');
        }else if(plan[1]>log.m[6]||!log.m[6]){
          button(box,'Inspect strike order',()=>inspect(plan[3],plan));
        }
      }
    }
    if(e.groundKill&&supportVisible(e)){
      const shooter=log.objects.get(e[6]);
      button(box,'Firing vehicle · '+shooter.name,()=>inspect(shooter.id));
    }
    if(e[11])el('div',box,signalText(e),'detail mint');
    if(!knownView()&&['Misidentifications','Corrected IDs','Uncertain CAS','Friendly fire'].includes(dutyRole(e))){
      const target=e[6]||e[5].split(' · ')[0];
      el('small',box,'Objective target · '+(log.objects.get(target)?.name||target));
      if(e[2]==='sorties'){
        const history=recording.airIdentity.get(e[3])||[];
        for(let i=upper(history,e[1])-1;i>=0;i--){
          const report=history[i];
          if(!report[5].startsWith(target+' · '))continue;
          button(box,'Pilot ID · '+clock(report[1])+' · '+pilotText(report[5]),()=>showEvent(report));
          break;
        }
        if(log.objects.has(target))button(box,'Inspect '+name(target),()=>inspect(target));
      }
      for(const peer of log.events)if(peer!==e&&peer[1]===e[1]&&peer[3]===e[3]&&peer[6]===e[6]&&
        ['Misidentification','Friendly fire · CAS','Ground support · CAS','Uncertain CAS · Engage'].includes(peer[4]))
        button(box,peer[4],()=>showEvent(peer));
    }
    if(!knownView()&&e.radarReport){
      const r=e.radarReport;
      button(box,'Radar report · '+clock(r[1])+' · '+(log.objects.get(r[3])?.name||r[3]),()=>showEvent(r));
    }
    el('div',box,(o?e[4]:'')+(e[5]!==s?.[8]?'\n'+e[5]:''),'detail');
    if(e[2]==='kills'){
      if(e[10]==='scene'&&!knownView())lastSensorFix(box,e);
      if(!knownView()&&isOn('log/sorties')){
        const slot=e[5].match(/^Flight member (\d+)/);
        const victim=slot?e[3]+'/member/'+slot[1]:e[3];
        const incident=recording.friendlyLoss.get(e[1]+'|'+victim);
        if(incident)button(box,'Friendly fire · '+name(incident[3]),()=>showEvent(incident));
      }
      // Only direct resolver evidence is eligible. A nearby or same-hour sortie is not evidence.
      const site=e[3].startsWith('tail/')?e[6]:e[3];
      const cited=new Set(e[5].split('\n'));
      const hits=log.events.filter(x=>x[2]==='damage'&&x[3]===site&&x[1]<=e[1]&&
        x[1]>e[1]-H-1&&x[4].startsWith('Hit · ')&&cited.has(x[5]));
      for(const hit of hits)button(box,'↗ '+clock(hit[1])+'  '+hit[4],()=>showEvent(hit));
    }
  }
  weaponDetails(box,o,e);
  if(s||e?.[2]==='kills')aircraftDetails(showFlight?airFold(box,'activity','Decisions & mission record',open):box,o,s,e);
  if(s)assetAwareness(box,o,s);
  if(s?.[3]!=null){
    button(actions||box,follow?'Following':'Follow',()=>{followEye=false;follow=!follow;seek(now)},follow?'active':'');
    button(actions||box,'Zoom in',()=>{cx=s[3];cy=s[4];z=Math.min(8,Math.max(z*2,fitZoom*10));drawMap()});
    if(exactGround()&&log.hulls.has(o.id)&&isOn('vehicles')&&isOn(o.side))
      button(box,'Fit formation',()=>frameMap(log.hulls.get(o.id))).title='Frame this unit’s vehicles at the current time';
    const i=upper(o.states,now);
    if(i>1)button(box,'‹ State',()=>{pause();seek(o.states[i-2][1])});
    if(!knownView()&&i<o.states.length&&o.states[i][1]<=log.end)button(box,'State ›',()=>{pause();seek(o.states[i][1])});
  }
  const links=new Set([o?.parent,s?.[9],e?.[3],e?.[6]]);
  if(!knownView()&&o?.layer==='fleet'){
    const report=(e?.[5]||s?.[8]||'').match(/([a-z_]+) → (raid\/\d+)/);
    if(report){links.add(report[1]);links.add(report[2])}
  }
  for(const id of links)if(id&&id!==selected&&log.objects.has(id))button(box,'↗ '+name(id),()=>inspect(id));
  if(!knownView()&&o?.layer==='formations'){
    const orders=o.states.filter((row,j)=>row[1]<=log.end&&(!j||row[6]!==o.states[j-1][6]));
    if(orders.length>1){
      const index=upper(orders,now)-1;
      el('h4',box,'Formation movement');
      const select=el('select',box);
      select.style.width='100%';
      select.onpointerdown=pause;
      for(const row of orders)select.add(new Option(clock(row[1])+' · '+row[6],String(row[1])));
      select.selectedIndex=index;
      select.onchange=()=>{pause();follow=true;seek(Number(select.value),true)};
    }
  }
  if(!knownView()&&o?.id.startsWith('gv/')){
    const transitions=o.states.filter((v,i)=>i&&v[6]!==o.states[i-1][6]&&
      !(['March','Deployed'].includes(v[6])&&['March','Deployed'].includes(o.states[i-1][6])));
    if(transitions.length){
      el('h4',box,'Condition history');
      for(const v of transitions)button(box,clock(v[1])+' · '+v[6],()=>{
        pause();follow=true;seek(v[1],true);
      },v[1]===now?'active':'');
    }
  }
  if(!knownView()&&log.hulls?.has(selected)){
    const byType=new Map();
    let count=0;
    for(const v of log.hulls.get(selected)){
      const state=sample(v);
      if(!state)continue;
      if(!byType.has(v.kind))byType.set(v.kind,[]);
      byType.get(v.kind).push([v,state[6]]);
      count++;
    }
    el('h4',box,'Ground vehicles · '+count+' including wrecks');
    for(const [type,rows] of byType){
      const totals=new Map();
      for(const [,status] of rows)totals.set(status,(totals.get(status)||0)+1);
      const select=el('select',box);
      select.style.width='100%';
      select.onpointerdown=pause;
      select.add(new Option(type+' · '+rows.length,''));
      for(const [v,status] of rows)select.add(new Option(status+' · '+v.name,v.id));
      select.onchange=()=>{
        if(!select.value)return;
        z=Math.min(8,Math.max(z,fitZoom*110));
        inspect(select.value);
      };
      el('small',box,[...totals].map(([k,n])=>n+' '+k).join(' · '));
    }
  }
  if(o?.layer==='fields'||o?.layer==='plans'||o?.layer==='formations'){
    const children=[...log.objects.values()].filter(a=>{
      if(a.id.startsWith('gv/')||a.layer==='equipment'||!visible(a))return false;
      const p=sample(a);
      return p&&!inactive(p)&&(a.parent===selected||p[9]===selected);
    });
    if(children.length){
      el('h4',box,'Linked units   ·   '+children.length);
      for(const a of children)button(box,(isDead(sample(a))?'× ':'')+a.name,()=>inspect(a.id));
    }
  }
  if(radarExpanded)box.querySelector('.radarReturns')?.setAttribute('open','');
  if(expanded)box.querySelector('details:not(.navHistory):not(.radarReturns):not(.airFold)')?.setAttribute('open','');
  box.scrollTop=top;
}
function makeRow(i,before=false){
  const list=$('rows'), item=items[i], event=Array.isArray(item);
  const row=button(list,'',()=>event?showEvent(item):inspect(item.id),'row');
  if(before)list.prepend(row);
  row.dataset.i=i;
  if(event){
    const time=el('div',row,clock(item[1]),'stamp');
    el('span',time,caption(item[2])).style.color=eventColor(item[2]);
    if(item[2]==='damage')el('b',row,name(item.member||item[3])+' · damaged');
    else if(item.member&&item[2]==='kills')el('b',row,name(item.member)+' · lost');
    else el('b',row,item[4].replace(/(flight [^·]+) · \1$/, '$1'));
    const detail=item[5].split('\n');
    let summary=detail.join(' · ');
    if(item[2]==='kills'){
      const n=detail.indexOf('Contributing strikes on field');
      if(n>=0)summary=name(item[6])+' · '+detail.slice(n+1).join(' / ');
      else if(detail[0]==='Strike evidence')summary=detail[1];
      else if(detail.some(t=>t.startsWith('Shot down by ')))summary=detail.at(-1);
    }
    el('small',row,armDescription(summary));
  }else{
    el('b',row,item.name).style.color=color(item);
    el('small',row,caption(item.layer)+'  ·  '+item.id);
  }
  return row;
}
function highlight(){
  const list=$('rows');
  for(const row of list.children){
    const i=+row.dataset.i, e=items[i];
    if(!Array.isArray(e))continue;
    row.classList.toggle('later',e[1]>now);
    row.classList.toggle('here',i===index);
  }
}
function eventList(force){
  const browse=tab==='inspect'&&!selected&&!focusEvent;
  const next=browse?0:focusEvent?.[1]===now&&items.includes(focusEvent)?items.indexOf(focusEvent):upper(items,now)-1;
  if(!force && next===index)return;
  const list=$('rows');index=next;
  if(force||index<scrollTopIndex||index>=rowCount){
    list.replaceChildren();
    scrollTopIndex=Math.max(0,index-30);rowCount=Math.min(items.length,scrollTopIndex+85);
    for(let i=scrollTopIndex;i<rowCount;i++)makeRow(i);
    if(!items.length)el('p',list,selected?'No linked events.':'No matching records.','muted').style.margin='18px';
  }
  highlight();
  const target=list.children[Math.max(0,index-scrollTopIndex)];
  if(target)list.scrollTop=target.offsetTop-list.firstElementChild.offsetTop-65;
}
$('rows').onscroll=()=>{
  const list=$('rows');
  if(list.scrollTop<10 && scrollTopIndex>0){
    const h=list.scrollHeight;
    for(let j=0;j<40 && scrollTopIndex>0;j++)makeRow(--scrollTopIndex,true);
    list.scrollTop+=list.scrollHeight-h;highlight();
  }else if(list.scrollTop+list.clientHeight>list.scrollHeight-60 && rowCount<items.length){
    for(let j=0;j<40 && rowCount<items.length;j++)makeRow(rowCount++);
    highlight();
  }
};


// Map coordinates are metres ENU. Only glyph placement and label offsets use pixels.
function canvas(id){
  const node=$(id), ratio=window.devicePixelRatio||1, w=node.clientWidth,h=node.clientHeight;
  if(node.width!==Math.round(w*ratio)||node.height!==Math.round(h*ratio)){
    node.width=Math.round(w*ratio);node.height=Math.round(h*ratio);
  }
  const ctx=node.getContext('2d');
  ctx.setTransform(ratio,0,0,ratio,0,0);
  ctx.clearRect(0,0,w,h);
  return [ctx,w,h];
}
function fitMap(){frameMap()}
function frameMap(members){
  if(!log)return;
  const scene=log.scene;
  if(exactGround()){
    let minX=Infinity,minY=Infinity,maxX=-Infinity,maxY=-Infinity;
    for(const o of members||log.objects.values()){
      if(!onGround(o)||!visible(o))continue;
      // Fit all uses one frame for playback. Fit formation uses current
      // samples and leaves the theatre zoom reference unchanged.
      for(const s of members?[sample(o)]:o.states){
        if(!s||s[1]>log.end||s[3]==null||inactive(s)||isDead(s)&&!isOn('lost'))continue;
        minX=Math.min(minX,s[3]);maxX=Math.max(maxX,s[3]);
        minY=Math.min(minY,s[4]);maxY=Math.max(maxY,s[4]);
      }
    }
    if(minX<=maxX){
      const w=map.clientWidth,h=map.clientHeight;
      const top=Math.min(h*.35,$('groundOverview').offsetTop+($('frontStudy').hidden?58:190)),bottom=Math.min(94,h*.22);
      const side=Math.min(w*.14,65);
      z=Math.min((w-side*2)/Math.max(1000,maxX-minX),(h-top-bottom)/Math.max(1000,maxY-minY));
      if(!members)fitZoom=z;
      cx=(minX+maxX)/2;cy=(minY+maxY)/2+(top-bottom)/(2*z);
      follow=false;followEye=false;current=null;details();drawMap();return;
    }
  }
  if(members)return;
  let west=-183000,east=146000,south=-180000,north=145000;
  // Fit only stations that exist in the selected picture.
  if(!scene)for(const o of log.objects.values()){
    if(o.layer!=='fields'||o.side!=='enemy'||!o.id.includes('_station_'))continue;
    const s=sample(o);
    if(s?.[3]==null)continue;
    west=Math.min(west,s[3]-20000);east=Math.max(east,s[3]+20000);
    south=Math.min(south,s[4]-20000);north=Math.max(north,s[4]+40000);
  }
  if(scene){
    west=east=south=north=0;
    for(const o of log.objects.values())for(const s of knownView()?[sample(o)]:o.states){
      if(s?.[3]==null||knownView()&&(inactive(s)||!visible(o)))continue;
      west=Math.min(west,s[3]);east=Math.max(east,s[3]);north=Math.max(north,s[4]);south=Math.min(south,s[4]);
    }
  }
  cx=(east+west)/2;cy=(south+north)/2;
  const margin=scene&&knownView()?Math.min(186,map.clientHeight*.4):0;
  const minimum=margin?10000:500;
  z=fitZoom=Math.min(map.clientWidth/Math.max(east-west,minimum),(map.clientHeight-margin)/Math.max(north-south,minimum))*.91;
  if(margin)cy+=margin*.14/z;
  follow=false;followEye=false;drawMap();
}
function scaleAt(x,y,f){
  const next=clamp(z*f,Math.min(fitZoom*.25,.0003),12);
  cx+=(x-$('map').clientWidth/2)*(1/z-1/next);
  cy-=(y-$('map').clientHeight/2)*(1/z-1/next);
  z=next;follow=false;drawMap();
}
function baseMap(c,w,h,X,Y){
  const line=(p,stroke,width,fill=null)=>{
    if(!p?.length)return;
    c.beginPath();
    for(let j=0;j<p.length;j+=2)c.lineTo(X(p[j]),Y(p[j+1]));
    if(fill){c.closePath();c.fillStyle=fill;c.fill()}
    if(stroke){c.strokeStyle=stroke;c.lineWidth=width;c.stroke()}
  };
  c.lineJoin='round';c.lineCap='round';
  if(!log.scene&&geo&&isOn('terrain')){
    line(geo.land,null,0,'#303234');
    for(const [p,r] of geo.ridges){
      for(let i=6;i>=1;i--)line(p,'#c2c1bc09',r*z*i/3);
    }
    line(geo.land,null,0);c.save();c.clip();
    const detail=groundOverview()&&z>.012;
    for(const p of geo.forests)line(p,detail?'#639879':'#6a746a55',.7,detail?'#365e49a0':'#40493f70');
    if(detail&&isOn('towns'))for(const [x,y,,,radius] of geo.towns){
      if(!radius)continue;
      c.fillStyle='#b5a58a26';c.beginPath();c.arc(X(x),Y(y),radius*z,0,Math.PI*2);c.fill();
    }
    c.setLineDash([3,4]);
    for(const p of geo.regions)line(p,'#a4a7aa45',1);
    c.restore();
    line(geo.land,'#979a9c',1.3);
    if(geo.borders){
      line(geo.borders.nato,'#77aaf0',2);
      line(geo.borders.warsaw_pact,'#e77e77',2);
      c.save();c.font='600 11px system-ui';c.textAlign='center';
      c.fillStyle='#99bef2';c.fillText('NATO',X(-213000),Y(17000));
      c.fillStyle='#f4a29e';c.fillText('WARSAW PACT',X(35000),Y(153000));
      c.restore();
    }
  }
  const grid=[5,10,25,50,100,250,500,1000,2000,5000,10000,25000,50000,100000,250000,500000,1000000].find(v=>v*z>=76)||1000000;
  for(let x=X(0)%(grid*z);x<w;x+=grid*z){
    c.fillStyle='#e3e3e30d';c.fillRect(x,0,1,h);
    for(let y=Y(0)%(grid*z);y<h;y+=grid*z){
      c.fillStyle='#c2c2c229';c.fillRect(x-3,y,7,1);c.fillRect(x,y-3,1,7);
    }
  }
  for(let y=Y(0)%(grid*z);y<h;y+=grid*z){c.fillStyle='#e3e3e30d';c.fillRect(0,y,w,1)}
  $('scale').textContent=grid>=1000?grid/1000+' km':grid+' m';$('scale').style.width=grid*z+'px';
  if(!log.scene&&geo){
    if(isOn('water')){
      geo.rivers.forEach((p,i)=>{
        const width=groundOverview()?geo.riverWidths?.[i]||110:110;
        line(p,'#567b92',clamp(width*z,1.7,groundOverview()?50:14));
      });
      for(const p of geo.lakes)line(p,'#577d92',1,'#3c5869');
    }
    if(isOn('roads')){
      const detail=groundOverview()&&z>.012;
      for(const p of geo.roads)line(p,detail?'#c6b79eb5':'#88888588',clamp(16*z,1,6));
      if(detail&&isOn('water'))for(const [x,y,angle] of geo.decks||[]){
        c.save();c.translate(X(x),Y(y));c.rotate(-angle);
        const r=clamp(155*z,8,36);
        c.fillStyle='#222628';c.fillRect(-r,-5,2*r,10);
        c.fillStyle='#e2c384';c.fillRect(-r,-3,2*r,6);
        c.fillStyle='#655e52';c.fillRect(-r,-1.5,2*r,3);c.restore();
      }
    }
    if(isOn('pipe')&&topic('logistics')){
      c.setLineDash([2,5]);
      for(const p of geo.pipelines)line(p,'#b08b6190',1.4);
    }
    if(isOn('rail')){
      c.setLineDash([5,3]);
      for(const p of geo.railways)line(p,'#b8abc197',1.2);
    }
    c.setLineDash([]);
  }
  if(isOn('routes')&&topic('logistics'))for(const r of log.routes.values())line(r[upper(r,now)-1]?.[3],'#f6c27466',1.5);
  const study=groundOverview()&&views.size===1&&isOn('front')&&log.comparison?.length;
  $('frontStudy').hidden=!study;
  if(groundOverview()&&!$('groundUnit').hidden){
    const id=['formations','regiments'].includes(log.objects.get(selected)?.layer)?selected:'';
    if($('groundUnit').value!==id)$('groundUnit').value=id;
  }
  if(isOn('front')&&(topic('air')||topic('ground'))){
    const p=log.front[upper(log.front,now)-1]?.[2];
    line(p,'#fc776926',10);line(p,'#fb8577',2.3);
    if(study){
      const row=log.comparison[upper(log.comparison,now)-1];
      const show=$('showControl').checked;
      $('frontDelta').textContent='';
      $('frontLegend').hidden=!show;
      if(row&&show&&p?.length===row[2].length){
        const [,t,q,gap,,hits]=row;
        c.save();c.setLineDash([7,5]);line(q,blue,2.5);c.setLineDash([]);
        c.restore();
        const size=Math.abs(gap)>=1000?(Math.abs(gap)/1000).toFixed(2)+' km':Math.round(Math.abs(gap))+' m';
        const diff=Math.abs(gap)<1?'Fronts coincide':size+(gap>0?' deeper into Pannonia':' less penetration');
        $('frontDelta').textContent='H+'+Math.round(t/H)+' · '+hits+(hits===1?' hit':' hits')+' · '+diff+(Math.abs(gap)<1?'':' at widest gap');
        $('frontDelta').title='Solid red shows the campaign. Dashed blue shows the same seed without direct interdiction damage. Each front develops independently after the first hit.';
      }
    }
  }
}
// Read transmitter transitions, never an order, contact or RWR reception.
// A formation shows its most active live member, even when the lead is silent.
function radarModeAt(o,s){
  if(knownView()||!isOn('radarTx')||!airborne(o,s))return;
  if(o.members){
    let search;
    for(const id of o.members){
      const member=log.objects.get(id);
      const mode=radarModeAt(member,sample(member));
      if(mode==='Guidance')return mode;
      if(mode)search=mode;
    }
    return search;
  }
  if(!(s[5]>=50))return;
  const rows=recording.airRadar.get(o.id);
  const event=rows?.[upper(rows,now)-1];
  if(!event||event[1]<(sortieRow(o)?.[1]??-Infinity))return;
  if(event[5].startsWith('Guidance · '))return 'Guidance';
  if(event[5].startsWith('Search · '))return 'Search';
}
function groundRadarAt(o,s){
  if(knownView()||!isOn('groundTx')||!s||isDead(s)||inactive(s))return;
  // The exterior sites use a continuous area watch, without component telemetry.
  if(o.side==='enemy'&&o.layer==='defence'&&s[6]==='Operating'&&
     (s[8]==='Early warning'||s[8]==='Area air defence'))return 'Search';
  if(o.parts){
    let search;
    for(const id of o.parts){
      if(!recording.groundRadar.has(id))continue;
      const part=log.objects.get(id);
      const mode=groundRadarAt(part,sample(part));
      if(mode==='Track')return mode;
      if(mode)search=mode;
    }
    return search;
  }
  if(['Disabled','Site inactive','Overrun','Redeploying'].includes(s[6]))return;
  const rows=recording.groundRadar.get(o.id);
  const event=rows?.[upper(rows,now)-1];
  if(event?.[5].startsWith('Track · '))return 'Track';
  if(event?.[5].startsWith('Search · '))return 'Search';
}
function radarBadge(c,x,y,mode){
  const guiding=mode==='Guidance'||mode==='Track';
  c.save();c.translate(x-12,y-11);
  c.fillStyle='#171a1ef2';c.beginPath();c.arc(0,0,7.5,0,Math.PI*2);c.fill();
  c.strokeStyle=c.fillStyle=guiding?'#ffd17d':'#8ce7d4';
  c.lineWidth=1.5;c.lineCap='round';
  c.beginPath();c.arc(0,3.5,1.2,0,Math.PI*2);c.fill();
  for(let r=3.5;r<=(guiding?9:6.25);r+=2.75){
    c.beginPath();c.arc(0,3.5,r,-Math.PI*.74,-Math.PI*.26);c.stroke();
  }
  c.restore();
}
function burstAt(o){
  if(knownView()||!isOn('log/countermeasures'))return null;
  const rows=log.bursts.get(o.id);
  if(!rows)return null;
  const e=rows[upper(rows,now)-1];
  return e&&now-e[1]<6500?e:null;
}
function icon(c,o,s,x,y,angle,chosen){
  const k=o.layer, col=color(o), dead=isDead(s);
  c.save();c.translate(x,y);
  if(chosen){
    c.strokeStyle='#fff';c.lineWidth=1.5;
    c.beginPath();c.arc(0,0,14,0,Math.PI*2);c.stroke();
  }
  if(!dead&&(s[6]==='Damaged'||s[6]==='Disabled'||o.members?.some(id=>sample(log.objects.get(id))?.[6]==='Damaged'))){
    c.strokeStyle=gold;c.lineWidth=1.6;c.beginPath();c.arc(0,0,10,-2.8,-.3);c.stroke();
  }
  c.fillStyle='#202123';c.strokeStyle=col;c.lineWidth=1.5;c.lineJoin='round';
  c.beginPath();
  if(dead){
    if(!chosen)c.globalAlpha*=.19+.81*Math.exp(-Math.max(0,now-s[1])/180000);
    c.strokeStyle=chosen?'#fff':'#f59087';c.lineWidth=2;
    c.moveTo(-4,-4);c.lineTo(4,4);c.moveTo(4,-4);c.lineTo(-4,4);
  }else if(o.plot&&s.reportedCourse===null){
    c.arc(0,0,4,0,2*Math.PI);c.fill();
  }else if(['localAir','air','fleet','missiles'].includes(k)){
    c.rotate(angle);
    c.fillStyle=col;c.strokeStyle='#141517';c.lineWidth=.8;
    const plane=k==='missiles'?[7,0,-6,2,-3,0,-6,-2]:[10,0,3,2,-2,8,-4,8,-2,2,-6,2,-8,4,-8,-4,-6,-2,-2,-2,-4,-8,-2,-8,3,-2];
    for(let j=0;j<plane.length;j+=2)c.lineTo(plane[j],plane[j+1]);
    c.closePath();c.fill();
  }else if(k==='fields'){
    c.lineWidth=2;c.arc(0,0,8,0,2*Math.PI);c.fill();c.moveTo(-4,4);c.lineTo(4,-4);c.moveTo(-2,5);c.lineTo(5,-2);
  }else if(k==='command'){
    c.moveTo(-4,6);c.lineTo(-4,-6);c.lineTo(6,-6);c.lineTo(6,1);c.lineTo(-4,1);c.fill();
  }else if(k==='equipment'){
    if(o.role==='search'||o.role==='guidance'){
      c.arc(0,0,6,0,2*Math.PI);c.fill();c.moveTo(0,0);c.lineTo(5,-5);
      if(o.role==='guidance'){c.moveTo(-3,0);c.lineTo(3,0);c.moveTo(0,-3);c.lineTo(0,3)}
    }else if(['launcher','telar','gun'].includes(o.role)){
      c.moveTo(0,-6);c.lineTo(-5,4);c.lineTo(5,4);c.closePath();c.fill();
    }else{c.rect(-4,-4,8,8);c.fill()}
  }else if(k==='defence'){
    c.moveTo(0,-5);c.lineTo(-4,3);c.lineTo(4,3);c.closePath();c.fill();
  }else if(k==='formations'||k==='regiments'||k==='army'){
    const l=k==='formations'?8:5;
    c.rect(-l,1-l,l*2,l*2-2);c.fill();
    c.moveTo(-l,1-l);c.lineTo(l,l-1);c.moveTo(-l,l-1);c.lineTo(l,1-l);
  }else if(k==='depots'){
    c.rotate(Math.PI/4);c.rect(-3,-3,6,6);c.fill();
  }else{
    const r=k==='civil'?1.8:k==='vehicles'?4:2.8;
    c.rect(-r,-r,2*r,2*r);c.fillStyle=col;c.strokeStyle='#1a1b1d';c.lineWidth=.7;c.fill();
  }
  c.stroke();c.restore();
}
// Reconstruct only the orders available at the cursor. A tail may fly several sorties.
function navigationAt(o){
  if(!o||knownView()||!airAsset(o))return;
  let id=o.id;
  if(!recording.navigation.has(id)&&o.layer==='air'){
    const members=(o.members||[]).map(key=>log.objects.get(key)).filter(Boolean);
    const first=members.find(m=>airborne(m,sample(m)));
    id=first?.id||id+'/member/1';
  }
  const rows=recording.navigation.get(id);
  if(!rows)return;
  const index=upper(rows,now)-1,row=rows[index];
  if(!row||row.first<0)return;
  const filed=rows[row.first];
  return {rows,index,row,filed,id};
}
function navigationCard(box,o){
  const nav=navigationAt(o);
  if(!nav)return;
  const {row,filed,rows,index,id}=nav;
  const flying=airborne(log.objects.get(id),sample(log.objects.get(id)));
  el('h4',box,(flying?'Navigation':'Last orders')+' · '+clock(row[1]));
  el('div',box,row[3],'detail mint');
  const pt=row[5][0];
  if(flying&&row!==filed)el('small',box,'Next · '+coord(...pt.slice(0,2))+' · '+Math.round(pt[2])+(log.scene||o.layer==='localAir'?' m ENU':' m AGL'));
  if(row[4]&&row[4]!==id)button(box,'Lead ↗ '+name(row[4]),()=>inspect(row[4]));
  if(id!==o.id)button(box,'Inspect ↗ '+name(id),()=>inspect(id));
  const controls=el('div',box,null,'group');
  for(const k of ['filedAir','intentAir','nextAir','pastAir','briefAir','pilotAir']){
    const control=button(controls,caption(k),()=>{if(isOn(k))disabled.add(k);else disabled.delete(k);filterPanel();refresh()},isOn(k)?'active':'');
    control.dataset.nav=k;control.setAttribute('aria-pressed',String(isOn(k)));
  }
  const jump=i=>{pause();seek(rows[i][1],true)};
  const start=rows[row.first+1];
  if(start&&start.first===row.first&&start[1]<=log.end)button(box,'Departure',()=>jump(row.first+1));
  let i=index;
  while(i>row.first&&rows[i-1][3]===row[3]&&rows[i-1][4]===row[4])--i;
  if(i>row.first+1)button(box,'‹ Previous order',()=>jump(i-1));
  let j=index+1;
  while(j<rows.length&&rows[j][3]===row[3]&&rows[j][4]===row[4])++j;
  if(rows[j]&&rows[j].first===row.first&&rows[j][1]<=log.end)button(box,'Next order ›',()=>jump(j));
  const history=el('details',box,null,'navHistory');
  el('summary',history,'Order history · through cursor');
  for(let k=index;k>=row.first;k--){
    const r=rows[k],prev=rows[k-1];
    if(k>row.first&&prev[3]===r[3]&&prev[4]===r[4])continue;
    const lead=prev&&prev[4]!==r[4]&&r[4]&&k>row.first?' · lead '+name(r[4]):'';
    button(history,clock(r[1],false,true)+'  '+r[3]+lead,()=>jump(k));
  }
}
function navigationMap(c,X,Y){
  if(knownView())return;
  const owner=log.objects.get(selected),nav=navigationAt(owner);
  if(!nav||!visible(owner))return;
  const {id,row,filed}=nav,o=log.objects.get(id),s=sample(o);
  if(!airborne(o,s)&&!(row===filed&&id.startsWith('raid/')))return;
  c.save();
  const draw=(points,color,dashes,width)=>{
    c.setLineDash(dashes);c.strokeStyle=color;c.lineWidth=width;c.beginPath();
    for(const [x,y] of points)c.lineTo(X(x),Y(y));
    c.stroke();
  };
  if(isOn('filedAir'))draw(filed[5],'#e5d6fcbb',[7,5],3.4);
  // During pilot manoeuvres only the first point is active. The stored
  // assignment and recovery field behind it are not fresh controller orders.
  const tactical=/^(Investigate|Reacquire|Offset|Stand off|Separate|Screen|Cover wingman|Support shot|Defensive break)($| · )/.test(row[3]);
  if(isOn('intentAir')&&row!==filed)draw([s.slice(3,6),...(tactical?row[5].slice(0,1):row[5])],'#85e6efdd',[],1.35);
  if(isOn('nextAir')&&row!==filed){
    const [x,y]=row[5][0];
    c.setLineDash([]);c.strokeStyle='#a5f7fb';c.lineWidth=1.6;
    c.strokeRect(X(x)-4,Y(y)-4,8,8);
  }
  if(isOn('pastAir')&&s?.[3]!=null){
    const track=o.motion||o.states;
    const path=track.slice(upper(track,filed[1]-1),upper(track,now)).filter(a=>a[3]!=null).map(a=>a.slice(3,6));
    path.push(s.slice(3,6));draw(path,'#ffd687',[2,3],2);
  }
  // Only dated contact records. A bearing without a position cannot become a fix.
  const ring=(p,radius,color)=>{
    c.setLineDash([3,5]);c.lineWidth=1;c.strokeStyle=color;c.beginPath();
    c.arc(X(p[3]),Y(p[4]),Math.max(5,radius*z),0,2*Math.PI);c.stroke();
  };
  if(isOn('briefAir')){
    for(const plot of recording.plots.values()){
      if(plot.viewer!==o.side||!['staff','desk'].includes(plot.scope))continue;
      const p=plot.states[upper(plot.states,filed[1])-1];
      if(!p||away(p)||p[3]==null)continue;
      const match=p[8].match(/Assessed radius ([0-9.]+)/);
      if(match||o.side==='own'&&plot.layer==='air'&&p[6]!=='Raid report'&&filed[1]-p[1]<=120000)ring(p,match?Number(match[1]):p[11][14],'#d4a7ff99');
    }
  }
  if(isOn('pilotAir')&&s?.[3]!=null)for(const plot of recording.byObserver.get(id)||[]){
    const p=plot.states[upper(plot.states,now)-1];
    if(!p||away(p)||p[3]==null||p[1]<filed[1]||p[11][4]===id)continue;
    ring(p,p[11][14],'#ffb379');
    draw([s.slice(3,5),p.slice(3,5)],'#ffb37999',[2,5],1);
  }
  c.restore();
}
function drawMap(){
  if(!log)return;
  const [c,w,h]=canvas('map');
  if(w<1||h<1)return;
  const tracked=sample(log.objects.get(selected));
  const eye=sample(log.objects.get(perspective));
  if(followEye&&eye?.[3]!=null&&!inactive(eye)){cx=eye[3];cy=eye[4]}
  $('trackEye').classList.toggle('active',followEye);
  $('trackEye').textContent=followEye?'Following':'Follow';
  if(follow&&tracked?.[3]!=null&&!inactive(tracked)&&visible(log.objects.get(selected))){cx=tracked[3];cy=tracked[4]}
  const X=x=>w/2+(x-cx)*z,Y=y=>h/2-(y-cy)*z;
  baseMap(c,w,h,X,Y);
  navigationMap(c,X,Y);
  $('early').hidden=now>=log.m[6]||knownView();
  const zoom=z/fitZoom, dense=zoom>4||!isOn('group'), exact=exactGround();
  let vehicleCount=0;
  $('groundStack').hidden=true;
  // The post and battery can each expose a tactical copy of a roster tail.
  // Keep their sensor/event IDs, but draw only one marker in objective truth.
  const roster=new Set();
  if(!knownView()&&isOn('localAir')&&isOn('fleet')){
    for(const tail of log.objects.values()){
      if(tail.layer!=='fleet'||!visible(tail))continue;
      const state=sample(tail);
      const name=state?.[10]&&state[8].match(/^([^/\n]+-\d+)\/\d+/);
      if(name)roster.add(name[1]);
    }
  }
  const occupied=[],tags=[],placements=new Map(), units=[], parked=new Map(), freightGroups=new Map();
  hits=[];
  drawRanges(c,X,Y);
  drawWeaponPaths(c,X,Y,tag);
  drawSensors(c,X,Y,w,h);
  function tag(x,y,label,col,priority=0){tags.push({x,y,label,col,priority})}
  // A recent instruction, never a hidden target or a future report.
  if(!knownView()&&isOn('log/sorties')&&tracked?.[3]!=null&&!inactive(tracked)&&visible(log.objects.get(selected))){
    const orders=recording.vectorOrders?.get(selected);
    const e=orders?.[upper(orders,now)-1];
    if(e&&now-e[1]<30000){
      const x=X(e[7]),y=Y(e[8]),col=e[4]==='Projected intercept'?'#8de3d7':'#dfc998';
      c.save();c.strokeStyle=col;c.lineWidth=1.3;c.setLineDash([5,5]);
      c.beginPath();c.moveTo(X(tracked[3]),Y(tracked[4]));c.lineTo(x,y);c.stroke();
      c.setLineDash([]);c.beginPath();c.arc(x,y,6,0,2*Math.PI);c.stroke();c.restore();
      if(isOn('names'))tag(x+9,y-9,e[4]+' · '+Math.floor((now-e[1])/1000)+' s ago',col,35);
    }
  }
  if(!log.scene&&geo&&isOn('towns')){
    for(const [x,y,label,pop] of geo.towns)if(pop>35000||zoom>2.5){
      tag(X(x)+6,Y(y)-6,label,'#94adb8',pop>90000?2:1);
      c.fillStyle='#92a8b1';c.fillRect(X(x)-1,Y(y)-1,3,3);
    }
  }
  // Expand real tracks at tactical scale or when a flight has separated.
  // Never expand an observer plot into the objective roster.
  const splitFlights=new Set();
  if(!knownView())for(const flight of log.objects.values()){
    if(!flight.members)continue;
    const pos=sample(flight);
    if(!pos?.leadId)continue;
    if(dense||flight.members.some(id=>{
      const member=log.objects.get(id), at=sample(member);
      return airborne(member,at)&&Math.hypot(at[3]-pos[3],at[4]-pos[4])*z>20;
    }))splitFlights.add(flight.id);
  }
  for(const o of log.objects.values()){
    if(!exact&&o.id.startsWith('gv/')&&isOn('group')&&zoom<12&&o.id!==selected&&o.id!==pinned&&
       o.parent!==selected&&log.objects.get(o.parent)?.parent!==selected)continue;
    if(!visible(o)||o.id==='stores')continue;
    if(o.layer==='localAir'&&o.side==='own'&&o.id!==selected&&o.id!==pinned&&
       roster.has(o.name.split('/')[0]))continue;
    const formation=log.objects.get(selected);
    const engagedMember=o.slot&&!knownView()&&recording.byWeapon.get(o.id)?.some(p=>
      p.family==='AAM'&&p.start<=now&&p.stop+25000>=now&&pathVisible(p)&&[p.target,p.source].includes(selected));
    const expandedFlight=o.slot&&(splitFlights.has(o.parent)||engagedMember||o.parent===selected||formation?.parent===o.parent&&formation.slot);
    const last=o.slot&&o.states.at(-1);
    if(o.slot&&!expandedFlight&&o.id!==pinned&&(!last||!isDead(last)||last[1]>now))continue;
    const s=sample(o);
    if(s?.[3]==null||inactive(s)||isDead(s)&&!isOn('lost'))continue;
    if(s[6]==='Raid report'&&now-s[1]>H&&o.id!==selected)continue;
    const chosen=o.id===selected;
    if(o.slot&&o.shared&&!chosen&&!isDead(s))continue;
    if(o.members&&(splitFlights.has(o.id)||isDead(s)&&!chosen))continue;
    if(o.members&&!o.members.some(id=>log.objects.get(id)?.shared)&&
       (chosen||formation?.slot&&formation.parent===o.id))continue;
    const part=o.layer==='equipment';
    const expanded=part&&(selected===o.parent||log.objects.get(selected)?.parent===o.parent||perspective===o.parent);
    const fixed=exact&&onGround(o);
    if(part&&!chosen&&!expanded&&(!dense||o.role==='section')&&o.id!==pinned&&(!fixed||o.role==='section'))continue;
    let x=X(s[3]),y=Y(s[4]);
    if(x< -110||y< -110||x>w+110||y>h+110)continue;
    const k=o.layer;
    if(fixed&&k==='vehicles'&&x>=0&&y>=0&&x<w&&y<h)vehicleCount++;
    if(fixed&&!chosen&&o.id!==pinned&&zoom<45&&
       (k==='vehicles'||k==='equipment'||k==='freight'||k==='regiments'&&zoom<4)){
      // At theatre scale the marker shrinks. Its centre never moves.
      const member=o.id.startsWith('gv/')&&selected&&(o.parent===selected||log.objects.get(o.parent)?.parent===selected);
      const size=k==='regiments'?5:k==='freight'?3:zoom<6?2:member?4:3;
      c.fillStyle=isDead(s)?'#a78980':member&&zoom>=6?(o.side==='enemy'?'#ffb196':'#adfff0'):color(o);
      c.fillRect(x-size/2,y-size/2,size,size);
      hits.push({x,y,o,s});
      continue;
    }
    const atBase=k==='fleet'&&['Ready','Servicing','Lost','Recovery','Ferry'].includes(s[6])&&s[9]&&sample(log.objects.get(s[9]))?.[3]===s[3]&&sample(log.objects.get(s[9]))?.[4]===s[4];
    if(atBase&&!isDead(s))parked.set(s[9],1+(parked.get(s[9])||0));
    if(!fixed&&o.id!==perspective&&!chosen&&!dense&&(atBase&&isOn('fields')&&log.objects.has(s[9])||k==='regiments'&&isOn('formations')&&!knownView()))continue;
    if(!fixed&&o.id!==perspective&&!chosen&&k==='freight'&&!views.has('logistics')&&!dense&&s[6]==='Loading')continue;
    const cell=Math.round(x/10)+'/'+Math.round(y/10), n=placements.get(cell)||0;
    if(!chosen&&o.plot&&k==='freight'&&!dense){
      if(freightGroups.has(cell)){freightGroups.get(cell).count++;continue}
      freightGroups.set(cell,{count:1});
    }
    placements.set(cell,n+1);
    if(!fixed&&part){
      const pos=arrangeEquipment(o,s,x,y,c);
      if(pos)[x,y]=pos;
    }else if(!exact&&!chosen&&!o.slot&&(dense&&(n||atBase)||o.plot&&n)){
      const a=n*2.4,r=Math.sqrt(n+1)*13;
      x+=r*Math.cos(a);y+=r*Math.sin(a);
      c.strokeStyle='#91abba47';c.lineWidth=1;c.beginPath();c.moveTo(X(s[3]),Y(s[4]));c.lineTo(x,y);c.stroke();
    }
    const priority=chosen?20:expandedFlight?17:o.id===perspective||o.id===pinned?18:expanded?15:['air','missiles','localAir'].includes(k)?9:k==='fields'?8:k==='formations'?7:k==='fleet'&&!isDead(s)&&!atBase?10:k==='fleet'?6:k==='civil'?0:3;
    units.push({o,s,x,y,priority,chosen,engagedMember,cluster:k==='freight'&&!chosen?freightGroups.get(cell):null});
  }
  if(exact){
    const count=vehicleCount.toLocaleString()+' vehicles in view';
    if($('groundCount').textContent!==count)$('groundCount').textContent=count;
  }
  units.sort((a,b)=>a.priority-b.priority);
  for(const {o,s,x,y,priority,chosen,engagedMember,cluster} of units){
    const k=o.layer,i=upper(o.states,now), prev=o.states[i-2], next=o.states[i];
    const from=prev&&!away(prev)&&prev[3]!=null?prev:s,to=!knownView()&&next&&next[1]<=log.end&&!isDead(s)?next:s;
    const angle=o.plot&&Number.isFinite(s.reportedCourse)?(s.reportedCourse-90)*Math.PI/180:
      s.yaw??Math.atan2(from[4]-to[4],to[3]-from[3]);
    const focusHull=exact&&selected?.startsWith('gv/')&&o.id.startsWith('gv/')&&!chosen;
    if(!focusHull&&isOn('trails')&&!(chosen&&navigationAt(o))&&k!=='freight'&&!(k==='missiles'&&o.path&&!knownView())&&(chosen||s[10]&&!isDead(s))){
      const air=airAsset(o);
      const age=log.scene?35000:air?(chosen?300000:90000):chosen?12*H:H;
      let band=-1;
      c.save();
      c.strokeStyle=color(o)+(chosen?'dc':'7f');c.lineWidth=chosen?2:1.2;c.beginPath();
      const track=s.leadId?log.objects.get(s.leadId):o;
      const trail=track.motion&&!knownView()&&airborne(o,s)?track.motion:o.states;
      const stop=trail===o.states?i:upper(trail,now);
      for(let j=Math.max(0,stop-800);j<stop;j++){
        const p=trail[j];
        if(trail!==o.states&&j&&p[1]-trail[j-1][1]>11000)c.moveTo(X(p[3]),Y(p[4]));
        if(away(p)||p[3]==null){c.beginPath();continue}
        if(p[1]<now-age)continue;
        c.lineTo(X(p[3]),Y(p[4]));
        const bucket=Math.floor(8*Math.max(0,now-p[1])/age);
        if(air&&bucket!==band){
          c.stroke();c.beginPath();c.moveTo(X(p[3]),Y(p[4]));
          band=bucket;c.globalAlpha=.85*(1-band/9)**2;
        }
      }
      c.lineTo(X(s[3]),Y(s[4]));c.stroke();c.restore();
    }
    if(chosen&&k==='freight'){
      const r=log.routes.get(s[8].match(/Route (\S+)/)?.[1]);
      const path=r?.[upper(r,now)-1]?.[3];
      if(path){c.beginPath();for(let j=0;j<path.length;j+=2)c.lineTo(X(path[j]),Y(path[j+1]));c.strokeStyle=gold;c.lineWidth=2;c.stroke()}
    }
    if(o.id===pinned){
      c.save();c.strokeStyle=gold;c.setLineDash([3,3]);c.strokeRect(x-11,y-11,22,22);c.restore();
    }
    plotRing(c,o,s,x,y,chosen);
    const old=o.plot&&(s[6]==='Prior'||now-s[11][9]>(s[11][17]==='local'?30000:14*H));
    if(old&&!chosen)c.globalAlpha=.55;
    icon(c,o,s,x,y,angle,chosen);
    if((k==='formations'||k==='regiments')&&groundLeg(o,s,next)){
      const start=o.states[i-1],dx=next[3]-start[3],dy=start[4]-next[4];
      if(dx||dy){
        c.save();c.translate(x,y);c.rotate(Math.atan2(dy,dx));
        c.strokeStyle=color(o);c.lineWidth=chosen?2.5:1.6;
        c.beginPath();c.moveTo(11,0);c.lineTo(23,0);c.moveTo(18,-4);c.lineTo(23,0);c.lineTo(18,4);
        c.stroke();c.restore();
      }
    }
    const expandedSite=o.parts&&isOn('equipment')&&(dense||chosen||log.objects.get(selected)?.parent===o.id);
    const radar=k==='equipment'||k==='defence'||o.parts?(!expandedSite&&groundRadarAt(o,s)):radarModeAt(o,s);
    if(radar)radarBadge(c,x,y,radar);
    const burst=!isDead(s)&&airAsset(o)&&burstAt(o);
    if(burst){
      c.save();c.translate(x+12,y-11);
      c.globalAlpha=1-((now-burst[1])/6500)**2;
      c.fillStyle='#202123';c.beginPath();c.arc(0,0,6,0,Math.PI*2);c.fill();
      c.strokeStyle=/flare/i.test(burst[4])?'#ffbc58':'#9de7ff';
      c.lineWidth=1.5;c.beginPath();
      for(let ray=0;ray<5;ray++){c.moveTo(0,-1);c.lineTo(0,-5);c.rotate(Math.PI*2/5)}
      c.stroke();c.restore();
    }
    c.globalAlpha=1;
    hits.push({x,y,o,s,cluster});
    if(cluster?.count>1)tag(x+7,y-4,'×'+cluster.count,gold,11);
    if(isOn('names')&&(chosen||o.slot&&!isDead(s)||o.id===perspective||o.id===pinned||k==='equipment'||dense&&(!o.id.startsWith('gv/')||zoom>90)||k==='fleet'&&!isDead(s)&&!['Ready','Recovery','Servicing','Refuel','Repair','Rearm'].includes(s[6])||k==='fields'||k==='localAir'||k==='defence'&&o.side==='enemy'&&!o.plot||k==='air'&&zoom>1.3||k==='formations'||log.scene)){
      let label=o.slot&&!splitFlights.has(o.parent)&&!engagedMember&&!chosen&&!isDead(s)?'#'+o.slot:o.name;
      if(k==='fleet'&&!isDead(s)&&!['Ready','Servicing'].includes(s[6]))
        label+=' · '+s[6]+(/Assigned leg|Strategic estimate/.test(s[8])||!s[10]&&s[6]==='Intercept'?' (abstract)':'');
      if(airAsset(o)&&!knownView()&&s[5]>0&&!isDead(s)&&(chosen||engagedMember||zoom>8)){
        const trend=altitudeLeg(o,s);
        label+=' · '+Math.round(s[5])+' m'+(trend&&trend!=='Level'?' '+trend[0]:'');
      }
      if(o.members)label+=' · '+o.members.filter(id=>{const a=sample(log.objects.get(id));return a&&!isDead(a)}).length;
      if(k==='equipment'&&!chosen)label=({section:'§',support:'Truck ',tow:'Tow ',workshop:'Shop ',spares:'Parts ',fuel:'Fuel ',liaison:'Liaison ',height:'Height',launcher:'L',telar:'TELAR ',gun:'Gun ',reload:'T',guidance:'Track',search:o.name.split(' ')[0],power:'Power',command:'CP'}[o.role]||'')+
        (['section','power','support','launcher','telar','gun','reload'].includes(o.role)?o.number:'');
      if(k==='fields')label=label.replace(/The capital.s/i,'Capital').replace(/ (air base|airfield|heliport|airstrip|strip|airport|grass|helicopter|reserve|dispersal).*/i,'')+(parked.has(o.id)?'  '+parked.get(o.id):'');
      if(!dense&&!chosen&&k==='formations')label=label.replace('Armored Division','AD').replace('Regiment','Rgt');
      if(k==='formations'&&!knownView()&&(chosen||views.has('ground')&&dense))label+=' · '+s[6];
      tag(x+12,y-1,label,chosen?'#fff':color(o),priority+1);
    }
  }
  drawAircraftActivity(c,X,Y,tag);
  // Keep the measured span identifiable over dense formation markers.
  if(!$('frontStudy').hidden&&$('showControl').checked&&groundOverview()){
    const row=log.comparison[upper(log.comparison,now)-1];
    if(row&&Math.abs(row[3])>=1){
      const p=log.front[upper(log.front,now)-1]?.[2],q=row[2],i=row[4]*2;
      if(p&&p.length===q.length&&Number.isFinite(p[i+1])){
        const x=X(p[i]),y=Y(p[i+1]),u=X(q[i]),v=Y(q[i+1]);
        c.save();c.beginPath();c.moveTo(x,y);c.lineTo(u,v);
        c.strokeStyle='#10141c';c.lineWidth=4;c.stroke();
        c.strokeStyle=gold;c.lineWidth=2;c.stroke();
        for(const [a,b,colour] of [[x,y,red],[u,v,blue]]){
          c.beginPath();c.arc(a,b,5,0,2*Math.PI);c.fillStyle=colour;c.fill();
          c.strokeStyle='#10141c';c.lineWidth=2;c.stroke();
        }
        c.restore();
        if(Math.hypot(x-u,y-v)>45){
          tag(x+10,y,'Campaign',red,42);
          tag(u+10,v,'Control',blue,42);
        }
      }
    }
  }
  // The link represents a recorded loss at this instant, never a live track.
  if(exact&&focusEvent?.groundKill&&focusEvent[1]===now&&isOn('lost')&&supportVisible(focusEvent)){
    const shooter=log.objects.get(focusEvent[6]);
    const at=sample(shooter,now);
    if(at?.[3]!=null){
      const sx=X(at[3]),sy=Y(at[4]),tx=X(focusEvent[7]),ty=Y(focusEvent[8]);
      c.save();c.strokeStyle=gold;c.lineWidth=2;c.setLineDash([6,4]);
      c.beginPath();c.moveTo(sx,sy);c.lineTo(tx,ty);c.stroke();c.setLineDash([]);
      c.beginPath();c.arc(sx,sy,9,0,2*Math.PI);c.stroke();c.restore();
      tag(sx+12,sy-13,'Fired · '+shooter.name,gold,40);
      tag(tx+12,ty+18,'Destroyed',red,40);
    }
  }
  drawContactLosses(c,X,Y);
  drawSignals(c,X,Y,tag);
  if(isOn('activity')){
    const limit=log.scene?5000:Math.min(1200000,Math.max(1000,span/20));
    for(let i=upper(matches,now)-1;i>=0&&matches[i][1]>=now-limit;i--){
      const e=matches[i];if(e[7]===null||!['kills','missiles','damage','weapons'].includes(e[2]))continue;
      c.beginPath();c.arc(X(e[7]),Y(e[8]),10+6*(now-e[1])/limit,0,2*Math.PI);
      c.strokeStyle=eventColor(e[2])+'99';c.lineWidth=1.2;c.stroke();
    }
  }
  if(focusEvent?.[7]!=null&&relevant(focusEvent)&&focusEvent[1]===now&&isOn('activity')){
    c.strokeStyle='#fff';c.lineWidth=1;c.strokeRect(X(focusEvent[7])-16,Y(focusEvent[8])-16,32,32);
  }
  c.font='12px "Segoe UI",sans-serif';c.textBaseline='middle';
  drawSensorBadges(c,w,h,occupied);
  for(const {x,y,label,col,priority} of tags.sort((a,b)=>b.priority-a.priority)){
    if(x>w||y<3||x<0||y>h)continue;
    const len=c.measureText(label).width+7;
    const left=x+len>w?x-len-22:x;
    if(occupied.some(a=>Math.abs(y-a[1])<16&&a[0]<left+len&&a[2]>left))continue;
    occupied.push([left,y,left+len]);
    c.strokeStyle='#191a1ced';c.lineWidth=3;c.strokeText(label,left,y);
    c.fillStyle=col;c.fillText(label,left,y);
  }
}


const map=$('map'), timeline=$('time');
let drag=null, scrub=false;
map.onwheel=e=>{e.preventDefault();if(log)scaleAt(e.offsetX,e.offsetY,Math.exp(-clamp(e.deltaY,-200,200)*.0025))};
$('plus').onclick=()=>scaleAt(map.clientWidth/2,map.clientHeight/2,1.6);
$('minus').onclick=()=>scaleAt(map.clientWidth/2,map.clientHeight/2,1/1.6);
$('fit').onclick=fitMap;
// A native picker lets the user reach coincident serials without
// displacing them or changing the camera. It lives only for this frame.
function inspectAt(hit,x,y){
  const stack=exactGround()?hits.filter(h=>h.o&&
    (h===hit||Math.hypot(x-h.x,y-h.y)<=6)):[];
  inspect(hit.o.id,null,false);
  if(stack.length<2)return;
  const select=$('groundStack');
  stack.sort((a,b)=>Math.hypot(x-a.x,y-a.y)-Math.hypot(x-b.x,y-b.y));
  select.replaceChildren(new Option(stack.length+' units here · Choose unit',''));
  for(const h of stack)select.add(new Option(caption(h.o.side)+' · '+h.o.name+' · '+h.s[6],h.o.id));
  select.hidden=false;
}
$('groundStack').onchange=()=>{
  const id=$('groundStack').value;
  if(exactGround()&&id&&log.objects.has(id))inspect(id,null,false);
};
function near(x,y){
  const badge=nearRadarBadge(x,y);if(badge)return badge;
  let closest=13, pick;
  for(const h of hits){
    const d=Math.hypot(x-h.x,y-h.y);
    if(d<=closest){pick=h;closest=d}
  }
  return pick||nearWeapon(x,y)||nearSensor(x,y);
}
map.onpointerdown=e=>{
  map.setPointerCapture(e.pointerId);
  drag={x:e.offsetX,y:e.offsetY,cx,cy};$('filters').hidden=true;$('tip').hidden=true;
};
map.onpointermove=e=>{
  if(!log)return;
  const x=e.offsetX,y=e.offsetY;
  if(drag){
    if(Math.hypot(x-drag.x,y-drag.y)>3)drag.moved=true;
    if(drag.moved){follow=false;followEye=false;cx=drag.cx-(x-drag.x)/z;cy=drag.cy+(y-drag.y)/z;drawMap()}
    return;
  }
  $('pointer').textContent=coord(cx+(x-map.clientWidth/2)/z,cy-(y-map.clientHeight/2)/z);
  const hit=near(x,y),tip=$('tip');
  tip.hidden=!hit;
  map.style.cursor=hit?'pointer':'grab';
  if(!hit)return;
  tip.textContent=hit.description||(hit.signal?hit.signal[4]+'\n'+signalText(hit.signal):hit.o.name+'\n'+caption(hit.o.layer)+'  ·  '+hit.s[6]+(hit.s[5]?'  ·  '+Math.round(hit.s[5])+' m':''));
  if(exactGround()&&hit.o){
    const count=hits.filter(h=>h.o&&Math.hypot(x-h.x,y-h.y)<=6).length;
    if(count>1)tip.textContent+='\n'+count+' units here · click to choose';
    if(hit.o.layer==='equipment'&&!hit.o.positioned)tip.textContent+='\nRecorded site location';
  }
  if(hit.cluster?.count>1)tip.textContent+='\n'+hit.cluster.count+' transport reports here · zoom in to separate';
  tip.style.left=clamp(x+14,5,map.clientWidth-tip.offsetWidth-4)+'px';
  tip.style.top=clamp(y+14,5,map.clientHeight-tip.offsetHeight-4)+'px';
};
map.onpointerleave=()=>{$('tip').hidden=true;$('pointer').textContent=''};
map.onpointerup=e=>{
  const hit=near(e.offsetX,e.offsetY);
  if(drag&&!drag.moved&&hit){
    if(hit.p)inspectWeapon(hit.p);else if(hit.signal)showEvent(hit.signal);else inspectAt(hit,e.offsetX,e.offsetY);
  }
  drag=null;
};
map.onpointercancel=()=>drag=null;
function drawTime(){
  if(!log)return;
  const [c,w,h]=canvas('time'), end=left+span, bins=Math.max(1,Math.floor(w/4));
  const density=new Uint32Array(bins),loss=new Uint32Array(bins),damage=new Uint32Array(bins);
  let count=0,max=1;
  for(let i=upper(matches,left-1);i<matches.length&&matches[i][1]<=end;i++){
    const e=matches[i],j=clamp(Math.floor((e[1]-left)*bins/span),0,bins-1);
    max=Math.max(max,++density[j]);count++;
    if(e[2]==='kills')loss[j]++;
    if(e[2]==='damage')damage[j]++;
  }
  const cursor=(now-left)*w/span;
  c.fillStyle='#25272a';c.fillRect(0,7,w,h-28);
  c.fillStyle='#363d3e';c.fillRect(0,7,cursor,h-28);
  for(let i=0;i<bins;i++)if(density[i]){
    const tall=Math.max(2,Math.sqrt(density[i]/max)*(h-33));
    c.fillStyle='#85a3a6';c.fillRect(i*w/bins,h-21,3,-tall);
    if(damage[i]){c.fillStyle=gold;c.fillRect(i*w/bins,h-21,3,-Math.max(3,tall*(damage[i]+loss[i])/density[i]))}
    if(loss[i]){c.fillStyle=red;c.fillRect(i*w/bins,h-21,3,-Math.max(3,tall*loss[i]/density[i]))}
  }
  c.font='11px Consolas, monospace';c.textBaseline='bottom';
  const ticks=Math.max(2,Math.floor(w/120)), inc=[100,200,500,1000,2000,5000,10000,15000,30000,60000,120000,300000,600000,900000,1800000,H,2*H,3*H,6*H,12*H,D,2*D,5*D,10*D].find(n=>n>=span/(ticks+1))||Math.floor(span/ticks);
  for(let t=Math.ceil(left/inc)*inc;t<=end;t+=inc){
    const x=(t-left)*w/span;
    c.fillStyle='#c5c7c94d';c.fillRect(x,6,1,h-26);
    const label=t>=0&&inc>=D?'Day '+(1+Math.floor((t+log.m[4])/D)):clock(t,span>=H);
    c.fillStyle='#b3b6ba';c.fillText(label,clamp(x,0,w-c.measureText(label).width),h);
  }
  c.fillStyle='#f4fffa';c.fillRect(clamp(cursor-1,0,w-2),2,2,h-19);
  c.beginPath();c.moveTo(cursor-5,2);c.lineTo(cursor+5,2);c.lineTo(cursor,9);c.fill();
  $('readout').textContent=count.toLocaleString()+' matching events';
  $('clock').textContent=clock(now,false,log.scene);
}
function centreTime(){left=clamp(Math.round(now-span/2),log.start,Math.max(log.start,log.end-span))}
function seek(t,force=false){
  if(!log)return;
  $('tip').hidden=true;
  now=clamp(Math.round(t),log.start,log.end);
  if(now<left||now>left+span)centreTime();
  if(focusEvent&&focusEvent[1]!==now){
    focusEvent=null;passOrigin=null;
    if(!selected&&tab==='inspect'){setTab('events');return}
  }
  if(syncPicture()){refresh();return}
  details();eventList(force);drawTime();drawMap();
}
$('window').onchange=e=>{span=+e.target.value;centreTime();current=null;seek(now,true)};
function slide(dir){
  if(!log)return;
  pause();
  left=clamp(left+dir*span/2,log.start,Math.max(log.start,log.end-span));
  seek(now+dir*span/2);
}
$('back').onclick=()=>slide(-1);
$('ahead').onclick=()=>slide(1);
function scrubTo(e){
  if(!log)return;
  seek(left+clamp(e.offsetX/timeline.clientWidth,0,1)*span);
}
timeline.onwheel=e=>{
  if(!log)return;
  e.preventDefault();
  const menu=$('window'), next=clamp(menu.selectedIndex+(e.deltaY>0?-1:1),0,menu.length-1);
  if(menu.selectedIndex===next)return;
  pause();
  const f=clamp(e.offsetX/timeline.clientWidth,0,1);
  now=Math.round(left+span*f);menu.selectedIndex=next;span=+menu.value;
  left=clamp(Math.round(now-span*f),log.start,Math.max(log.start,log.end-span));
  current=null;seek(now,true);
};
timeline.onpointerdown=e=>{pause();scrub=true;timeline.setPointerCapture(e.pointerId);scrubTo(e)};
timeline.onpointermove=e=>{
  if(scrub)scrubTo(e);
  else if(log)timeline.title=clock(left+e.offsetX/timeline.clientWidth*span);
};
timeline.onpointerup=timeline.onpointercancel=()=>scrub=false;
function jump(dir){
  if(!log)return;
  pause();
  if(knownView()&&dir>0){
    const k=$('scope').value;
    const q=$('search').value.trim().toLowerCase();
    for(let i=upper(log.events,now);i<log.events.length;i++){
      const e=log.events[i];
      if(!isOn('log/'+e[2])||!relevant(e)||!isOn(log.objects.get(e[3])?.side))continue;
      if(tab==='events'&&(k!=='all'?k!==e[2]:e.quiet&&!log.obs&&!q))continue;
      if(tab==='inspect'&&selected&&!related(e,selected))continue;
      if(q&&![e[4],e[5]].join(' ').toLowerCase().includes(q))continue;
      seek(e[1]);return;
    }
    return;
  }
  if(!matches.length)return;
  const next=clamp((dir>0?upper(matches,now):upper(matches,now-1)-1),0,matches.length-1);
  seek(matches[next][1]);
}
$('prev').onclick=()=>jump(-1);
$('next').onclick=()=>jump(1);
let direction=1, playbackFrame=null, previousFrame=0;
function showPlayback(){
  for(const [id,dir,label] of [['reverse',-1,'Play in reverse'],['play',1,'Play forward']]){
    const control=$(id), current=direction===dir, active=current&&playbackFrame!==null;
    control.classList.toggle('current',current);
    control.classList.toggle('running',active);
    control.setAttribute('aria-label',active?'Pause':label);
    const shortcut=dir<0?' (R)':current?' (Space)':'';
    control.title=active?'Pause (Space)':label+shortcut;
  }
}
function pause(){
  if(playbackFrame!==null)cancelAnimationFrame(playbackFrame);
  playbackFrame=null;
  showPlayback();
}
function advance(t){
  if(t-previousFrame>=32){
    const step=Math.min(250,t-previousFrame)*Number($('speed').value);
    previousFrame=t;
    seek(now+direction*step);
    if(direction<0?now<=log.start:now>=log.end)return pause();
  }
  playbackFrame=requestAnimationFrame(advance);
}
function play(dir){
  if(!log||log.end<=log.start)return;
  if(playbackFrame!==null&&direction===dir)return pause();
  direction=dir;
  if(dir>0&&now>=log.end)seek(log.start);
  if(dir<0&&now<=log.start)seek(log.end);
  previousFrame=performance.now();
  if(playbackFrame===null)playbackFrame=requestAnimationFrame(advance);
  showPlayback();
}
$('reverse').onclick=()=>play(-1);
$('play').onclick=()=>play(1);
window.onkeydown=e=>{
  if(!log||$('viewCode').open||$('guide').open||$('chooseView').open||$('goTime').open||['INPUT','SELECT'].includes(e.target.tagName))return;
  if(e.key===' '&&e.target.tagName==='BUTTON')return;
  if(e.key===' '){e.preventDefault();if(!e.repeat)play(direction)}
  else if(e.key.toLowerCase()==='r'&&!e.ctrlKey&&!e.metaKey&&!e.altKey){if(!e.repeat)play(-1)}
  else if(e.key==='ArrowRight'||e.key==='ArrowLeft'){e.preventDefault();jump(e.key==='ArrowRight'?1:-1)}
  else if(e.key==='['||e.key===']'){pause();seek(now+(e.key==='['?-1:1)*Math.max(1,Math.round(span/1000)))}
  else if(e.key.toLowerCase()==='c'&&!e.ctrlKey&&!e.metaKey&&!e.altKey){if(!e.repeat)copyView()}
  else if(e.key.toLowerCase()==='f')fitMap();
  else if(e.key.toLowerCase()==='g')$('clock').click();
  else if(e.key==='Escape'){clearSelection();$('filters').hidden=true;setTab('events')}
};
new ResizeObserver(()=>{if(log){drawMap();drawTime()}}).observe(map);
let lastNotice;
function drawSignals(c,X,Y,tag){
  const hold=log.scene?8000:Math.min(600000,Math.max(6000,span/200)), visibleSignals=[];
  const focused=focusEvent?.[11]&&focusEvent[1]===now&&isOn('log/'+focusEvent[2])&&relevant(focusEvent);
  for(let i=upper(matches,now)-1;i>=0&&matches[i][1]>=now-Math.max(hold,60000);--i){
    const e=matches[i];
    if(e[11]&&now-e[1]<=Math.max(hold,e[11][3]))visibleSignals.push(e);
  }
  if(focused&&!visibleSignals.includes(focusEvent))visibleSignals.unshift(focusEvent);
  const box=$('flash');
  const notice=isOn('notices')&&(focused?focusEvent:visibleSignals.find(e=>e[2]==='intercepts'||e[2]==='jamming'||views.has('signals')));
  if(lastNotice!==notice){
    lastNotice=notice;box.replaceChildren();box.hidden=!notice;
    if(notice)button(box,caption(notice[2])+'  /  '+notice[4],()=>showEvent(notice));
  }
  if(!isOn('signals'))return;
  const seen=new Set();
  for(const e of focused?[focusEvent]:visibleSignals){
    const key=e[2]+e[11].slice(0,3).map(a=>a[0]).join('/');
    if(seen.has(key))continue;
    seen.add(key);
    const [from,to,listener]=e[11], col=eventColor(e[2]), highlight=e===focusEvent;
    // Leave room for the much fainter local sensor paths in the all-topics view.
    const background=!highlight&&!views.has('signals')&&sensorLines.length&&e[2]==='elint';
    c.save();
    if(background)c.globalAlpha=.22;
    function endpoint(p,colour){
      if(p[1]==null)return;
      const x=X(p[1]),y=Y(p[2]);
      c.beginPath();c.arc(x,y,6,0,2*Math.PI);c.fillStyle='#132531';c.fill();
      c.strokeStyle=colour;c.lineWidth=2;c.stroke();
      if(!background)hits.push({x,y,signal:e});
      if(isOn('names')&&(highlight||views.has('signals')))tag(x+9,y-10,p[0],colour,highlight?40:12);
    }
    function link(p,colour,dashed){
      if(from[1]==null||p[1]==null)return;
      const x=X(from[1]),y=Y(from[2]),u=X(p[1]),v=Y(p[2]);
      const d=Math.atan2(v-y,u-x);
      c.save();c.strokeStyle=colour;c.lineWidth=highlight?2.7:1.7;
      if(dashed)c.setLineDash([6,5]);
      c.beginPath();c.moveTo(x,y);c.lineTo(u,v);c.stroke();c.setLineDash([]);
      c.translate(u,v);c.rotate(d);c.beginPath();c.moveTo(-14,-4);c.lineTo(-7,0);c.lineTo(-14,4);c.stroke();c.restore();
    }
    link(to,e[2]==='jamming'?gold:blue,false);link(listener,col,true);
    endpoint(from,col);endpoint(to,e[2]==='jamming'?gold:blue);endpoint(listener,col);c.restore();
  }
}
/*VIEWCODE*/
/*AIRCRAFT*/
/*MISSILES*/
/*SENSORS*/
/*AWARENESS*/
if(library.length){
  // A local link can identify an existing chapter by its recording fingerprint.
  // Use the same validation as a pasted code. Never open paths from the URL.
  const fragment=location.hash.slice(1);
  const day=Number(fragment);
  const chapter=library[0][1].file&&Number.isInteger(day)&&day>=0&&day<library.length?day:0;
  if(fragment.startsWith('PCR1.')&&fragment.length<=65536){
    const i=fingerprints.indexOf(fragment.split('.',2)[1]);
    choose(i<0?0:i).then(()=>{if(recording&&$('intro').hidden)restoreInput(fragment)});
  }else choose(chapter);
  window.addEventListener('hashchange',()=>{
    const code=location.hash.slice(1);
    if(code.startsWith('PCR1.')&&code.length<=65536)restoreInput(code);
  });
}
