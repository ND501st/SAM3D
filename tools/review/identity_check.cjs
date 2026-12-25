// node tools/review/identity_check.cjs <Identification.html> [bookmarks.txt]
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const fs=require('node:fs');
(async()=>{
 const browser=await chromium.launch({channel:'chrome',headless:true});
 try{
 const page=await browser.newPage({viewport:{width:1500,height:900}});
 await page.goto(pathToFileURL(process.argv[2]).href,{timeout:120000});
 const result=['Aircraft identification and contact history\nPaste a PCR1 code into the review to jump to that moment. Use Objective truth to inspect both sides.\n'];
 const errors=[];
 page.on('pageerror',e=>{errors.push(e.message);console.log(e.stack)});
 const librarySize=await page.evaluate(()=>library.length);
 for(let i=0;i<librarySize;i++){
  if(i)await page.selectOption('#runs',String(i));
  await page.waitForFunction(i=>$('intro').hidden&&log.index===i,i,{timeout:120000});
  const pairs=await page.evaluate(async()=>{
    const examples=[];
    pause();
    const events=log.events.filter(e=>e[4]==='Air identity');
    const linked=events.filter(e=>e[5].includes(' · Track '));
    const group=linked.find(e=>e[5].includes(' / group '));
    const protectedReturn=linked.find(e=>e[5].includes('Checking prior friendly')&&
      linked.some(f=>f[1]<e[1]&&f[1]>=e[1]-60000&&f[3]===e[3]&&f[5].startsWith(e[5].split(' · ')[0]+' · Friendly · ')));
    const afterSplit=linked.find(e=>e[5].includes(' / group ')&&linked.some(f=>f[3]===e[3]&&
      f[1]>e[1]&&f[1]-e[1]<20000&&f[5].startsWith(e[5].split(' · ')[0]+' · ')&&f[5].includes('reacquired')));
    const sameSide=linked.find(e=>e[5].includes('Unidentified in opposing airspace')&&
      e[3].startsWith('tail/')===e[5].startsWith('tail/'));
    for(const example of new Set([afterSplit,group,linked.find(e=>e[5].includes('reacquired')),linked.find(e=>e[5].includes('Unidentified in opposing airspace')),protectedReturn,sameSide])){
      if(!example)continue;
      seek(example[1],true);inspect(example[3]);refresh();
      const subject=example[5].split(' · ')[0];
      const button=document.querySelector('.airIdentity [data-contact="'+subject+'"]');
      if(!button?.nextElementSibling?.classList.contains('associationStatus'))throw Error('Missing local track '+example[5]);
      if((example===group||example===protectedReturn)&&button.nextElementSibling.dataset.phase!=='uncertain')throw Error('Missing hold');
      pinAsset(subject);follow=true;z=Math.max(fitZoom,.007);refresh();
      const code=viewCode();
      await restoreCode(code);
      if(now!==example[1]||selected!==example[3]||pinned!==subject)throw Error('Track bookmark');
      examples.push([library[recording.index][0]+'   '+clock(now)+'   '+name(selected)+'   '+example[5],code]);
    }
    const changes=events.filter(e=>e[5].endsWith(' · Cleared')||e[5].includes('Suspect'));
    let verified=false;
    for(const e of changes){
      seek(e[1],true);inspect(e[3]);refresh();
      const panel=document.querySelector('.airIdentity');
      const subject=e[5].split(' · ')[0];
      if(!panel||!panel.querySelector('[data-contact="'+subject+'"]'))continue;
      const past=[...panel.querySelectorAll('.identityHistory button')];
      if(past.some(b=>+b.dataset.stamp>=now))throw Error('Future assessment');
      if(!past.length)continue;
      const when=now,key=selected;
      pinAsset(subject);follow=true;z=Math.max(fitZoom,.007);
      span=300000;left=when-30000;refresh();
      const code=viewCode();await restoreCode(code);
      if(selected!==key||now!==when||pinned!==subject)throw Error('Identity bookmark');
      examples.push([library[recording.index][0]+'   '+clock(when)+'   '+name(key)+'   '+e[5],code]);
      seek(when-1,true);refresh();
      if([...document.querySelectorAll('.identityHistory button')].some(b=>+b.dataset.stamp>=when))
        throw Error('Future assessment on rewind');
      verified=true;break;
    }
    if(!verified)throw Error('No history rendered in '+library[recording.index][0]);
    return examples;
  });
  for(const [label,code] of pairs){console.log(label);result.push(label+'\n'+code+'\n')}
 }
 if(errors.length)throw Error(errors.join());
 if(process.argv[3])fs.writeFileSync(process.argv[3],result.join('\n'));
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
