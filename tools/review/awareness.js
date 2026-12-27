// A projection is rebuilt from a whitelist, never by hiding symbols in the objective map.
// k = [kind, received, viewer side, serial, objective join, layer, assessed side, reported name,
//      source, observed, status, x, y, z, sigma, confidence per mille, notes, scope, observer, sensor?, bearing in millidegrees?].
let recording, perspective='', pictureLimit=-1, followEye=false;
const knownView=()=>!!perspective;
const observerKinds={army:'Army / higher HQ',formation:'Formations',regiment:'Regiments',desk:'Command network',watch:'Ground observers',
  radar:'Individual radars',station:'Stations',vehicle:'Vehicles',defence:'Air defences',pilot:'Aircrews',unit:'Other units'};
const away=s=>s?.[6]==='Contact lost';
const sideName=side=>side==='own'?'Pannonia':side==='scene'?'Unclassified':
  (recording.m[2]==='scenario'?'Opponent':faction[recording.m[2]]||'Opponent');
const addTo=(map,key,val)=>{
  if(!map.has(key))map.set(key,[]);
  map.get(key).push(val);
};
function contactState(a,track,prior){
  const lost=a[0]==='l';
  const r=lost?prior[11]:a, state=lost?'Contact lost':
    r[10]==='Confidence update'&&prior?prior[6]:r[10];
  const s=['s',a[1],track.id,...r.slice(11,14),state,r[15],r[16],'',0,r];
  // Use the direction carried by this report only. Plot jitter, later fixes
  // and the real aircraft's nose are not evidence of the reported course.
  if(!lost&&r[5]==='air'){
    const course=r[16].match(/\bheading (?:([0-9]{3})°|unknown)/i);
    if(course)s.reportedCourse=course[1]==null?null:Number(course[1]);
  }
  // A faction's contacts use its own reports, never objective damage callbacks.
  if(!lost&&r[17]==='staff'&&r[10]==='Reported'){
    if(/estimated function 0%(?:\n|$)/.test(r[16]))s[6]='Assessed destroyed';
    else if(r[16].includes('Destruction claimed'))s[6]='Destruction claimed';
  }
  // Decay and recovery change the estimate without creating a new observation.
  s[12]=prior&&!lost&&!away(prior)&&prior[11][9]===r[9]&&prior[11][8]===r[8]?prior[12]:s[1];
  if(lost&&a.length>3)for(let j=3;j<=5;++j)s[j]=a[j];
  return s;
}
function contactChange(s,before){
  const a=s[11];
  if(away(s))return 'Contact lost';
  if(['Assessed destroyed','Destruction claimed'].includes(s[6])&&before?.[6]!==s[6])return s[6];
  if(a[10]==='Own return')return 'Unit return';
  if(a[10]==='Raid report')return 'Raid reported';
  if(!before)return a[10]==='Prior'?'Prior assessment':a[10]==='Reported'?'Report received':a[10];
  if(away(before))return 'Reacquired';
  if(a[10]==='Confidence update')return 'Corroborated · '+before[11][15]/10+'% → '+a[15]/10+'%';
  if(a[19]==='rwr'&&a[10]!==before[6])return 'RWR · '+a[10];
  if(a[19]!==before[11][19])return (sensorName(a[19])||'Sensor contact ended')+' · plot retained';
  if((a[11]==null)!==(before[11][11]==null))return a[11]==null?'Range lost':'Range acquired';
  if(before[11][8]==='contact'&&a[8]==='army_intel')return 'Contact ended · estimate retained';
  if(before[11][8]==='army_intel'&&a[8]==='contact')return 'Direct contact restored';
  if(before[6]==='Prior'&&s[6]==='Reported')return 'Report received';
  if(before[11][6]!==a[6]||before[11][7]!==a[7]||before[6]!==s[6])return a[10]==='Identified'?'Identified':'Assessment changed';
  if(a[17]==='staff'&&before[11][9]!==a[9])return 'Report updated';
  if(a[17]==='desk'&&before[11][9]!==a[9])return 'Report received';
  return '';
}
function trackName(s){
  const a=s[11];
  return (a[7]||caption(a[5]))+(a[17]==='local'&&!/^(Plot|Track) [1-9]/.test(a[7])?' · #'+a[3]:'');
}
function announcement(s,title,id,objective){
  const a=s[11], owner=a[18], side=sideName(a[2]);
  const from=recording.observers.get(owner)?.name;
  const who=from&&!a[8].startsWith(from)?from+' · '+a[8]:a[8];
  const target=objective?recording.objects.get(a[4])?.name:'';
  const method=sensorName(a[19]);
  const note=method&&!who.toLowerCase().includes(method.toLowerCase())?' · '+method:'';
  return ['e',s[1],'contacts',id,title+' · '+(target||trackName(s)),side+' · '+who+note+
    (a[9]!==s[1]?'\nObserved '+clock(a[9]):'')+(s[8]?'\n'+s[8]:''),objective?owner:'',s[3],s[4],s[5],''];
}
function indexAwareness(raw,rows){
  const tracks=raw.plots=new Map(), spans=new Map(), observations=[], losses=new Map();
  raw.borders=new Map();raw.briefs=[];raw.observers=new Map();raw.changes=[];raw.bySubject=new Map();
  raw.assessments=new Map();raw.byObserver=new Map();raw.sensors=[];raw.sensorOwners=new Map();
  raw.casualties=new Map();raw.radarMinutes=new Map();raw.radarReports=new Map();raw.hqReports=new Map();
  // Both halves of a linked exercise use the same scenario target ID even when their world
  // indices differ. One casualty may be inspected from either renderer, with one ledger row.
  if(raw.objects.has('Post/post')){
    const pairs=new Map();
    for(const o of raw.objects.values())if(o.id.includes('/a/')&&(o.parent==='Post'||o.parent.startsWith('Osa ')))
      addTo(pairs,JSON.stringify([o.name,o.side,o.layer]),o);
    for(const pair of pairs.values()){
      if(pair.length!==2||pair[0].parent===pair[1].parent)continue;
      pair[0].mirror=pair[1].id;pair[1].mirror=pair[0].id;
    }
  }
  for(const e of raw.events)if(e[2]==='kills'&&e[3]){
    addTo(raw.casualties,e[3],e);
    if(e[10]!=='scene')continue;
    const obj=raw.objects.get(e[3]);
    // Local adjudication can precede the next 5 Hz movement sample. Earlier recorders filed
    // confirmed shootdowns under Exited at that sample. Never infer a death from exit alone.
    for(const o of [obj,raw.objects.get(obj?.mirror)]){
      if(!o||o.layer!=='localAir'&&o.layer!=='missiles')continue;
      const end=o.states.at(-1);
      if(!end||!['Destroyed','Exited'].includes(end[6])||end[1]<e[1])continue;
      if(o.states.length>1&&o.states.at(-2)[1]>e[1])continue;
      const final=end.slice();
      final[1]=e[1];final[6]='Destroyed';final[7]=0;final[10]=0;
      o.states[o.states.length-1]=final;
      if(o!==obj)addTo(raw.casualties,o.id,e);
    }
  }
  raw.aware=rows.length>0;
  if(rows.some(a=>a[0]==='k'&&a[17]==='staff'))raw.scene=false;
  if(!raw.aware)return;
  for(const a of rows){
    if(a[0]==='v'){
      raw.observers.set(a[1],{id:a[1],side:a[2],name:a[3],type:a[4],parent:a[5]});
    }else if(a[0]==='d')raw.briefs.push(['e',a[1],a[3],'',a[4],a[5],'',null,null,null,'']);
    else if(a[0]==='b')addTo(raw.borders,a[2],['f',a[1],a[3],a[4]]);
    else if(a[0]==='k'){
      addTo(tracks,a[3],a);
      if(a[10]==='Warning report'&&a[18])addTo(raw.hqReports,a[8],a);
      if(a[10]==='Sighting'&&a[18]?.startsWith('watch/')&&!raw.observers.has(a[18])){
        const name=a[16].split(' · ')[1]||a[18];
        raw.observers.set(a[18],{id:a[18],side:a[2],name,type:'watch',parent:''});
      }
      if(a[10]==='Board update')addTo(raw.radarReports,a[8],a);
    }
    else if(a[0]==='l')addTo(tracks,a[2],a);
    else if(a[0]==='q')observations.push(a);
    else if(a[0]==='i')addTo(spans,JSON.stringify([a[3],a[4]]),a);
  }
  for(const reports of raw.hqReports.values())reports.sort(byTime);
  for(const reports of raw.radarReports.values())reports.sort(byTime);
  for(const series of raw.borders.values())series.sort(byTime);
  for(const o of raw.objects.values()){
    if(o.layer==='equipment'&&o.ranges&&['p14','p18','p15','p19','p40','tps43','hawk_search','hawk_director','prv11','s75_radar','s125_radar','kub_radar','osa_9a33','zsu_23_4','son9_radar','son30_radar'].includes(o.kind)){
      raw.observers.set(o.id,{id:o.id,side:o.side,name:o.name+' · '+(raw.objects.get(o.parent)?.name||o.parent),type:'radar',parent:o.parent});
    }
    if(o.side==='scene'||!o.states.length||o.id==='stores'||o.layer==='equipment')continue;
    let type={formations:'formation',regiments:'regiment',vehicles:'vehicle',fleet:'pilot',localAir:'pilot',
              air:'pilot',defence:'defence',command:'station'}[o.layer]||'unit';
    if(o.layer==='missiles'&&!o.id.startsWith('raid/'))continue;
    const existing=raw.observers.get(o.id);
    if(!existing)raw.observers.set(o.id,{id:o.id,side:o.side,name:o.name,type,parent:o.parent});
    else if(existing.type==='formation')existing.name=o.name+' · '+existing.name;
    if(o.id.startsWith('raid/')&&o.states.at(-1)[6]==='Lost')losses.set(o.id,o.states.at(-1)[1]);
  }
  // On a fully lost flight the final casualty can precede the resolver's end-of-leg state.
  const lastCasualty=new Map();
  for(const e of raw.events)if(e[2]==='kills'&&losses.has(e[3]))lastCasualty.set(e[3],e[1]);
  for(const [id,t] of lastCasualty)losses.set(id,Math.min(t,losses.get(id)));
  // The vehicle and its geometric launcher model have different record IDs and the same callsign.
  // Associate only an exact, same-station match. Proximity cannot establish a shared sensor feed.
  for(const o of raw.observers.values()){
    if(!o.id.includes('/v/'))continue;
    const peer=raw.observers.get(o.id.split('/v/')[0]+'/launcher/'+o.name);
    if(peer&&peer.side===o.side){o.sensor=peer.id;peer.vehicle=o.id}
  }
  // A linked scenario names the independently simulated launcher by callsign. Both halves reference it.
  for(const o of raw.observers.values()){
    if(o.type!=='vehicle'||!raw.observers.has('Post/post'))continue;
    const station='Osa '+o.name+'/post';
    if(raw.observers.has(station))o.sensor=station;
    else if(o.id.startsWith('Osa ')&&raw.observers.has('Post/launcher/'+o.name))o.sensor='Post/launcher/'+o.name;
  }
  // The resolver supplies the actual exposed intervals, including masked gaps. Coalesce adjoining pieces
  // from the SAME defence only. Strip the flight's identity, type and load from the observer's return.
  let serial=0;
  for(const group of spans.values()){
    const [, , ,flight,site]=group[0], owner=raw.objects.get(site);
    if(!owner)continue;
    const number='R'+ ++serial;
    let end=-Infinity, last;
    const close=()=>{if(last)addTo(tracks,number,['l',end,number,...last])};
    for(const a of group.sort(byTime)){
      const t=a[1], stop=Math.min(a[2],losses.get(flight)??Infinity);
      if(stop<=t||stop<=end)continue;
      if(t>end)close();
      const layer=raw.objects.get(flight)?.layer==='missiles'?'missiles':'air';
      const p=a.slice(5,8);
      addTo(tracks,number,['k',t,'own',number,flight,layer,'scene','Air contact',owner.name,t,'Detected',
        ...p,-1,-1,'Abstract air defence coverage · estimated interval','local',site,'estimate']);
      last=p.map((v,j)=>v+(a[8+j]-v)*(stop-t)/(a[2]-t));
      end=stop;
    }
    close();
  }
  for(const [serial,series] of tracks){
    const track={id:'plot/'+serial,states:[],changes:[]};
    let prior;
    for(const a of series.sort(byTime)){
      if(a[1]>raw.end||a[0]==='l'&&(!prior||away(prior)))continue;
      const s=contactState(a,track,prior), r=s[11], title=contactChange(s,prior);
      const initial=!prior;
      if(initial)Object.assign(track,{scope:r[17],observer:r[18],viewer:r[2],layer:r[5],parent:'',plot:true});
      if(typeof serial==='string'&&serial.startsWith('R'))s[10]=1;
      if(title){
        s.change=title;
        const notice=announcement(s,title,track.id,false);
        notice.quiet=['Prior assessment','Report updated','Unit return'].includes(title);
        track.changes.push(notice);
        if(r[17]!=='desk'&&r[10]!=='Own return'&&r[10]!=='Prior'){
          const e=announcement(s,title,r[4],true);
          if(r[19]==='rwr'&&!away(s))e.visualRole='RWR warnings';
          if(r[19]==='eye'&&!away(s)&&r[16].startsWith('Visual · '))
            e.visualRole=r[18].startsWith('tail/')?'Pilot sightings':'Ground sightings';
          raw.changes.push(e);
          if(r[4])addTo(raw.bySubject,r[4],e);
        }
      }
      track.states.push(s);
      prior=s;
    }
    if(track.states.length){
      tracks.set(serial,track);
      if(track.observer)addTo(raw.byObserver,track.observer,track);
      if(track.states.some(s=>sensorName(s[11][19]))){
        raw.sensors.push(track);addTo(raw.sensorOwners,track.observer,track);
        const part=raw.observers.get(track.observer);
        if(part?.type==='radar')addTo(raw.sensorOwners,part.parent,track);
        let last=-1;
        for(const fix of track.states){
          if(away(fix))continue;
          const from=Math.floor(fix[1]/60000);
          const to=Math.floor((track.states[upper(track.states,fix[1])]?.[1]??raw.end)/60000);
          for(let b=Math.max(last+1,from);b<=to;b++)addTo(raw.radarMinutes,b,track);
          last=to;
        }
      }
      const target=track.states[0][11][4];
      if(target&&track.scope!=='desk'&&track.states[0][11][19]!=='rwr')addTo(raw.assessments,target,track);
    }else tracks.delete(serial);
  }
  for(const [,t,id,source,x,y,z] of observations){
    if(t>raw.end)continue;
    const e=['e',t,'contacts',id,'Observed · '+(raw.objects.get(id)?.name||'Asset'),sideName('enemy')+' · '+source+
      '\nCollection time · staff receipt recorded separately','',x,y,z,''];
    raw.changes.push(e);addTo(raw.bySubject,id,e);
  }
  raw.changes.sort(byTime);
  for(const entries of raw.bySubject.values())entries.sort(byTime);
}


