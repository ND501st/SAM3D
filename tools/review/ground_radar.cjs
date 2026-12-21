// node tools/review/ground_radar.cjs <Radar Review.html> [bookmarks.txt]
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const fs=require('node:fs');
(async()=>{
 const browser=await chromium.launch({channel:'chrome',headless:true});
 try{
 const page=await browser.newPage({viewport:{width:1500,height:900}});
 await page.goto(pathToFileURL(process.argv[2]).href,{timeout:120000});
 const result=['Ground radar emissions\nPaste a PCR1 code into the review to jump to that moment. Use Objective truth to inspect both sides.\n'];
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

    if(log.objects.get('raid/13/4/member/1')?.name.includes('623 53-1')){
      const id='raid/13/4/member/1';
      for(const [t,expected] of [[5256574,'Held fire'],[5284000,'R24R · fired'],[5286000,'Launch G exceeded'],[5434000,'lethal'],[5256574,'Held fire']]){
        seek(t,true);inspect(id);refresh();
        const label=[...document.querySelectorAll('.selectedTail .fireDecision')].map(el=>el.textContent).join(' ');
        if(!label?.includes(expected))throw Error('Fire decision at '+t+' '+label);
      }
    }
    const ground=log.events.filter(e=>e[4]==='Ground radar status');
    const mode=id=>{
      const o=log.objects.get(id);
      return groundRadarAt(o,sample(o));
    };
    seek(10000,true);
    const exterior=[...log.objects.values()].find(o=>o.id.includes('_watch_')&&o.side==='enemy');
    if(!exterior||mode(exterior.id)!=='Search')throw Error('Exterior area watch');
    for(const state of ['Search','Track','Standby']){
      const e=ground.find(e=>e[5].startsWith(state+' · ')&&
        (state==='Search'?e[3].includes('/p18/'):state==='Standby'?e[1]>5000:true));
      if(!e&&state==='Track')continue;
      if(!e)throw Error('Missing '+state);
      const t=e[1],id=e[3],parent=log.objects.get(id).parent;
      await jump(t,id,'Radar · '+state);
      const expected=state==='Standby'?undefined:state;
      if(mode(id)!==expected)throw Error('Unexpected radar '+state+' '+id+' '+mode(id));
      if(expected&&!mode(parent))throw Error('Missing site summary '+parent);
      disabled.add('groundTx');
      if(mode(id))throw Error('Radar filter ignored');
      disabled.delete('groundTx');
      seek(t+2000,true);seek(t,true);
      if(mode(id)!==expected)throw Error('Stale state on rewind');
      changeView('own');
      if(mode(id))throw Error('Objective status leaked');
      changeView('');
    }
    for(const e of log.events.filter(e=>e[4]==='ARM launch range').slice(0,6))
      await jump(e[1],e[3],e[5]);
    return examples;
  });
  for(const [label,code] of pairs){console.log(label);result.push(label+'\n'+code+'\n')}
 }
 if(errors.length)throw Error(errors.join());
 if(process.argv[3])fs.writeFileSync(process.argv[3],result.join('\n'));
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
