// A segment ends at a recorded fix, never the world position of its subject. Even in objective
// mode the discrepancy between the symbol and this small terminal mark is useful evidence.
const sensorStyle={
  rwr:{label:'Radar warning receiver',short:'RWR',dash:[2,4],color:'#ffbe77'},
  height:{label:'Height finder',short:'Height',dash:[2,3,7,3],color:'#c1afff'},
  search:{label:'Search radar',short:'Search',dash:[10,7],color:'#9ecfeb'},
  echo:{label:'Tracking radar echo',short:'Echo',dash:[6,4,1,4],color:'#b9c6d8'},
  track:{label:'Radar track',short:'Track',dash:[4,2],color:'#93eedc'},
  optic:{label:'Optical / TV',short:'Optical',dash:[.7,3.5],color:'#fbd89b'},
  eye:{label:'Visual / by eye',short:'Visual',dash:[.9,7],color:'#f2c2de'},
  estimate:{label:'Estimated coverage',short:'Estimate',dash:[2,9],color:'#a2b0c9'}
};
const sensorName=k=>Object.hasOwn(sensorStyle,k)?sensorStyle[k].label:undefined;
const sensorEnabled=k=>!k||isOn('sense/'+k);
let sensorLines=[], keyState='';
function swatch(box,k,compact){
  const style=sensorStyle[k];
  const span=el('span',box,null,'swatch');
  const line=el('canvas',span);
  line.width=62;line.height=20;
  const c=line.getContext('2d');
  c.scale(2,2);c.beginPath();c.moveTo(1,5);c.lineTo(31,5);c.setLineDash(style.dash);
  c.lineCap='round';c.strokeStyle=style.color;c.lineWidth=1.4;c.stroke();
  el('span',span,compact?style.short:style.label);
  span.title=style.label;
}
function updateSensorKey(){
  const active=new Set(sensorLines.map(l=>l.k));
  const keys=Object.keys(sensorStyle).filter(k=>active.has(k));
  const paths=[...new Set(weaponLines.map(({p})=>p.points?'Sampled':p.start===p.stop?'Engagement':'Reconstructed'))];
  const signature=keys.join()+'|'+paths.join();
  if(keyState===signature)return;
  keyState=signature;
  const box=$('sensorKey');
  box.replaceChildren();box.hidden=!keys.length&&!paths.length;
  for(const k of keys)swatch(box,k,true);
  for(const k of paths){
    const item=el('span',box,k,'pathKey '+k);
    item.title=k==='Sampled'?'Recorded positions':k==='Engagement'?'No measured flight time':'Estimated between timed endpoints';
  }
}
function sensorSource(plot){
  if(log.obs?.sensor===plot.observer)return log.obs.id;
  if(log.objects.has(plot.observer))return plot.observer;
  const vehicle=recording.observers.get(plot.observer)?.vehicle;
  if(vehicle&&log.objects.has(vehicle))return vehicle;
}
function drawSensors(c,X,Y,w,h){
  sensorLines=[];
  if(isOn('sensors')&&recording.sensors.length){
    const selectedEye=recording.observers.get(selected)?.sensor;
    const candidates=knownView()?log.sensors:recording.radarMinutes.get(Math.floor(now/60000))||[];
    const activePairs=new Map(), lamps=new Set();
    for(const plot of candidates){
      const s=sample(plot);
      if(!s||away(s))continue;
      const a=s[11], k=a[19];
      if(!sensorName(k)||!sensorEnabled(k))continue;
      const origin=sensorSource(plot), source=log.objects.get(origin);
      if(!source||!visible(source))continue;
      // Only objective review may use the join. A contact does not inherit the hidden unit's filters.
      const unit=knownView()?plot:log.objects.get(a[4]);
      if(!visible(unit||{layer:plot.layer,side:a[6]}))continue;
      const target=unit?.id||plot.id;
      const focus=!!selected&&(selected===origin||selectedEye===origin||selected===target||
        selected===source.parent||!knownView()&&selected===unit?.parent);
      if(recording.observers.get(origin)?.type==='radar'&&!focus&&!log.obs&&!isOn('otherRadar'))continue;
      if(a[7]==='Friendly return'&&!isOn('friendlyRadar'))continue;
      if((k==='estimate'||k==='rwr')&&!focus&&!log.obs)continue;
      if(!isOn('unselected')&&!focus&&!(log.obs&&!selected))continue;
      const p=sample(source);
      if(!p||p[3]==null||inactive(p)||isDead(p)||['Disabled','Site inactive','Redeploying'].includes(p[6]))continue;
      const x=X(p[3]), y=Y(p[4]);
      const bearing=s[3]==null;
      if(bearing&&!Number.isFinite(a[20]))continue;
      if(knownView()&&k==='rwr'&&a[8]==='SPO-10'){
        const lamp=origin+' '+a[20];
        if(lamps.has(lamp))continue;
        lamps.add(lamp);
      }
      const angle=a[20]*Math.PI/180000;
      const tx=bearing?x+50*Math.sin(angle):X(s[3]),ty=bearing?y-50*Math.cos(angle):Y(s[4]);
      if(Math.max(x,tx)<0||Math.min(x,tx)>w||Math.max(y,ty)<0||Math.min(y,ty)>h)continue;
      const dist=Math.hypot(tx-x,ty-y);
      if(dist<3)continue;
      // Parallel strokes keep a simultaneous range return and TV track legible without
      // correlating two reports by an identity the observer cannot know.
      const key=origin+' '+Math.round(Math.atan2(ty-y,tx-x)*60);
      const count=activePairs.get(key)||0;
      activePairs.set(key,count+1);
      const shift=count?(count%2?1:-1)*Math.ceil(count/2)*2.6:0;
      const dx=shift*(ty-y)/dist,dy=shift*(x-tx)/dist;
      sensorLines.push({x:x+dx,y:y+dy,tx:tx+dx,ty:ty+dy,k,bearing,focus,source,unit,plot,s});
    }
  }
  updateSensorKey();
  c.save();c.lineCap='round';
  for(const line of sensorLines){
    const {x,y,tx,ty,k,bearing,focus,s}=line, style=sensorStyle[k];
    const age=now-s[11][9], held=age>2000&&k!=='estimate';
    c.globalAlpha=(focus ? .88 : selected ? .14 : log.obs ? .65 : .43)*(held ? .5 : 1);
    c.strokeStyle=style.color;c.lineWidth=focus?1.35:1;
    c.setLineDash(style.dash);c.beginPath();c.moveTo(x,y);c.lineTo(tx,ty);c.stroke();
    if(k==='rwr'&&bearing){
      const angle=Math.atan2(ty-y,tx-x);
      const width=(catalog.warningArcs[s[11][8]]||10)*Math.PI/180;
      c.setLineDash([]);c.beginPath();c.arc(x,y,50,angle-width,angle+width);c.stroke();
    }
    if(!bearing){
      c.setLineDash([]);c.beginPath();c.arc(tx,ty,focus?3:2,0,2*Math.PI);c.stroke();
    }
  }
  c.restore();
}
function nearSensor(x,y){
  let best=4, pick;
  for(const line of sensorLines){
    const dx=line.tx-line.x,dy=line.ty-line.y;
    const f=clamp(((x-line.x)*dx+(y-line.y)*dy)/(dx*dx+dy*dy),0,1);
    const distance=Math.hypot(x-line.x-f*dx,y-line.y-f*dy);
    if(distance<best){best=distance;pick=line}
  }
  if(!pick)return;
  const {k,source,unit,s}=pick;
  return {o:unit||source,s,description:sensorName(k)+' · '+source.name+' → '+(unit?.name||trackName(s))+
    '\n'+s[8]+'\nLast observation '+clock(s[11][9])};
}

