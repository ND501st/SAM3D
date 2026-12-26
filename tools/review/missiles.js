// Objective ordnance layer. A campaign pass supplies two simultaneous positions.
// Local tracks have either samples, or just timed endpoints from the presentation feed.
let weaponLines=[];
const pathLink=(item,path)=>Object.defineProperty(item,'path',{value:path,configurable:true});
const pathColour={ARM:'#ff966f',SAM:'#9ed9fc',AGM:'#ffc67c',Rocket:'#ffaf62',AAM:'#d4bbff',Missile:'#efdc97'};
function indexWeapons(raw){
  const paths=raw.paths=[], open=new Map(), sampled=new Map();
  const key=(channel,kind,source,n)=>JSON.stringify([channel,kind,source,n]);
  for(const o of raw.objects.values()){
    if(o.layer!=='missiles'||!o.states.length)continue;
    const arm=o.id.includes('/arm/'), sam=o.id.includes('/sam/'), world=o.id.includes('/m/');
    const family=arm?'ARM':sam||world?'SAM':'Missile';
    const points=o.states.filter(s=>s[3]!=null&&!inactive(s));
    if(!points.length)continue;
    const first=points[0],last=points.at(-1);
    const p={o,family,mode:'Sampled flight',label:o.name,start:first[1],stop:last[1],points};
    pathLink(o,p);paths.push(p);
    if(arm){
      const carrier=[...raw.objects.values()].filter(x=>x.parent===o.parent&&x.layer==='localAir'&&x.name===first[8]);
      if(carrier.length===1)p.source=carrier[0].id;
      addTo(sampled,key(o.parent,'ARM',first[8],0),p);
    }
    if(sam)addTo(sampled,key(o.parent,'SAM','own',Number(o.id.split('/').at(-2))),p);
  }
  for(const e of raw.events){
    const data=e[12];
    if(!data||e[2]!=='missiles')continue;
    e[4]=e[4].replace(/^1 (SAM round|anti-radar missile|air-to-ground missile)s$/,'1 $1');
    const [type,x,y,z0,u,v,z1,weapon,end,channel,who,n,outcome]=data;
    if(![x,y,z0,u,v,z1].every(Number.isFinite)||
        !['launch','end','pass'].includes(type)||type!=='pass'&&!Number.isFinite(end))continue;
    let family=e[10];
    if(family==='Store'){
      if(!catalog.guided.includes(weapon))continue;
      family=e[10]='AGM';
    }
    if(!Object.hasOwn(pathColour,family))continue;
    const t=e[1], point=[x,y,z0], aim=[u,v,z1];
    const k=key(channel,family,who,family==='ARM'||family==='AGM'?0:n);
    if(type==='end'){
      const candidates=(open.get(k)||[]).filter(p=>!p.finish&&p.weapon===weapon&&p.start<=t&&
        (family!=='AGM'||Math.abs(p.stop-t)<100));
      const actual=(sampled.get(k)||[]).filter(p=>!p.finish&&Math.abs(p.stop-t)<300);
      const p=candidates.length===1?candidates[0]:!candidates.length&&actual.length===1?actual[0]:null;
      if(!p)continue;
      pathLink(e,p);p.finish=e;p.outcome=outcome;
      if(family==='AAM'||family==='SAM'&&channel?.startsWith('surface/')||family==='ARM'&&channel?.startsWith('arm/')){
        p.points=raw.motion.get(channel)||[];
        p.mode=family==='SAM'?'Recorded surface engagement':family==='ARM'?'Recorded seeker flight':'Recorded air engagement';p.resolution=t;
      }
      if(family==='ARM'&&p.points){p.target=e[6];p.weapon=weapon}
      if(outcome!=='early'){
        p.to=aim;
        p.stop=Math.max(t,end,p.start);
      }
      continue;
    }
    const pass=type==='pass';
    const own=family==='SAM'&&who==='own';
    const shots=own?(sampled.get(k)||[]).filter(p=>Math.abs(p.start-t)<300):[];
    let p=shots.length===1?shots[0]:null;
    if(!p){p={family};paths.push(p)}
    p.mode=family==='Rocket'?'Unguided salvo · timed endpoints':p.points?'Sampled flight':pass?'Campaign engagement':'Reconstructed flight';
    Object.assign(p,{weapon,label:weapon||family,event:e,source:e[3],target:e[6],from:point,to:aim,start:t,
      stop:p.points?p.stop:pass?t:Math.max(t,end)});
    // Strategic fights resolve at a tick. Reconstruct travel backwards from
    // that timestamp using the logged mean speed and the actual shooter track.
    // This changes no event, casualty or knowledge time.
    if(pass&&family==='AAM'){
      const speed=Number(e[5].match(/Mean speed ([\d.]+)/)?.[1]);
      const source=raw.objects.get(p.source);
      p.resolution=t;
      p.outcome=e[4].endsWith(' · lethal')?'lethal':'no kill';
      if(speed>0&&source){
        let launch=t, origin=point, valid=true;
        for(let i=0;i<12;i++){
          launch=t-Math.round(Math.hypot(...aim.map((x,k)=>x-origin[k]))*1000/speed);
          const a=sample(source,launch);
          if(!a||a[3]==null||inactive(a)||isDead(a)){valid=false;break}
          origin=a.slice(3,6);
        }
        if(valid&&launch<t&&t-launch<180000){
          p.from=origin;p.start=launch;p.mode='Estimated path · resolved at campaign tick';
        }
      }
    }
    pathLink(e,p);
    if(!pass)addTo(open,k,p);
  }
  // A recording can end between launch and resolution. Preserve every sample
  // through the cutoff without flying the rest of the way to the predicted aim.
  for(const list of open.values())for(const p of list){
    if(p.finish||p.o)continue;
    const channel=p.event[12][9];
    if(!channel?.startsWith('surface/')&&!channel?.startsWith('arm/')&&p.family!=='AAM')continue;
    p.points=raw.motion.get(channel)||[];
    p.stop=p.points.at(-1)?.[1]??p.start;
    p.truncated=true;
    p.mode='Last recorded position · outcome unknown';
  }
  // Old campaign formats supply no weapon trajectory. Use only a recorded pair with a time sample.
  for(const e of raw.events){
    if(e.path||e[2]!=='missiles'||!['ARM','SAM'].includes(e[10])||!e[3]||!e[6])continue;
    const a=raw.objects.get(e[3]), b=raw.objects.get(e[6]);
    if(!a||!b||a.layer!=='air'&&b.layer!=='air')continue;
    const s=sample(a,e[1]),d=sample(b,e[1]);
    if(s?.[3]==null||d?.[3]==null||inactive(s)||inactive(d))continue;
    pathLink(e,{event:e,source:a.id,target:b.id,family:e[10],label:e[4],mode:'Estimated engagement',start:e[1],stop:e[1],
      from:s.slice(3,6),to:d.slice(3,6)});
    paths.push(e.path);
  }
  paths.sort((a,b)=>a.start-b.start);
  raw.byWeapon=new Map();
  for(const p of paths){
    for(const id of new Set([p.o?.id,p.source,p.target]))if(id)addTo(raw.byWeapon,id,p);
  }
}
function pathVisible(p){
  return !knownView()&&isOn('missiles')&&isOn('weaponPaths')&&isOn('path/'+p.family)&&
    (topic('air')||groundOverview()&&p.source===selected&&log.supportTails?.has(selected)&&
      (p.family==='Rocket'||p.family==='AGM')&&isOn(log.objects.get(selected)?.layer))&&
    (!p.event||isOn('log/missiles'))&&(!p.o||visible(p.o))&&
    [p.source,p.target].every(id=>!id||isOn(log.objects.get(id)?.side));
}
function weaponShape(p,t){
  if(p.points){
    const rows=p.points, n=upper(rows,t);
    const line=rows.slice(0,n).map(s=>s.slice(3,6));
    if(p.from)line.unshift(p.from);
    if(!line.length)return [];
    const a=line.at(-1), b=n<rows.length?rows[n].slice(3,6):p.finish&&p.to;
    const from=rows[n-1]?.[1]??p.start,to=rows[n]?.[1]??p.stop;
    if(b&&to>from)line.push(a.map((v,i)=>v+(b[i]-v)*clamp((t-from)/(to-from),0,1)));
    return line;
  }
  const f=p.stop===p.start?1:clamp((t-p.start)/(p.stop-p.start),0,1);
  return [p.from,p.from.map((v,i)=>v+(p.to[i]-v)*f)];
}
function drawWeaponPaths(c,X,Y,tag){
  weaponLines=[];
  if(knownView()||(!topic('air')&&!groundOverview())||!isOn('weaponPaths')||!isOn('missiles'))return;
  c.save();
  for(const p of recording.paths){
    if(p.start>now)break;
    const focus=focusEvent?.path===p||p.o?.id===selected||p.event&&[selected,pinned].some(id=>id&&
      (p.source===id||p.target===id||p.event[5].split('\n').includes('Fired by '+id)));
    const pass=!p.points&&p.start===p.stop;
    const hold=pass&&!log.scene?(focus?300000:120000):focus?25000:9000;
    if(now>p.stop+hold||!pathVisible(p))continue;
    const xy=weaponShape(p,now).map(([x,y])=>[X(x),Y(y)]);
    if(!xy.length)continue;
    // Simultaneous reciprocal salvos otherwise cover each other exactly. Separate only the
    // middle of the two display strokes. Both recorded endpoints retain their true positions.
    if(pass&&p.family!=='AGM'&&xy.length===2&&recording.byWeapon.get(p.source)?.some(q=>
        q.start===p.start&&q.source===p.target&&q.target===p.source&&pathVisible(q))){
      const [[x0,y0],[x1,y1]]=xy, dx=x1-x0,dy=y1-y0,d=Math.hypot(dx,dy);
      if(d>36)for(const f of [.94,.06])xy.splice(1,0,[x0+dx*f-dy*4/d,y0+dy*f+dx*4/d]);
    }
    const col=pathColour[p.family];
    c.globalAlpha=(focus?1:pass?.56:.82)*clamp(1-(now-p.stop)/hold,.18,1);
    c.strokeStyle=c.fillStyle=col;
    c.lineWidth=focus?2.3:pass?1.25:1.65;
    c.setLineDash(p.points?[]:pass?[8,5]:[3,3]);
    c.beginPath();for(const [x,y] of xy)c.lineTo(x,y);c.stroke();
    const [x,y]=xy.at(-1),[a,b]=xy.at(-2)||xy[0];
    c.setLineDash([]);
    c.beginPath();c.arc(...xy[0],3,0,Math.PI*2);c.stroke();
    c.save();c.translate(x,y);c.rotate(Math.atan2(y-b,x-a));
    c.beginPath();c.moveTo(5,0);c.lineTo(-5,-3.5);c.lineTo(-3,0);c.lineTo(-5,3.5);c.closePath();c.fill();
    c.restore();
    if(isOn('names')&&(focus||p.family==='ARM'))
      tag(x+9,y-9,p.family==='Rocket'?p.label.toUpperCase()+' salvo · est.':
        p.family+(pass?' · pass':p.points?'':' · est.'),col,focus?30:14);
    weaponLines.push({p,xy,description:p.family+' · '+p.label+'\n'+p.mode+' · '+clock(p.start,false,true)});
  }
  c.restore();
}
function nearWeapon(x,y){
  let best=6,pick;
  for(const hit of weaponLines)for(let i=1;i<hit.xy.length;i++){
    const [a,b]=hit.xy[i-1],dx=hit.xy[i][0]-a,dy=hit.xy[i][1]-b;
    const f=clamp(((x-a)*dx+(y-b)*dy)/(dx*dx+dy*dy||1),0,1);
    const d=Math.hypot(x-a-f*dx,y-b-f*dy);
    if(d<best){pick=hit;best=d}
  }
  return pick;
}
function frameWeapon(p){
  const pts=weaponShape(p,p.stop);
  if(!pts.length)return;
  follow=followEye=false;
  let l=Infinity,r=-Infinity,b=Infinity,t=-Infinity;
  for(const [x,y] of pts){l=Math.min(l,x);r=Math.max(r,x);b=Math.min(b,y);t=Math.max(t,y)}
  cx=(l+r)/2;cy=(b+t)/2;
  z=clamp(.58*Math.min(map.clientWidth/Math.max(800,r-l),map.clientHeight/Math.max(800,t-b)),.00001,12);
}
function inspectWeapon(p){
  if(!pathVisible(p))return;
  pause();
  if(p.event)inspect(p.o?.id||p.source||p.target,p.event,false);
  else{seek(p.start);inspect(p.o.id,null,false)}
  const duration=p.stop-p.start;
  if(duration>0){
    const options=Array.from($('window').options,o=>+o.value).sort((a,b)=>a-b);
    span=options.find(v=>v>=duration*1.2)??options.at(-1);
    $('window').value=String(span);
    $('speed').value='1';centreTime();
  }
  frameWeapon(p);current=null;seek(p.stop,true);
}
function weaponDetails(box,o,e){
  if(knownView())return;
  let p=e?.path||o?.path;
  if(!p&&o){
    const shots=recording.byWeapon.get(o.id);
    p=shots?.find(q=>q.resolution===now&&q.outcome==='lethal'&&q.target===o.id&&pathVisible(q))||
      shots?.findLast(q=>q.start<=now&&q.stop>=now-(log.scene?25000:300000)&&pathVisible(q));
  }
  if(!p||!pathVisible(p))return;
  const row=el('div',box,null,'observed weapon');
  el('div',row,p.family+' · '+p.label+' · '+p.mode);
  const source=log.objects.get(p.source)?.name;
  const target=(!p.event&&p.finish?.[1]>now)?'':log.objects.get(p.target)?.name;
  if(source||target)el('small',row,[source,target].filter(Boolean).join(' → '));
  if(p.family==='AAM'&&p.resolution!=null){
    if(!p.finish)el('small',row,'Resolved '+clock(p.resolution,false,true)+' · '+p.outcome);
    for(const [label,id] of [['Shooter',p.source],['Target',p.target]]){
      if(id&&log.objects.has(id))button(row,label,()=>{pinAsset(id===p.source?p.target:p.source);inspect(id,null,false);frameWeapon(p);seek(now,true)});
    }
  }
  if(p.points)el('small',row,(p.points.length+(p.o?0:p.finish?2:1))+' recorded positions');
  const run=p.stop>p.start;
  if(run)el('div',row,clock(p.start,false,true)+'  –  '+clock(p.stop,false,true)+
    (p.finish&&p.finish[1]<=now?'  ·  '+p.outcome:''));
  if(p.resolution!=null&&run&&!p.finish)el('small',row,'Launch time estimated from speed and recorded positions.');
  else if(!p.points)el('small',row,run?'Estimated between recorded endpoints.':'Simultaneous endpoints. Flight time unavailable.');
  if(run&&now<p.stop)button(row,'Whole path',()=>inspectWeapon(p));
  button(row,'Fit path',()=>{frameWeapon(p);current=null;seek(now)});
  if(run)button(row,'Replay at 1×',()=>{
    inspectWeapon(p);seek(p.start);play(1);
  });
}
