// node tools/review/fleet.cjs viewer.html
// Fixture order: two visual campaigns, two signals campaigns, two continuous campaigns, two live sessions and two legacy strategic campaigns.
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const assert=require('node:assert/strict');
(async()=>{
 const b=await chromium.launch({channel:'chrome',headless:true});
 try{
 const p=await b.newPage({viewport:{width:1500,height:900}});
 const errors=[];
 p.on('pageerror',e=>errors.push(e.message));
 await p.goto(pathToFileURL(process.argv[2]).href);
 for(let i=0;i<10;i++){
 if(i)await p.selectOption('#runs',String(i));
 await p.waitForFunction(i=>$('intro').hidden&&log.index===i,i);
 if(i<8)assert(await p.evaluate(()=>selected.startsWith('tail/')&&follow&&sample(log.objects.get(selected))[6]==='CAP'));
 if(i>=8)assert(await p.evaluate(()=>follow&&sample(log.objects.get(selected))[6]==='Intercept'));
 if(i<2){
   for(const role of ['Pilot sightings','Ground sightings','Voice intercepts','Missed calls','No visual ID']){
     await p.selectOption('#ownRole',role);
     await p.click('#ownFlight');
     assert(await p.evaluate(role=>{
       const e=focusEvent;
       if(e.visualRole)return role===e.visualRole&&selected===e[6]&&now===e[1];
       if(dutyRole(e)!==role)return false;
       if(role==='No visual ID')return e[5].includes('armed')&&selected.startsWith('tail/');
       if(role==='Voice intercepts'){
         const listener=e[11][2][0];
         return projection(listener).publicEvents.some(m=>m[1]===e[1]&&m[5]===e[5]&&!m[6]&&m[7]===null&&!m[11])&&
           !projection(e[3]).publicEvents.some(m=>m[2]==='intercepts'&&m[1]===e[1]);
       }
       return !projection(e[6]).publicEvents.some(m=>m[1]===e[1]&&m[4].startsWith('Received')&&m[5].includes(e[5]));
     },role),role);
   }
 }
 if(i<4){
   await p.selectOption('#ownRole','Ground control');
   await p.click('#ownFlight');
   assert(await p.evaluate(()=>{
     const e=focusEvent;
     if(!e.radarReport||e.radarReport[1]>=e[1]||dutyRole(e)!=='Ground control'||!e[6].startsWith('tail/'))return false;
     const pilot=projection(e[6]);
     return pilot.publicEvents.some(m=>m[1]===e[1]&&m[4]==='Received · '+e[4]&&!m[11]&&m[7]===null)&&
       pilot.tracks.some(t=>t.states.some(s=>s[1]===e[1]&&s[11][10]==='Vector received'&&s[11][9]<e[1]))&&
       !projection('enemy').publicEvents.some(m=>m[2]==='radio'&&m[5].includes(e[5]));
   }));
 }
 if(i<6){
   for(const role of ['CAS','CAS pass','Vector','Intercept']){
     await p.selectOption('#ownRole',role);
     await p.click('#ownFlight');
     assert(await p.evaluate(role=>follow&&selected.startsWith('tail/')&&dutyRole(focusEvent)===role,role));
   }
   await p.selectOption('#ownRole','all');
 }
 await p.click('#ownFlight');
 const result=await p.evaluate(()=>{
   const obj=log.objects.get(selected);
   for(const tail of log.objects.values()){
     if(tail.layer!=='fleet')continue;
     const loss=tail.states.findIndex(v=>v[6]==='Lost');
     if(loss>=0&&loss!==tail.states.length-1)throw Error('Track survives loss '+tail.id);
   }
   const s=obj.states.find((s,i,a)=>s[10]&&(s[5]>500||s[6]==='Ferry'||s[8].includes('Strategic estimate'))&&a[i+1]?.[10]&&a[i+1][1]>s[1]&&
      Math.hypot(a[i+1][3]-s[3],a[i+1][4]-s[4])>1);
   if(!s)return [selected,now,false];
   const t=(s[1]+obj.states[obj.states.indexOf(s)+1][1])/2;
   seek(t);
   return [selected,now,hits.some(hit=>hit.o.id===selected),sample(obj)[6],sample(obj)[5],ownFlightEvents().length];
 });
 console.log(result);assert(result[0].startsWith('tail/'));assert(result[2]);
 }
 await p.selectOption('#runs','10');
 await p.waitForFunction(()=>$('intro').hidden&&log.index===10,null,{timeout:60000});
 const release=await p.evaluate(()=>{
   const strike=log.events.find(e=>e[2]==='missiles'&&e[4].includes('fab250')&&e[5]==='soltvar_airbase-1/1'&&e[1]===62505600);
   if(!strike)return null;
   seek(strike[1]);
   inspect('tail/109');
   const s=sample(log.objects.get(selected));
   return [s[6],s[8].split(' · ')[0],Math.hypot(s[3]-strike[7],s[4]-strike[8])];
 });
 console.log('CAS release',release);
 assert(release&&release[0]==='Support'&&release[1]==='soltvar_airbase-1/1'&&release[2]<300);
 assert.deepEqual(errors,[]);
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
