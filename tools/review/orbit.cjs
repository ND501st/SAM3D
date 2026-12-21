// node tools/review/orbit.cjs <Orbit Review.html> [bookmarks.txt]
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const fs=require('node:fs');
(async()=>{
 const browser=await chromium.launch({channel:'chrome',headless:true});
 try{
 const page=await browser.newPage({viewport:{width:1500,height:900}});
 await page.goto(pathToFileURL(process.argv[2]).href,{timeout:120000});
 const result=['Air stations and recovery\nPaste a PCR1 code into the review to jump to that moment. Use Objective truth to inspect both sides.\n'];
 const errors=[];
 page.on('pageerror',e=>{errors.push(e.message);console.log(e.stack)});
 const librarySize=await page.evaluate(()=>library.length);
 for(let i=0;i<librarySize;i++){
  if(i)await page.selectOption('#runs',String(i));
  await page.waitForFunction(i=>$('intro').hidden&&log.index===i,i,{timeout:120000});
  const pairs=await page.evaluate(async()=>{
    pause();const examples=[];
    const jump=async (when,id,label)=>{
      seek(when,true);inspect(id);follow=true;z=Math.max(fitZoom,.007);
      span=300000;left=when-30000;refresh();
      const code=viewCode(),side=perspective;await restoreCode(code);
      if(selected!==id||now!==when||perspective!==side)throw Error('Restore failed '+label);
      examples.push([library[recording.index][0]+'   '+clock(when)+'   '+name(id)+'   '+label,code]);
    };

    const radarEvents=log.events.filter(e=>e[4]==='Radar status');
    const mode=id=>{
      const o=log.objects.get(id);
      return radarModeAt(o,sample(o));
    };
    for(const state of ['Search','Standby','Guidance']){
      const event=radarEvents.find(e=>e[5].startsWith(state+' · ')&&e[1]+1000<log.end&&e[9]>100);
      if(!event)throw Error('Missing radar test case '+state);
      const id=event[3],t=event[1];
      const expected=state==='Standby'?undefined:state;
      seek(t,true);
      if(mode(id)!==expected)throw Error('Radar mode '+state+' at '+t+' '+id+' got '+mode(id));
      if(state==='Guidance'){
        await jump(t,id,'Radar · missile guidance');
        const o=log.objects.get(id);
        if(o.slot&&mode(o.parent)!==state)throw Error('Missing flight guidance icon');
        disabled.add('radarTx');
        if(mode(id))throw Error('Radar filter ignored');
        disabled.delete('radarTx');
        changeView('own');
        if(mode(id))throw Error('Objective radar state leaked');
        changeView('');
      }
      seek(t+1000,true);seek(t,true);
      if(mode(id)!==expected)throw Error('Stale transmitter on rewind');
    }
    const flights=log.events.filter(e=>e[2]==='sorties'&&e[3].startsWith('raid/')&&e[4].includes(' × '));
    for(const role of ['Standing CAP','Border probe','AWACS','ELINT','Tanker']){
      const e=flights.find(e=>e[4].startsWith(role+' ')&&e[1]+360000<log.end);
      if(e)await jump(e[1]+360000,e[3],role);
    }
    for(const action of ['Tanker transfer','Break off','Split and withdraw','Hold short','Cover wingman','RWR correlation']){
      const e=log.events.find(e=>e[4]===action);
      if(e)await jump(e[1],e[3],action);
    }
    const release=log.events.find(e=>e[2]==='weapons'&&e[4].startsWith('Release · '));
    if(release)await jump(release[1],release[3],release[4]);
    if(release){
      const group=release[3].split('/member/')[0];
      const outcomes=log.events.filter(e=>e[2]==='weapons'&&e[3].startsWith(group+'/member/')&&/^(Hit|Miss|No effect) · /.test(e[4]));
      if(outcomes.length){
        await jump(outcomes[0][1]-1,outcomes[0][3],'Weapons in flight');
        const cards=()=>[...document.querySelectorAll('.loadChips')].map(el=>el.textContent);
        const pending=cards();
        if(!document.querySelector('.loadChips')||!document.body.innerText.toLowerCase().includes('awaiting result'))throw Error('Missing release status');
        await jump(outcomes[0][1],outcomes[0][3],outcomes[0][4]);
        if(![...document.querySelectorAll('.loadChips')].some(el=>el.textContent.includes(outcomes[0][4])))throw Error('Missing result chip');
        const resolved=cards();
        seek(outcomes[0][1]-1,true);refresh();
        if(JSON.stringify(pending)!==JSON.stringify(cards()))throw Error('Stale result on rewind');
        seek(outcomes[0][1],true);refresh();
        if(JSON.stringify(resolved)!==JSON.stringify(cards()))throw Error('Outcome differed after forward seek');
      }
      if(outcomes.length)await jump(outcomes.at(-1)[1],group,'Flight results · '+outcomes.map(e=>e[4].split(' · ')[0]).join(', '));
    }
    const cm=log.events.find(e=>e[2]==='countermeasures'&&e[1]+8000<log.end&&log.objects.has(e[3]));
    if(cm){
      await jump(cm[1],cm[3],cm[4]);
      const unit=log.objects.get(cm[3]);
      if(!burstAt(unit))throw Error('No countermeasure at release');
      if(unit.slot&&!burstAt(log.objects.get(unit.parent)))throw Error('No burst on collapsed flight');
      seek(cm[1]-1,true);
      if(burstAt(unit)===cm)throw Error('Burst before release');
      seek(cm[1]+7100,true);
      if(burstAt(unit)===cm)throw Error('Burst failed to decay');
      seek(cm[1],true);
      changeView('own');
      if(burstAt(unit))throw Error('Objective burst leaked');
      changeView('');
    }
    if(examples.length<2)throw Error('No station examples');
    return examples;
  });
  for(const [label,code] of pairs){console.log(label);result.push(label+'\n'+code+'\n')}
 }
 if(errors.length)throw Error(errors.join());
 if(process.argv[3])fs.writeFileSync(process.argv[3],result.join('\n'));
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
