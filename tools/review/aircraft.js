// Static equipment references are separate from sensor evidence. A range is neither
// a contact nor proof that a particular crew could fire.
const catalog=geo.ranges;
const models={
  p14:['P-14 search radar','search'],prv11:['PRV-11 height finder','height'],ural_truck:['Ural truck','support'],
  p18:['P-18 search radar','search'],p15:['P-15 search radar','search'],
  s75_radar:['S-75 guidance radar','guidance'],s125_radar:['S-125 guidance radar','guidance'],
  kub_radar:['Kub acquisition & guidance radar','guidance'],
  s75_launcher:['S-75 launcher','launcher'],s125_launcher:['5P73 launcher','launcher'],
  kub_launcher:['Kub launcher','launcher'],strela1_9p31:['Strela-1 launcher','launcher'],
  osa_9a33:['Osa TELAR','telar'],pu12m:['PU-12M command post','command'],
  s75_transloader:['Transloader','reload'],s125_transloader:['Transloader','reload'],
  kub_transloader:['Transloader','reload'],tzm_9t217:['9T217 transloader','reload'],
  diesel_generator:['Generator','power'],son9_radar:['SON-9 fire control','guidance'],
  son30_radar:['SON-30 fire control','guidance'],s60_gun:['S-60 gun','gun'],
  ks30_gun:['KS-30 gun','gun'],zsu_23_4:['Shilka','gun']
};
const airAsset=o=>o&&!o.plot&&['localAir','fleet','air'].includes(o.layer);
const airborne=(o,s)=>airAsset(o)&&s?.[3]!=null&&!inactive(s)&&!isDead(s)&&!['Ready','Servicing','Parked'].includes(s[6]);
const km=v=>+(v/1000).toFixed(2)+' km';
const getRef=(table,k)=>Object.hasOwn(table,k)?table[k]:null;
let pinned='', rangeRings=[], rangeHeight='auto';
function indexAircraft(raw){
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
    if(!site||!model)continue;
    o.role=model[1];
    o.number=Number(o.id.split('/').pop());
    o.name=model[0]+(['launcher','telar','reload','gun','support','power'].includes(o.role)?' '+o.number:'');
    (site.parts??=[]).push(o.id);
  }
  for(const e of raw.events){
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
    if(e[2]==='radio'&&!/^(threat_call|report|request)\n/.test(e[5]))continue;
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
  return o?.layer==='equipment'?log.objects.get(o.parent):o;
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
    const title=['p18','p15','p19','p40'].includes(p.radar)?p.radar.toUpperCase().replace('P','P-')+' ':'';
    el('span',row,title+'Search '+km(p.search)+(p.height!=null?' at '+Math.round(p.height)+' m':''),'searchRange');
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
function crewEvidence(o){
  const observations=[];
  const ids=new Set([o.id]);
  if(!knownView()&&o.mirror)ids.add(o.mirror);
  const plots=knownView()?log.tracks:[...ids].flatMap(id=>recording.byObserver.get(id)||[]);
  for(const plot of plots){
    if(!ids.has(plot.observer))continue;
    const s=sample(plot);
    if(!s||away(s))continue;
    const a=s[11];
    if(a[5]==='army'||a[5]==='defence'||a[5]==='civil'||a[5]==='freight'||a[5]==='depots'||a[5]==='fields')
      observations.push({plot,s,a});
  }
  return observations;
}
function activities(o){
  // A private aircraft perspective can see its own releases and its outgoing transmissions.
  // A listener, an intercept and a staff delivery are separate records.
  const events=recording.activity.get(o.id)||[];
  return events.slice(0,upper(events,now)).filter(e=>isOn('log/'+e[2])&&(!knownView()||
    o.id===perspective&&(e[2]==='countermeasures'||e[2]==='radio'||e[2]==='alerts'&&e[10]==='sent'||
    e[2]==='jamming'&&e[5].includes('Emitter state only'))));
}
function activityLabel(e){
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
  let mounts=0,loaded=0,working=0,control=true;
  for(const id of o.parts){
    const part=log.objects.get(id), at=sample(part);
    if(!at||part.roster)return s[8];
    if(part.role==='guidance'&&at[6]==='Disabled')control=false;
    const rounds=at[8].match(/Ready (\d+)\//);
    if(!rounds)continue;
    mounts++;loaded+=Number(rounds[1]);
    if(at[6]==='In position')working+=Number(rounds[1]);
  }
  return mounts?s[8].replace(/Launcher stock \d+/,'Launcher stock '+loaded+' · available '+(control?working:0)):s[8];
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
  if(o&&s&&s[3]!=null&&!inactive(s)){
    button(box,pinned===o.id?'Unpin':'Pin',()=>{pinAsset(pinned===o.id?'':o.id);seek(now)},'pinAsset').title='Keep this unit for a two-asset comparison';
  }
  if(pinned)comparison(box,o,s);
  if(airAsset(o)&&isOn('sensors')){
    const incoming=incomingEvidence(o).filter(({a})=>sensorEnabled(a[19]));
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
  if(o?.parts&&isOn('equipment')){
    const panel=el('div',box,null,'parts');
    el('small',panel,'Equipment · '+o.parts.length+' · schematic');
    for(const id of o.parts){
      const part=log.objects.get(id), state=sample(part);
      if(!state||!visible(part))continue;
      const load=state[8].match(/Ready (\d+\/\d+)/)?.[1];
      const note=state[6]==='Disabled'?' · disabled':load?' · '+load:'';
      button(panel,part.name+note,()=>inspect(id,null,false)).title=state[8];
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
    if(labels.length<2)labels.push(activityLabel(e));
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
