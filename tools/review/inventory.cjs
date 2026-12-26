// node tools/review/inventory.cjs <inventory review.html> [bookmarks.txt]
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const fs=require('node:fs');
(async()=>{
 const browser=await chromium.launch({channel:'chrome',headless:true});
 try{
 const page=await browser.newPage({viewport:{width:1500,height:900}});
 await page.goto(pathToFileURL(process.argv[2]).href,{timeout:120000});
 const result=['Individual stores\nPaste a PCR1 code into the review to jump to that moment. Use Objective truth to inspect both sides.\n'];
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

    const chapter=!!library[recording.index][1].file;
    const inside=e=>e[1]>=log.m[6]&&e[1]<log.end;
    if(chapter&&log.m[6]>0){
      seek(log.m[6]-1000,true);
      if(now!==log.m[6]||matches.some(e=>e[1]<log.start))throw Error('History crossed the chapter boundary');
      for(const entries of recording.armLedger.values()){
        if(!upper(entries,now))throw Error('Missing opening inventory');
      }
    }
    const station=log.events.find(e=>e[4]==='ARM station fired'&&inside(e)&&e[1]>log.m[6]);
    if(station){
      const [id,weapon]=station[5].split(' · ');
      const shot=()=>document.querySelector('.selectedTail .loadChips [title^="ARM station '+id+' ·"]');
      await jump(station[1],station[3],'Station '+id+' · '+seekerLabel(weapon));
      if(!shot()?.classList.contains('spent')||!shot().title.includes(seekerNames[weapon]))throw Error('Incorrect station '+station);
      if(!document.querySelector('.armHistory button')||!document.querySelector('.armStock tr'))throw Error('Missing history or ledger');
      seek(station[1]-1,true);
      if(!shot()||shot().classList.contains('spent'))throw Error('Rewind did not restore station '+station);
      changeView('own');
      if(document.querySelector('.armStock,.armHistory'))throw Error('Opposing inventory visible');
      changeView('');
    }
    const manifests=log.events.filter(e=>e[4]==='Ground weapons remaining'&&e[3].startsWith('raid/')&&(!chapter||inside(e)));
    const first=manifests.find(e=>log.objects.get(e[3])?.states.length);
    if(!first&&chapter)return examples;
    if(!first)throw Error('Missing member stores');
    const cards=()=>[...$('summary').querySelectorAll('.airCard')].map(x=>x.textContent);
    await jump(first[1]+3000,first[3],'Initial stores');
    if(!cards().some(text=>text.includes('×')||text.includes('#1 ')))throw Error('Missing weapons '+first+' '+cards());
    const shot=log.events.find(e=>e[4]==='Emitter selected'&&inside(e));
    if(shot)await jump(shot[1],shot[3],shot[5]);
    const tiger=manifests.find(e=>e[3]==='raid/10/1/member/1'&&e[5].includes('agm45')&&e[5].includes('× 0'));
    if(tiger&&!recording.armLedger?.size){
      const key=tiger[3];
      await jump(tiger[1]+2000,key,'Tiger 20-1 · secondary pass');
      const check=()=>{
        const text=cards();
        if(!text[0]?.includes('SHRIKE ×0')||!text[0]?.includes('GBU-10 ×1')||
           !text[1]?.includes('SHRIKE ×2')||!text[1]?.includes('GBU-10 ×1'))throw Error('Incorrect rack '+text);
      };
      check();
      const home=log.events.find(e=>e[3]===key&&e[4]==='Return to base');
      if(!home)throw Error('No return');
      await jump(home[1],key,'Tiger 20-1 · empty, returning');
      if(!cards()[0].includes('GBU-10 ×0')||!cards()[1].includes('GBU-10 ×1'))throw Error('Mixed release state');
      const wing=key.slice(0,-1)+'2';
      const retained=log.events.find(e=>e[3]===wing&&e[4]==='Reassess'&&/^(Pass missed|No release)/.test(e[5]));
      if(!retained)throw Error('Missing retained load after missed pass');
      await jump(retained[1],wing,'Tiger 20-2 · missed pass, bomb retained');
      seek(tiger[1]-1,true);
      if(!cards()[0].includes('SHRIKE ×1'))throw Error('Rewind failed '+cards());
      seek(tiger[1]+2000,true);check();
    }
    const own=log.events.find(e=>e[4]==='Ground weapons remaining'&&e[3].startsWith('tail/')&&e[5].endsWith('× 1')&&inside(e));
    if(own){
      await jump(own[1]+5000,own[3],'Pannonian close support');
      if(!cards().some(t=>t.includes('CAS LOAD ×1')))throw Error('Missing CAS load '+cards());
    }
    changeView('own');
    if(log.objects.has(first[3]))throw Error('Opponent stores leaked');
    changeView('');
    return examples;
  });
  for(const [label,code] of pairs){console.log(label);result.push(label+'\n'+code+'\n')}
 }
 if(errors.length)throw Error(errors.join());
 if(process.argv[3])fs.writeFileSync(process.argv[3],result.join('\n'));
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