// Open the two local examples at the first actual sighting and frame both ends of the line.
// This changes the camera only, leaving objective mode and the layer selection intact.
function frameSensorExample(plot){
  const start=sample(log.objects.get(plot.observer)), end=sample(plot);
  if(start?.[3]==null||end?.[3]==null)return;
  cx=(start[3]+end[3])/2;cy=(start[4]+end[4])/2;
  z=Math.min(.62*map.clientWidth/Math.max(3000,Math.abs(end[3]-start[3])),
             .55*map.clientHeight/Math.max(3000,Math.abs(end[4]-start[4])));
  if(log.end-log.start>=60000){
    span=60000;centreTime();$('window').value=String(span);
  }
  $('speed').value='1';
  inspect(plot.observer,null,false);
}

function sensorReadout(box,o){
  const station=recording.observers.get(o.id)?.sensor||o.id;
  const sources=recording.sensorOwners.get(station);
  if(!sources){
    if(recording.observers.get(station)?.type==='radar')el('small',box,'No current returns');
    return;
  }
  const totals=new Map(),returns=[];
  if(recording.observers.get(station)?.type==='radar'&&!knownView()){
    const report=recording.radarReports?.get(station);
    const entry=report?.[upper(report,now)-1];
    if(entry)button(box,'Last sector receipt · '+clock(entry[1]),()=>{pause();seek(entry[1],true)}).title=entry[16];
  }
  for(const ref of sources){
    // Keep only plots actually available to this observer at this time.
    const plot=knownView()?log.objects.get(ref.id):ref;
    const s=sample(plot);
    if(!s||away(s))continue;
    const k=s[11][19];
    if(!sensorName(k)||k==='rwr'||s[11][7]==='Friendly return'&&!isOn('friendlyRadar'))continue;
    totals.set(k,(totals.get(k)||0)+1);
    if(recording.observers.get(ref.observer)?.type==='radar')returns.push({s,plot});
  }
  if(!totals.size){
    if(recording.observers.get(station)?.type==='radar')el('small',box,'No current returns');
    return;
  }
  const group=el('div',box,null,'observed');
  for(const [k,n] of totals){
    const row=el('div',group);
    swatch(row,k,false);row.append(' × '+n);
  }
  if(returns.length){
    const panel=el('details',group,null,'radarReturns');
    el('summary',panel,'Latest radar returns · '+returns.length);
    returns.sort((a,b)=>b.s[1]-a.s[1]);
    for(const {s,plot} of returns){
      const a=s[11],target=knownView()?plot.id:a[4],source=log.objects.get(a[18]);
      const label=knownView()?trackName(s):log.objects.get(target)?.name||trackName(s);
      const row=button(panel,clock(s[1])+' · '+(source?.name||a[8])+' → '+label,()=>inspect(target,null,false));
      row.title=s[8];
    }
  }
}

// Join only the recorded shooter and victim, never the closest observer or a coincident report.
function lastSensorFix(box,e){
  if(!e[6])return;
  let last;
  for(const plot of recording.sensorOwners.get(e[6])||[]){
    for(let i=upper(plot.states,e[1])-1;i>=0;--i){
      const s=plot.states[i],a=s[11];
      if(away(s)||a[4]!==e[3]||!sensorName(a[19])||a[19]==='estimate'||a[19]==='rwr')continue;
      if(!last||s[1]>last[1])last=s;
      break;
    }
  }
  if(!last)return;
  const id=recording.observers.get(e[6])?.vehicle||e[6];
  button(box,'◉  Last plot · '+sensorName(last[11][19])+' · '+clock(last[1],false,true),()=>{
    seek(last[1]);changeView(id);fitMap();
    if(log.objects.has(last[2]))inspect(last[2],null,false);
  },'look lastPlot');
}
