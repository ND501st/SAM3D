// node tools/review/theatre.cjs <theatre review.html> [bookmarks.txt]
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const fs=require('node:fs');
(async()=>{
 const browser=await chromium.launch({channel:'chrome',headless:true});
 try{
 const page=await browser.newPage({viewport:{width:1500,height:900}});
 await page.goto(pathToFileURL(process.argv[2]).href,{timeout:120000});
 const result=['Theatre Review\nPaste a PCR1 code into the review to jump to that moment. Use Objective truth to inspect both sides.\n'];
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

    const outer=[...log.objects.values()].filter(o=>/^(nato|warsaw_pact)_(station|watch|battery)_/.test(o.id));
    if(outer.length!==10)throw Error('Exterior count '+outer.length);
    if(!selected?.includes('_station_')||!$('window').value)throw Error('Opening station or timeline missing');
    const radar=outer.find(o=>o.id.includes('_watch_'));
    const battery=outer.find(o=>o.id.includes('_battery_'));
    const launch=log.events.find(e=>e[4]==='Departure'&&!e[5].includes('bqm'));
    await jump(launch[1]+200000,launch[3],'Base activity');
    if(!$('summary').textContent.includes('Flight activity'))throw Error('Base activity missing');
    await jump(launch[1]+200000,launch[6]+'/member/1','Climb and aircraft speed');
    if(!$('summary').textContent.includes('TAS '))throw Error('TAS missing');
    await jump(now,radar.id,'Early warning');
    if(!$('summary').querySelector('.searchRange')||$('summary').querySelector('.fireRange'))throw Error('Search ring');
    await jump(now,battery.id,'Border air defence');
    if(!$('summary').querySelector('.fireRange'))throw Error('Engagement ring');
    for(const title of ['Field scramble','Alert launch']){
      const r=log.events.find(e=>e[4]===title);
      if(r)await jump(r[1],r[3],title+' · '+r[5]);
    }
    for(const [key,rows] of recording.navigation||[]){
      const row=rows.find(r=>r[3].includes('Dash'));
      if(row){await jump(row[1]+5000,key,'Post-release dash');break}
    }
    const current=now;
    seek(launch[1]-1,true);inspect(launch[3]);drawMap();
    if(!$('summary').textContent.includes('Flight activity'))throw Error('Missing rewound airfield');
    seek(current,true);changeView('own');
    if(outer.some(o=>log.objects.has(o.id)))throw Error('Station leaked through perspective');
    changeView('');
    return examples;
  });
  for(const [label,code] of pairs){console.log(label);result.push(label+'\n'+code+'\n')}
 }
 if(errors.length)throw Error(errors.join());
 if(process.argv[3])fs.writeFileSync(process.argv[3],result.join('\n'));
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