function personalObject(o){
  // Exclude battle adjudication, internal target names, exact kill credit and cross-side links.
  const states=o.states.map(s=>{
    const copy=s.slice();
    if(o.id.includes('/launcher/'))copy[8]=s[8].split(' · ').slice(0,2).join(' · ');
    if(isDead(s))copy[8]='Unit no longer operational';
    else if(o.slot)copy[8]='';
    else if(o.layer==='air'||o.layer==='missiles')copy[8]=s[8].split('\n').filter(t=>!t.includes(' remaining · ')).join('\n');
    if(o.layer==='fleet')copy[8]=copy[8].replace(/raid\/\d+(?:\/\d+)?/g,'air contact');
    // Formation staff know their own state. The shape of the objective
    // front and the opposing commander's movements require reports.
    if(o.layer==='formations')copy[8]=copy[8].split('\nMoving body · ')[0];
    if(o.layer==='regiments')copy[8]=copy[8].split('\nDivisional rotation · ')[0];
    copy[9]='';copy[10]=0;
    return copy;
  });
  return {...o,loss:undefined,memberDamage:undefined,parent:o.layer==='equipment'||o.slot?o.parent:'',states,self:true};
}
function projection(id){
  const r=recording, obs=r.observers.get(id), side=obs?.side||id;
  const local=$('field').checked, staff=!obs&&!r.scene;
  const view={m:r.m,start:r.start,end:r.end,scene:r.scene,partial:r.partial,objects:new Map(),events:[],changes:[],
    routes:new Map(),front:[],obs,side,publicEvents:[],tracks:[],updates:[],field:local};
  const objects=view.objects;
  const army=obs?.type==='army', formation=obs?.type==='formation'||obs?.type==='regiment';
  const unit=obs?.type==='regiment'?obs.parent:obs?.sensor||id;
  const children=new Set([id]);
  if(army){
    for(const u of r.observers.values()){
      if(u.side!==side)continue;
      const seen=new Set();
      let parent=u.parent;
      while(parent&&!seen.has(parent)){
        if(parent===id){children.add(u.id);break}
        seen.add(parent);parent=r.observers.get(parent)?.parent;
      }
    }
  }
  const groundMap=staff||army||formation&&local;
  view.front=r.borders.get(groundMap?side:id)||[];
  for(const o of r.objects.values()){
    if(o.side!==side||!o.states.length||r.observers.get(o.id)?.vehicle&&o.id!==id)continue;
    const self=o.id===id;
    const context=!obs&&o.layer!=='formations'&&o.layer!=='regiments'&&o.layer!=='army'&&
      (local||!o.id.includes('/a/')&&o.layer!=='vehicles');
    // Troop objects tied to formations have precise simulator points. Only the sector reports belong here.
    if(self||context||o.layer==='equipment'&&o.parent===id||obs?.type==='formation'&&o.parent===id&&o.layer==='regiments'){
      const clone=personalObject(o);
      if(!self && !context && o.layer==='equipment' && o.parent===id)
        clone.states=clone.states.filter((s,i)=>!o.states[i][9]||o.states[i][9]===id);
      if(context&&!self){
        const parent=o.layer==='equipment'&&r.objects.get(o.parent);
        clone.states=clone.states.filter((s,i)=>{
          if(o.states[i][8].startsWith('Impact · '))return false;
          if(!parent)return true;
          let j=upper(parent.states,s[1])-1;
          const state=parent.states[j];
          if(!state||state[1]!==s[1]||!state[8].startsWith('Impact · '))return true;
          while(parent.states[j]?.[8].startsWith('Impact · '))++j;
          if(!parent.states[j])return false;
          s[1]=parent.states[j][1];
          return true;
        });
      }
      if(!clone.states.length)continue;
      if(context&&o.layer==='equipment')clone.states.sort(byTime);
      if(context&&o.layer==='fleet')for(const s of clone.states)s[9]=o.states[upper(o.states,s[1])-1][9];
      if(!self&&o.parent===id)clone.parent=id;
      objects.set(o.id,clone);
    }
  }
  // Only copy the addressed message. Objective signal endpoints include precise positions.
  if(obs)for(const e of r.events){
    if(side!=='own'&&!isAirCall(e))continue;
    if(e[2]!=='radio'||(e[3]!==id&&e[6]!==id)||!dutyRole(e))continue;
    const inbound=e[6]===id, peer=inbound?e[3]:e[6];
    if(e[4].startsWith('No copy · ')){
      // Neither the message nor even its existence reaches the intended listener.
      if(inbound)continue;
      view.publicEvents.push(['e',e[1],'radio',id,'Sent · '+e[4].slice(10),'To '+peer+'\n'+e[5],'',null,null,null,'']);
      continue;
    }
    view.publicEvents.push(['e',e[1],'radio',id,(inbound?'Received · ':'Sent · ')+e[4],
      (inbound?'From ':'To ')+peer+'\n'+e[5],'',null,null,null,'']);
  }
  if(obs?.type==='pilot')for(const e of r.events){
    if(e[2]!=='sorties'||e[3]!==id||!['Investigate','Evade','Defend','Continue recovery','Monitor','Contact faded','Defensive break'].includes(e[4]))continue;
    const note=e[5].replace(/(?:raid|tail)\/\d+(?:\/\d+)?/g,'air contact');
    view.publicEvents.push(['e',e[1],'sorties',id,e[4],note,'',null,null,null,'']);
  }
  if(side==='enemy')for(const e of r.events){
    if(e[2]!=='intercepts'||!e[4].startsWith('Voice intercept · '))continue;
    const listener=e[11]?.[2]?.[0];
    if(!listener||obs&&listener!==id)continue;
    // A receiver gets only the captured words. No speaker, destination or position join.
    view.publicEvents.push(['e',e[1],'intercepts',listener,'Intercepted voice',e[5],'',null,null,null,'']);
  }
  if(!obs&&side==='own'){
    view.routes=r.routes;
    view.publicEvents.push(...r.briefs);
  }
  if(!obs&&side==='enemy')for(const e of r.events)if(e[2]==='plans'){
    const safe=e.slice();safe[6]='';
    view.publicEvents.push(safe);
  }
  for(const o of objects.values()){
    if(o.layer==='regiments'&&o.id!==id)continue;
    let last;
    for(const s of o.states){
      if(last!==s[6]&&(last||o.id===id||o.id.includes('/a/')||o.id.startsWith('raid/'))){
        const category=isDead(s)?'kills':o.layer==='fleet'||o.layer==='air'||o.layer==='localAir'?'sorties':
          o.layer==='freight'?'freight':o.layer==='vehicles'?'crew':'operations';
        view.publicEvents.push(['e',s[1],category,o.id,s[6]+' · '+o.name,s[8],'',s[3],s[4],s[5],isDead(s)?'own record':'']);
      }
      last=s[6];
    }
  }
  for(const plot of r.plots.values()){
    if(plot.viewer!==side)continue;
    const station=r.observers.get(plot.observer);
    const ownReport=plot.observer===unit||plot.observer===id||station?.type==='radar'&&station.parent===id;
    if(plot.scope==='desk'&&!ownReport)continue;
    if(plot.scope==='local'&&(obs?!ownReport:!local))continue;
    if(plot.scope==='staff'){
      if(!staff&&!(groundMap&&plot.layer==='formations')&&!(plot.layer==='air'&&plot.observer===id))continue;
      const a=plot.states[0][11];
      if(obs&&(a[4]===id||a[4]===unit))continue;
      if(army&&a[6]===side&&!children.has(a[4])&&children.size>1)continue;
    }
    const clone={...plot,side:'scene',name:'',kind:'Contact'};
    // The objective log joins the sighting to its actual target. A silhouette
    // alone carries no affiliation in a participant's picture.
    if(plot.states.some(s=>s[11][16].startsWith('Onboard radar · ')||s[11][19]==='eye'&&s[11][16].startsWith('Visual · '))){
      clone.states=plot.states.map(s=>{
        if(s[11][10]!=='Detected')return s;
        const copy=s.slice();copy[11]=s[11].slice();copy[11][6]='scene';
        return copy;
      });
    }
    if(plot.states[0]?.[11][19]==='rwr'){
      clone.states=plot.states.map(s=>{
        const copy=s.slice();copy[11]=s[11].slice();copy[11][4]='';copy.change=s.change;
        return copy;
      });
    }
    objects.set(clone.id,clone);view.tracks.push(clone);
    view.changes.push(...plot.changes);
    for(const s of clone.states)if(s.change||s[11][19]==='rwr')view.updates.push(s);
  }
  view.sensors=view.tracks.filter(o=>o.scope==='local');
  // Unit state changes and report transitions are the only time boundaries for menus, searches and counts.
  view.publicEvents.sort(byTime);view.changes.sort(byTime);
  view.events=[...view.publicEvents,...view.changes].sort(byTime);
  view.updates.push(...view.events);
  for(const o of objects.values())if(!o.plot)view.updates.push(o.states[0]);
  view.updates.sort(byTime);
  return view;
}
function syncPicture(){
  const reassigned=syncAssignments(recording,now);
  if(reassigned){
    current=null;
    if(knownView()){log=projection(perspective);pictureLimit=-1;}
  }
  if(!knownView())return reassigned;
  const n=upper(log.updates,now);
  if(pictureLimit===n)return false;
  pictureLimit=n;
  for(const o of log.tracks){
    const s=sample(o);
    o.name=s?trackName(s):'';
    o.side=s?s[11][6]:'scene';
    o.kind=s?s[11][8]:'Contact';
  }
  if(selected&&!sample(log.objects.get(selected)))clearSelection();
  $('basis').title=$('basis').textContent=modeCaption();
  return true;
}
function modeCaption(){
  const obs=log.obs;
  if(!obs)return sideName(log.side)+(log.scene?' · local observations':' · staff reports and own operations');
  if(['javor_cp','nad_central_cp'].includes(obs.id)&&recording.hqReports.size)return obs.name+' · National air picture';
  const shared={watch:'Local sightings',radar:'Local returns from this set',army:'Shared ground staff picture',formation:'Formation reports',regiment:'Formation reports and own state',
    desk:'Reports held at this post',station:'Local observations',pilot:'Aircrew picture',defence:'Defence observations'};
  const reports=log.tracks.some(o=>o.states[0][1]<=now);
  const basis=reports?shared[obs.type]||'Unit observations':
    obs.type==='desk'?'No map reports held':obs.type==='army'?'No staff returns yet':'Self only · no reports at this time';
  return obs.name+' · '+basis;
}
function changeView(id,field=false){
  if(!recording)return;
  $('chooseView').close();pause();clearSelection();pinAsset('');previousView=null;
  $('tip').hidden=$('filters').hidden=true;
  perspective=id;pictureLimit=-1;followEye=false;
  const obs=recording.observers.get(id), share=['formation','regiment'].includes(obs?.type);
  $('field').checked=recording.scene||field;
  $('fieldOption').hidden=recording.scene||!!obs&&!share;
  $('fieldOption').lastChild.nodeValue=share?'Army reports':'Local contacts';
  log=id?projection(id):recording;
  $('povName').textContent=obs?.name||(id?sideName(id):'Objective truth');
  $('perspective').classList.toggle('active',!!id);
  $('mode').hidden=!id;
  const self=sample(log.objects.get(id));
  $('trackEye').hidden=!obs||self?.[3]==null;
  if(obs&&self?.[3]!=null&&(Math.abs(self[3]-cx)*z>map.clientWidth*.45||Math.abs(self[4]-cy)*z>map.clientHeight*.42)){
    cx=self[3];cy=self[4];
  }
  $('basis').title=$('basis').textContent=id?modeCaption():'';
  matrix=[...new Set(log.events.map(e=>e[2]))].sort();
  if(log.changes.length&&!matrix.includes('contacts'))matrix.push('contacts');
  disabled.delete('log/contacts');
  document.querySelector('[data-tab="losses"]').hidden=!!id;
  document.querySelector('[data-tab="damage"]').hidden=!!id;
  syncPicture();paintViews();filterPanel();setTab('events');
}
function available(o){
  if(o.type==='watch')return recording.byObserver.get(o.id)?.some(t=>t.states[0][1]<=now);
  if(o.type==='army'||o.type==='desk')return now>=recording.m[6];
  if(o.vehicle)return false;
  const asset=recording.objects.get(o.id);
  return !!asset&&!!sample(asset);
}
function showObservers(){
  const q=$('observerQuery').value.trim().toLowerCase(), group=$('observerType').value;
  const box=$('observers');box.replaceChildren();
  const obs=[...recording.observers.values()].filter(o=>available(o)&&(!perspective||o.side===log.side)&&
     (group==='all'||o.type===group)&&(!q||[o.name,o.id,o.name.replaceAll('_',' '),o.parent,observerKinds[o.type],sideName(o.side)].join(' ').toLowerCase().includes(q)));
  const order=Object.keys(observerKinds);
  obs.sort((a,b)=>order.indexOf(a.type)-order.indexOf(b.type)||a.name.localeCompare(b.name));
  for(const o of obs){
    const b=button(box,'',()=>changeView(o.id),'row'+(perspective===o.id?' here':''));
    el('b',b,(o.type==='vehicle'?(o.sensor?'Launcher ':'Vehicle '):'')+o.name).style.color=color(o);
    el('small',b,sideName(o.side)+' · '+observerKinds[o.type]+' · '+o.id);
  }
  if(!obs.length)el('p',box,'No matching observers at this time.','muted');
  box.scrollTop=0;
}
$('perspective').onclick=()=>{
  if(!recording?.aware)return;
  pause();const sides=$('sides');sides.replaceChildren();
  for(const id of ['','own','enemy'])button(sides,id?sideName(id):'Objective truth',()=>changeView(id),perspective===id?'active':'');
  $('observerQuery').value='';
  const kinds=new Set([...recording.observers.values()].filter(o=>(!perspective||o.side===log.side)&&available(o)).map(o=>o.type));
  options('observerType',[['all','All observers'],...Object.entries(observerKinds).filter(([k])=>kinds.has(k))],'all');
  $('viewHint').textContent=perspective?'Observers on this side at the cursor. Return to objective truth to browse both sides.':
    'Choose a side or find an observer at the current time.';
  showObservers();$('chooseView').showModal();$('observerQuery').focus();
};
$('observerQuery').oninput=$('observerType').onchange=showObservers;
$('closeView').onclick=()=>$('chooseView').close();
$('trackEye').onclick=()=>{follow=false;followEye=!followEye;drawMap()};
$('truth').onclick=()=>changeView('');
$('field').onchange=()=>changeView(perspective,$('field').checked);


