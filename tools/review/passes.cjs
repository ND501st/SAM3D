// node tools/review/passes.cjs <Pass Review.html> [bookmarks.txt]
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const fs=require('node:fs');
(async()=>{
 const browser=await chromium.launch({channel:'chrome',headless:true});
 try{
 const page=await browser.newPage({viewport:{width:1500,height:900}});
 await page.goto(pathToFileURL(process.argv[2]).href,{timeout:120000});
 const result=['Track continuity and individual releases\nPaste a PCR1 code into the review to jump to that moment. Use Objective truth to inspect both sides.\n'];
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

    for(const e of [log.events.find(e=>e[4]==='Air identity'&&e[5].includes('Continuous track')),log.events.find(e=>e[10]==='AAM'&&e[4].endsWith(' · fired')&&e[3]==='raid/13/4/member/1'),log.events.find(e=>e[10]==='AAM'&&e[4].endsWith(' · fired')&&e[3].startsWith('tail/'))])if(e)await jump(e[1],e[3],e[4]+' · '+e[5].split('\n')[0]);
    const declaration=log.events.find(e=>e[4]==='Air identity'&&e[5].includes('GCI declaration · local track correlated'));
    if(declaration)await jump(declaration[1],declaration[3],declaration[5]);
    const drops=log.events.filter(e=>e[4]==='Release decision');
    for(const e of log.events.filter(e=>e[4]==='Pass cancelled'&&e[5]==='Lost before release')){
      if(log.events.some(a=>a[3]===e[3]&&a[1]>=e[1]&&a[4].startsWith('Release · ')))
        throw Error('Release after loss '+e[3]);
      await jump(e[1],e[3],e[5]);
      const cause=()=>document.querySelector('.selectedTail .lossCause')?.textContent;
      if(!cause())throw Error('Missing loss attribution '+e[3]);
      seek(e[1]-1,true);refresh();
      if(cause())throw Error('Future loss '+e[3]);
    }
    for(const e of drops){
      const release=log.events.find(a=>a[3]===e[3]&&a[1]===e[1]&&a[4].startsWith('Release · '));
      const impact=log.events.find(a=>a[3]===e[3]&&a[1]>=e[1]&&/^(Hit|Miss|No effect) · /.test(a[4]));
      if(!release||!impact)throw Error('Incomplete delivery '+e[3]);
    }
    for(const e of [...drops.filter(e=>e[3].startsWith('raid/13/1/')),log.events.find(e=>e[4]==='Pass cancelled'&&e[5]!=='Lost before release')]){
      if(!e)continue;
      await jump(e[1],e[3],e[4]+' · '+e[5]);
      const card=()=>[...document.querySelectorAll('.selectedTail .fireDecision')].some(n=>n.textContent.includes(e[5]));
      if(!card())throw Error('Missing decision '+e[3]);
      seek(e[1]-1,true);refresh();
      if(card())throw Error('Future decision '+e[3]);
    }
    return examples;
  });
  for(const [label,code] of pairs){console.log(label);result.push(label+'\n'+code+'\n')}
 }
 if(errors.length)throw Error(errors.join());
 if(process.argv[3])fs.writeFileSync(process.argv[3],result.join('\n'));
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
