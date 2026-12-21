// node tools/review/radar.cjs <bundled viewer>
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
(async()=>{
 const b=await chromium.launch({channel:'chrome',headless:true});
 try{
   const p=await b.newPage({viewport:{width:1500,height:900}});
   const errors=[];
   p.on('pageerror',e=>{errors.push(e.message);console.error(e.stack)});
   p.on('console',msg=>{if(msg.type()==='error')console.error(msg.text())});
   await p.goto(pathToFileURL(process.argv[2]).href,{timeout:120000});
   const n=await p.evaluate(()=>library.length);
   for(let i=0;i<n;i++){
     if(i)await p.selectOption('#runs',String(i));
     await p.waitForFunction(i=>$('intro').hidden&&log.index===i,i,{timeout:120000});
     console.log(await p.evaluate(()=>{
       pause();
       const run=library[recording.index][0];
       const hold=()=>$('summary').querySelector('.gciStatus')?.textContent;
       if(recording.fingerprint==='d1efaf23'){
         seek(5170020,true);inspect('tail/7',null,false);drawMap();
         if(!hold()?.includes('Release received'))throw Error('Raven release missing');
         seek(5169999,true);
         if(!hold()?.includes('Routine vectors held'))throw Error('Future release leaked');
         changeView('own');
         if(hold())throw Error('Controller knowledge leaked into staff view');
         changeView('');
       }
       if(recording.fingerprint==='57400476'){
         seek(12483085,true);inspect('raid/22/2/member/1',null,false);drawMap();
         if($('summary').querySelector('.airIdentity'))throw Error('Invented legacy identity');
       }
       if(run.startsWith('tactical-')){
         const station=recording.observers.get(selected);
         const origin=selected;
         if(station?.type!=='radar')throw Error('Missing tactical opening '+origin);
         drawMap();
         if(!sensorLines.some(l=>l.focus&&l.k==='track'))throw Error('No tactical track at '+origin+' '+now);
         if(recording.hqReports.size){
           const pair=[...recording.hqReports].find(([id,rows])=>id.includes('/p18/')&&rows.some(a=>['javor_cp','nad_central_cp'].includes(a[18])));
           if(!pair)throw Error('No P-18 receipt at HQ');
           const [set,rows]=pair;
           const a=rows.find(r=>['javor_cp','nad_central_cp'].includes(r[18])),plot='plot/'+a[3];
           const sector=recording.radarReports.get(set).find(r=>r[4]===a[4]&&r[9]===a[9]);
           if(!sector||sector[1]>=a[1])throw Error('Wrong sector delay');
           const saved=now;
           seek(a[1],true);inspect(set,null,false);drawMap();
           const receipt=[...$('summary').querySelectorAll('button')].find(b=>b.textContent.includes('Last HQ receipt'));
           if(!receipt)throw Error('No HQ receipt shortcut');
           receipt.click();
           if(perspective!==a[18]||selected!==plot||now!==a[1])throw Error('Wrong HQ receipt');
           changeView('own');seek(a[1],true);
           if(!sample(log.objects.get(plot))||log.objects.has('plot/'+sector[3]))throw Error('Staff projection');
           changeView(a[18]);seek(a[1],true);
           if(!sample(log.objects.get(plot)))throw Error('Missing national plot');
           inspect(plot,null,false);drawMap();
           changeView(sector[18]);
           if(log.objects.has(plot)||!sample(log.objects.get('plot/'+sector[3])))throw Error('Sector isolation');
           changeView('own');
           if(/heading /i.test(a[16])){
             const heard=log.tracks.flatMap(t=>t.states).filter(s=>!away(s)&&s[11][5]==='air');
             const known=heard.find(s=>/heading \d{3}°/i.test(s[11][16]));
             const unknown=heard.find(s=>/heading unknown/i.test(s[11][16]));
             if(!known||known.reportedCourse!==Number(known[11][16].match(/heading (\d{3})°/i)[1])||
                !unknown||unknown.reportedCourse!==null)throw Error('Incorrect reported headings');
             seek(known[1],true);inspect(known[2],null,false);drawMap();
           }
           const ground=log.tracks.filter(t=>t.scope==='staff'&&t.states.some(s=>s[11][16].includes('Single ground source')));
           if(ground.length){
             const update=log.tracks.flatMap(t=>t.states).find(s=>!away(s)&&s[11][10]==='Confidence update');
             if(!update)throw Error('No independent evidence reached HQ');
             seek(update[1],true);inspect(update[2]);drawMap();
             const info=$('summary').textContent;
             if(!info.includes('Presence corroborated by')||!info.includes('Confidence '+(update[11][15]/10).toFixed(1)+'%'))
               throw Error('Missing source or confidence in inspector');
             if(update[12]>=update[1])throw Error('Corroboration refreshed the original receipt');
           }
           changeView('');seek(saved,true);inspect(origin,null,false);
         }
         const firing=log.events.filter(e=>e[10]==='SAM'&&e[4].includes('SAM round'));
         const arms=log.events.filter(e=>e[10]==='ARM'&&e[4].includes('anti-radar'));
         for(const e of firing.concat(arms)){
           const id=e[10]==='ARM'?e[6]:e[3];
           if(!recording.mountActions.get(id)?.includes(e))throw Error('Unlinked mount '+id);
         }
         const rounds=firing.filter(e=>e[12]?.[9]?.startsWith('surface/'));
         for(const e of rounds){
           const path=e.path;
           if(path?.finish&&path.points)continue;
           // A round can be airborne at the recording boundary, including a launch on the last tick.
           const last=path?.points?.at(-1)?.slice(3,6)??e.slice(7,10);
           if(!path?.truncated||path.finish||path.stop!==log.end||e[12][8]<=log.end||
               !last.every((v,i)=>weaponShape(path,log.end).at(-1)[i]===v))
             throw Error('Incomplete surface track '+e[12][9]);
         }
         for(const e of arms.filter(e=>e[12]?.[9]?.startsWith('arm/'))){
           const path=e.path;
           if(!path?.finish||!path.points?.length||path.stop<=path.start)throw Error('Incomplete seeker path '+e[12][9]);
           if(weaponShape(path,path.stop).length<3)throw Error('Missing seeker samples');
         }
         if(rounds.length){
           const order=log.events.find(e=>e[4]==='Projected intercept');
           if(!order||!recording.vectorOrders.get(order[3])?.includes(order))throw Error('Missing projected vector');
           seek(order[1],true);inspect(order[3],order,false);drawMap();
         }
         const advice=log.events.find(e=>e[3].startsWith('tail/')&&e[4]==='Monitor'&&
             e[5].includes('Sighting only · maintain assigned course')&&
             !recording.vectorOrders.get(e[3])?.some(o=>o[1]===e[1]));
         if(advice){
           seek(advice[1],true);inspect(advice[3],null,false);drawMap();
           const label=()=>$('summary').querySelector('.flightAdvice');
           if(!label()||recording.vectorOrders.get(advice[3])?.includes(advice))throw Error('Advisory mixed with order');
           changeView('own');
           if(label())throw Error('Objective pilot note leaked');
           changeView('');
         }
         const identity=log.events.find(e=>e[4]==='Air identity'&&e[3].startsWith('tail/'));
         if(identity){
           const card=()=>$('summary').querySelector('.airIdentity')?.textContent;
           seek(identity[1],true);inspect(identity[3],null,false);drawMap();
           const before=card();
           if(!before?.includes(identity[5].split(' · ')[1]))throw Error('Missing pilot ID');
           seek(identity[1]-1,true);drawMap();
           if(card())throw Error('Future identity');
           seek(identity[1],true);drawMap();
           if(card()!==before)throw Error('Identity changed on scrub');
           changeView('own');
           if(card())throw Error('Objective ID leaked');
           changeView('');
         }
         const search=log.events.find(e=>e[4]==='Pilot · Contact lost'&&e[3].startsWith('tail/'));
         if(search){
           seek(search[1],true);inspect(search[3],null,false);drawMap();
           if(!hold()?.includes('Routine vectors held')||
              $('summary').querySelector('.pilotState')?.dataset.state!=='Reacquiring')
             throw Error('Controller released a continuing search');
         }
         const screen=log.events.find(e=>e[4]==='Screen package' && recording.airStores?.has(e[3]));
         if(screen){
           seek(screen[1],true);inspect(screen[3],screen,false);drawMap();
           const info=$('summary').querySelector('.readiness');
           if(!info?.textContent.includes('Air weapons')||!info.textContent.includes('Screen package'))
             throw Error('Missing escort inventory or decision '+screen[3]);
         }
         const choice=log.events.find(e=>e[4]==='Fighter manoeuvre' && recording.airStores?.has(e[3]));
         if(choice){
           seek(choice[1],true);inspect(choice[3],choice,false);drawMap();
           if(!$('summary').querySelector('.readiness')?.textContent.includes(choice[5]))
             throw Error('Missing fighter decision '+choice[3]);
         }
         if(recording.airEmissions?.size){
           const pair=[...recording.airEmissions.values()].find(series=>series[0][4]==='Silent intercept'&&
             series[1]?.[4]==='Resume radar search'&&series[1][1]-series[0][1]>2000);
           if(!pair)throw Error('No completed silent approach');
           const [start,end]=pair;
           const mode=()=>$('summary').querySelector('.emissionMode')?.textContent;
           seek(start[1]+1000,true);inspect(start[3],null,false);drawMap();
           if(!mode()?.includes('Radar standby'))throw Error('No standby indicator '+start[3]);
           seek(start[1]-1,true);
           if(mode()?.includes('Radar standby'))throw Error('Future silent intercept leaked');
           seek(end[1],true);
           if(!mode()?.includes('Radar search'))throw Error('Missing return to search');
           if(recording.airRadar?.size){
             const handoff=log.events.find(e=>e[4]==='Controller handoff'&&name(e[3]).includes('bis-L'));
             if(handoff){
               seek(handoff[1],true);inspect(handoff[3],null,false);drawMap();
               if(!mode()?.includes('Radar standby · RP-22')||!$('summary').textContent.includes('Lazur fitted')||
                  !$('summary').textContent.includes(handoff[5].split(' · ')[0]))throw Error('Missing bis-L handoff');
             }
             const row=log.events.find(e=>e[4]==='Radar status'&&e[5].startsWith('Search')&&
               e[3].startsWith('tail/')&&!recording.airRadar.get(e[3]).some(t=>t[1]>e[1]&&t[1]<=e[1]+45000));
             if(!row)throw Error('No sustained radar search');
             seek(row[1]+45000,true);inspect(row[3],null,false);drawMap();
             if(!mode()?.includes('Radar search'))throw Error('Expired radar state '+row[3]);
           }else if(recording.fingerprint==='46dab250'){
             seek(20151111,true);inspect('tail/8',null,false);drawMap();
             if(!mode()?.includes('Radar search · last order'))throw Error('Legacy search order expired');
           }
           changeView('own');
           if(mode())throw Error('Objective radar intent in faction view');
           changeView('');
         }
         if(recording.pilotStates?.size){
           const drones=[...recording.objects.values()].filter(o=>o.slot&&o.name.endsWith(' · bqm74'));
           for(const drone of drones){
             if(recording.pilotStates.has(drone.id)||recording.activity.get(drone.id)?.some(e=>isAirCall(e)))
               throw Error('Uncrewed decoy using a radio '+drone.id);
           }
           const call=log.events.find(e=>e[2]==='radio'&&e[4].startsWith('Pilot · ')&&
             e[3].includes('/member/')&&recording.observers.has(e[6])&&e[6].startsWith('post/'));
           if(!call)throw Error('No airborne pilot uplink');
           seek(call[1],true);inspect(call[3],null,false);drawMap();
           const pilot=recording.objects.get(call[3]);
           const decision=pilotAt(pilot);
           const panel=()=>$('summary').querySelector('.pilotState');
           if(!decision||!panel()?.textContent.includes(call[4]))throw Error('Pilot radio missing '+call[3]);
           panel().open=true;
           seek(call[1]-1,true);
           if(panel()?.textContent.includes(call[4]))throw Error('Pilot call shown before it happened');
           seek(call[1],true);
           if(!panel()?.open)throw Error('Pilot fold lost during replay');
           disabled.add('log/radio');seek(call[1]+1,true);
           if(panel()?.textContent.includes(call[4]))throw Error('Radio filter ignored');
           disabled.delete('log/radio');
           changeView(call[6]);seek(call[1],true);
           if(pilotAt(pilot)||panel())throw Error('Objective decisions in controller picture');
           const copy=log.events.find(e=>e[1]===call[1]&&e[4]==='Received · '+call[4]);
           if(!copy||copy[7]!=null||copy[11])throw Error('Missing controller copy or precise coordinates leaked');
           const missed=recording.events.find(e=>e[6]===call[6]&&e[4].startsWith('No copy · Pilot · '));
           if(missed&&log.events.some(e=>e[1]===missed[1]&&e[5].includes(missed[3])&&
               e[4]==='Received · '+missed[4].slice(10)))throw Error('Unheard report in controller picture');
           changeView('');
           const smoke=log.events.find(e=>e[4]==='Pilot · Smoke in the air'&&e[6].includes('/member/'));
           if(smoke){
             seek(smoke[1],true);inspect(smoke[6],null,false);drawMap();
             const bearing=smoke[5].split(' · ')[0];
             if(!bearing.includes("o'clock")||!activities(log.objects.get(smoke[6])).includes(smoke))
               throw Error('Missing directional launch call');
             changeView(smoke[6]);
             const delivered=log.events.find(e=>e[1]===smoke[1]&&e[4]==='Received · '+smoke[4]&&e[5].includes(bearing));
             if(!delivered||delivered[7]!=null)throw Error('Missing addressed smoke call or coordinate leak');
             changeView('');
           }
           const drop=log.events.find(e=>e[4]==='Payload jettisoned'&&e[3].includes('/member/'));
           if(drop){
             seek(drop[1],true);inspect(drop[3],null,false);
             const empty=()=>$('summary').querySelector('.selectedTail')?.textContent.includes('Load jettisoned');
             if(!empty())throw Error('Dropped load still present');
             seek(drop[1]-1,true);
             if(empty())throw Error('Future jettison');
           }
         }
         if(recording.fingerprint==='02f5bf25'){
           const inspectAt=(id,t)=>{seek(t,true);inspect(id,null,false);drawMap()};
           const cards=()=>[...$('summary').querySelectorAll('.airCard')];
           const load=()=>cards()[0].querySelector('.loadChips')?.textContent;
           const wing='raid/19/3/member/2';
           inspectAt(wing,7871444);
           follow=false;cx=-54500;cy=50000;z=.0027;drawMap();
           for(const [from,to] of [[wing,'tail/42'],['tail/42',wing]]){
             if(!sensorLines.some(l=>l.directional&&l.focus&&l.source.id===from&&l.unit?.id===to))
               throw Error('Missing directional observation '+from+' to '+to);
           }
           inspectAt('raid/19/3/member/1',7871444);
           follow=false;cx=-54500;cy=50000;z=.0027;drawMap();
           const badge=sensorBadges.find(b=>b.line.source.id==='rc_hradec/p18/1');
           if(!badge||nearRadarBadge(badge.x,badge.y)?.o.id!==badge.line.source.id)
             throw Error('Hradec search return has no clickable badge');
           disabled.add('sense/search');drawMap();
           if(sensorBadges.length||sensorLines.some(l=>l.k==='search'))throw Error('Hidden radar overlay');
           disabled.delete('sense/search');
           inspectAt('raid/19/2',7560000);
           if(cards().length!==2||!load().includes('AIM-9M ×3'))throw Error('Missing current load');
           cards().forEach((card,i)=>{
             const rows=recording.objects.get('raid/19/2/member/'+(i+1)).motion;
             const row=rows[upper(rows,now)-1];
             if(+card.querySelector('[role=meter]').getAttribute('aria-valuenow')!==Math.round(100*row[7]/row[8]))
               throw Error('Wrong aircraft fuel');
           });
           $('summary').querySelector('[data-fold=navigation]').open=true;
           seek(7559999,true);
           if(!load().includes('AIM-9M ×4')||!$('summary').querySelector('[data-fold=navigation]').open)throw Error('Rewind or fold');
           seek(7566000,true);
           if(!cards()[0].textContent.includes('Lost')||cards()[0].querySelector('[role=meter]'))throw Error('Lost aircraft still live');
           cards()[1].click();
           if(selected!=='raid/19/2/member/2')throw Error('Aircraft switch');
           inspectAt('tail/11',9270000);
           if(cards().length!==2||!load().includes('R-13M')||!$('summary').textContent.includes('Sortie 1'))throw Error('CAP pair');
           changeView('own');drawMap();
           if(cards().length)throw Error('Objective cards in awareness view');
           changeView('');
         }
         if(recording.fingerprint==='998f0820'){
           seek(7405728,true);inspect('tail/11',null,false);
           follow=false;cx=-129719.84;cy=48918.43;z=.01878593;fitZoom=.002254;drawMap();
           const id='raid/19/2', rendered=new Set(hits.map(h=>h.o?.id));
           if(rendered.has(id)||![1,2].every(n=>rendered.has(id+'/member/'+n)))
             throw Error('Coyote 21 hidden at tactical zoom');
           const group=sample(log.objects.get(id));
           if(Math.abs(group[4]-53359.74)>1)throw Error('Flight marker still on filed route');
         }
         changeView(origin);
         if(!log.sensors.length||log.sensors.some(t=>t.observer!==origin))throw Error('Mixed tactical returns');
         changeView('');
         return [run,origin,firing.length,arms.length];
       }
       if(!run.startsWith('radar-'))return run;
       const radar='rc_hradec/p18/1',other='rc_hradec/p14/1',finder='rc_hradec/prv11/1';
       if(!recording.observers.has(radar))throw Error('Missing P-18');
       if(run!=='radar-nato')return [run,recording.sensors.length];
       if(selected!==radar||now!==7729029)throw Error('Wrong start '+selected+' '+now);
       const returns=()=>sensorLines.filter(l=>l.focus&&l.unit?.id.startsWith('raid/19/1/member/'));
       for(const id of [radar,other,finder]){
         inspect(id,null,false);drawMap();
         if(returns().length!==2)throw Error('Wrong returns '+id+' '+returns().length);
         if(!$('summary').querySelector('.radarReturns'))throw Error('Missing radar details');
         const tracks=recording.sensorOwners.get(id);
         const target=tracks.find(t=>t.states[0][11][4]==='raid/19/1/member/1');
         const first=target.states[0][1];
         seek(first-1,true);
         if(sample(target))throw Error('Future plot');
         seek(7729029,true);
         changeView(id);
         inspect(id,null,false);drawMap();
         if(!log.sensors.length||log.sensors.some(t=>t.observer!==id))throw Error('Mixed sibling radars');
         if(log.objects.has('raid/19/1/member/1'))throw Error('Truth leak');
         changeView('');seek(7729029,true);
       }
       changeView('rc_hradec');
       const sources=new Set(log.sensors.map(t=>t.observer));
       for(const id of [radar,other,finder])if(!sources.has(id))throw Error('Missing child '+id);
       changeView('');
       return [run,'Hradec verified'];
     }));
   }
   if(errors.length)throw Error(errors.join('; '));
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
