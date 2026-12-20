// node tools/review/navigation.cjs <portable review>
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
(async()=>{
  const browser=await chromium.launch({channel:'chrome',headless:true});
  try {
    const page=await browser.newPage({viewport:{width:1500,height:900}});
    const errors=[];
    page.on('pageerror',e=>{errors.push(e.message);console.error(e.stack)});
    await page.goto(pathToFileURL(process.argv[2]).href);
    const count=await page.evaluate(()=>library.length);
    for(let i=0;i<count;i++){
      if(i)await page.selectOption('#runs',String(i));
      await page.waitForFunction(i=>$('intro').hidden&&log.index===i,i,{timeout:120000});
      console.log(await page.evaluate(()=>{
        pause();
        const result={run:library[recording.index][0]};
        if(recording.navigation.size&&!log.events.some(e=>e[2]==='navOrders'))throw Error('No flight orders');
        if(!recording.navigation.size){
          if(!result.run.startsWith('tasking-'))throw Error('Missing navigation');
          return result;
        }
        for(const prefix of ['tail/','raid/']){
          const entry=[...recording.navigation].find(([id,rows])=>
            id.startsWith(prefix)&&rows.length>2&&rows[0][3]==='Filed'&&
            rows[2][1]>rows[1][1]&&airborne(log.objects.get(id),sample(log.objects.get(id),rows[2][1])));
          if(!entry){
            if(prefix==='raid/'&&![...recording.navigation.keys()].some(k=>k.startsWith(prefix)))continue;
            throw Error('Missing track for '+prefix);
          }
          const [id,rows]=entry;
          const o=log.objects.get(id);
          seek(rows[2][1],true);inspect(id);seek(rows[2][1],true);
          if(!$('summary').textContent.includes('Next fix'))throw Error('Missing controls '+id);
          if(o.slot){inspect(o.parent);drawMap();inspect(id)}
          const toggle=$('summary').querySelector('[data-nav=intentAir]');
          toggle.click();
          if(isOn('intentAir'))throw Error('Current route toggle');
          $('summary').querySelector('[data-nav=intentAir]').click();
          if(!isOn('intentAir'))throw Error('Restore current route');
          const history=$('summary').querySelector('.navHistory');
          if(!history.querySelector('button'))throw Error('No history');
          history.open=true;drawMap();
          disabled.delete('briefAir');disabled.delete('pilotAir');drawMap();
          seek(rows[2][1]-1,true);
          if(navigationAt(o).row!==rows[1])throw Error('Future order');
          seek(rows[2][1],true);
          if(navigationAt(o).row[1]!==rows[2][1])throw Error('Missing revision');
          changeView(id);drawMap();
          if(log.events.some(e=>e[2]==='navOrders')||navigationAt(o)||$('summary').textContent.includes('Next fix'))throw Error('Leaked orders');
          changeView('');result[prefix]=id;
        }
        return result;
      }));
    }
    if(errors.length)throw Error(errors.join(', '));
  } finally {await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