function ageText(ms){
  const s=Math.max(0,Math.floor(ms/1000));
  return s>=3600?Math.floor(s/3600)+' h '+Math.floor(s%3600/60)+' min':s>=60?Math.floor(s/60)+' min '+s%60+' s':s+' s';
}
function supportingSources(s){
  const line=s[8]?.match(/^Presence corroborated by (.+)$/m);
  return line?line[1].split(', '):[];
}
function plotDetails(box,s){
  const a=s[11], desk=a[17]==='desk';
  const source=recording.observers.get(a[18])?.name;
  const who=source&&!a[8].startsWith(source)?source+' · '+a[8]:a[8];
  const seen=a[10]==='Prior'?'Prior assessment':'Observed '+clock(a[9])+' · '+ageText(now-a[9])+' ago';
  const where=a[17]==='staff'?'Staff':desk?'Post':'Local';
  let text=where+' · '+who+'\n'+seen;
  if(sensorName(a[19]))swatch(box,a[19],false);
  if(s[12]!==a[9]||away(s))text+='\n'+(away(s)?'Contact lost':a[17]==='local'?'On plot':'Received')+' '+clock(s[12]);
  if(!away(s)&&a[10]==='Confidence update')text+='\nCorroborated '+clock(a[1]);
  if(a[15]>=0)text+='\nConfidence '+(a[15]/10).toFixed(1)+'%';
  if(a[14]>=0){
    const visual=a[19]==='eye'&&a[16].startsWith('Visual · ')||a[10]==='Visual report';
    text+=(a[15]>=0?' · ':'\n')+(visual?'Grid ':'σ ')+a[14].toLocaleString()+' m';
  }
  el('div',box,text,'observed');
  const sources=supportingSources(s);
  if(sources.length>2){
    const list=el('details',box,null,'observed');
    el('summary',list,'Presence corroborated by '+sources.length+' sources');
    for(const id of sources)el('div',list,recording.observers.get(id)?.name||id);
  }
}
function assetAwareness(box,o,s){
  if(!recording?.aware||!o||!s)return;
  if(o.plot){
    plotDetails(box,s);
    const a=s[11];
    if(a[17]==='staff'&&['Warning report','Confidence update'].includes(a[10])&&a[18]&&a[18]!==perspective&&recording.observers.has(a[18]))
      button(box,'View national air picture',()=>changeView(a[18]),'look');
    if(a[10]==='Own return'&&a[6]===log.side&&recording.observers.has(a[4]))
      button(box,'◉  View from here',()=>changeView(a[4]),'look');
    return;
  }
  const obs=recording.observers.get(o.id);
  if(obs&&o.id!==perspective&&(o.layer!=='equipment'||obs.type==='radar')){
    const b=button(box,'◉  View from here',()=>changeView(o.id),'look');
    b.title=obs.name;
  }
  sensorReadout(box,o);
  if(perspective)return;
  const series=recording.bySubject.get(o.id)||[], n=upper(series,now);
  const known=new Map();
  for(const plot of recording.assessments.get(o.id)||[]){
    const at=sample(plot);
    if(!at||away(at)||at[6]==='Own return')continue;
    const a=at[11];
    const status=a[10]==='Prior'?'pre-war assessment':a[10]==='Raid report'?'raid report':a[10].toLowerCase();
    const line=sideName(a[2])+' · '+status+' · '+a[8]+
      (a[19]&&a[8].endsWith('fighter picture')?' · '+sensorName(a[19]):'')+(a[15]>=0?' · '+(a[15]/10).toFixed(1)+'% confidence':'');
    known.set(line,plot);
  }
  if(known.size){
    const list=el('div',box,null,'observed');
    for(const [line,plot] of [...known].slice(0,3)){
      const row=el('div',list);
      const method=sample(plot)[11][19];
      if(sensorName(method))swatch(row,method,true);
      row.append(line+' ');
      const to=plot.scope==='local'&&recording.observers.has(plot.observer)?plot.observer:plot.viewer;
      button(row,'See plot',()=>{
        changeView(to,plot.scope==='local'&&to===plot.viewer);
        if(log.objects.has(plot.id))inspect(plot.id,null,false);
      });
    }
    if(known.size>3)el('small',list,'+'+(known.size-3)+' other observations');
  }
  if(n){
    const latest=series[n-1];
    const summary=el('details',box,null,'observed');
    el('summary',summary,clock(latest[1])+' · '+latest[4].split(' · ')[0]+' · '+latest[5].split(' · ')[0]);
    for(const e of series.slice(Math.max(0,n-6),n).reverse()){
      button(summary,clock(e[1])+' · '+e[4].split(' · ')[0],()=>showEvent(e));
      el('div',summary,e[5].split('\n')[0]);
    }
    el('small',summary,n+' changes through this time');
  }else if(!known.size&&!recording.sensorOwners.has(obs?.sensor||o.id)){
    el('div',box,'No recorded reports about this asset yet.','observed');
  }
}
function plotRing(c,o,s,x,y,chosen){
  if(!recording?.aware||!isOn('outlines'))return;
  const last=recording.bySubject.get(o.id);
  const change=last?.[upper(last,now)-1];
  const age=now-(o.plot?s[12]:change?.[1]??-Infinity);
  const recent=age<(log.scene?3500:60000);
  if(o.id===perspective){
    c.save();c.strokeStyle='#fafbd7';c.lineWidth=1.5;c.beginPath();c.arc(x,y,13,0,Math.PI*2);c.stroke();c.restore();return;
  }
  if(!o.plot&&(!recent||perspective))return;
  if(o.plot&&!chosen&&!recent&&s[11][17]!=='local')return;
  c.save();
  if(o.plot&&s[11][14]>0&&chosen){
    c.strokeStyle='#adc9d085';c.setLineDash([4,4]);
    c.beginPath();c.arc(x,y,Math.min(16000,z*s[11][14]),0,2*Math.PI);c.stroke();
  }
  c.setLineDash(recent?[7,3]:[3,4]);
  c.lineWidth=1.25;c.strokeStyle=recent?'#c2e0edca':'#94adbf77';
  c.beginPath();c.arc(x,y,chosen?18:11,0,2*Math.PI);c.stroke();c.restore();
}


function drawContactLosses(c,X,Y){
  if(!knownView()||!isOn('outlines')||!isOn('log/contacts'))return;
  const fade=log.scene?3000:45000;
  for(const o of log.tracks){
    if(!visible(o))continue;
    const s=sample(o);
    if(!away(s)||s[3]==null||now-s[1]>=fade)continue;
    const x=X(s[3]),y=Y(s[4]);
    c.save();c.globalAlpha=1-(now-s[1])/fade;
    c.strokeStyle='#a1b5c2';c.setLineDash([3,3]);
    c.beginPath();c.arc(x,y,9,0,Math.PI*2);c.stroke();
    c.fillStyle='#b0c6d4';c.font='11px "Segoe UI", sans-serif';
    if(isOn('names'))c.fillText('Contact lost',x+12,y+3);
    c.restore();
  }
}
