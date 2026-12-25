// node tools/review/manoeuvre.cjs review.html
// First recording: a day of the Pact campaign with individual ground vehicles.
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const assert=require('node:assert/strict');
(async()=>{
  const browser=await chromium.launch({channel:'chrome',headless:true});
  try{
    const page=await browser.newPage({viewport:{width:1500,height:900}});
    const errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    await page.goto(pathToFileURL(process.argv[2]).href,{timeout:120000});
    await page.waitForFunction(()=>$('intro').hidden&&log.index===0,null,{timeout:180000});
    const result=await page.evaluate(()=>{
      const requireThat=(ok,message)=>{if(!ok)throw Error(message)};
      views.clear();views.add('ground');paintViews();
      if($('groundControls').hidden)throw Error('Missing movement controls');
      $('nextMovement').click();
      if(log.objects.get(selected)?.layer!=='formations')throw Error('No manoeuvre selected');
      const groups=[...log.objects.values()].filter(o=>o.layer==='formations'||o.layer==='regiments');
      const active=new Set();
      let samples=0,legs=0,largest=0,selectedUnit;
      for(const o of groups){
        for(let i=1;i<o.states.length;i++){
          const a=o.states[i-1],b=o.states[i];
          if(!groundLeg(o,a,b)||a[3]===b[3]&&a[4]===b[4])continue;
          const mid=sample(o,(a[1]+b[1])/2);
          requireThat(Math.abs(mid[3]-(a[3]+b[3])/2)<.01&&Math.abs(mid[4]-(a[4]+b[4])/2)<.01,'Frozen '+o.id);
          active.add(o.side+'/'+o.layer);
          samples++;
          if(o.side==='enemy'&&o.layer==='formations'&&o.states.some(s=>s[6]!==o.states[0][6]))
            selectedUnit={o,t:a[1]};
        }
      }
      for(const side of ['own','enemy'])for(const level of ['formations','regiments'])
        requireThat(active.has(side+'/'+level),'Missing moving '+side+' '+level);
      for(const o of log.objects.values()){
        if(!o.id.startsWith('gv/'))continue;
        for(let i=1;i<o.states.length;i++){
          const a=o.states[i-1],b=o.states[i];
          if(!groundLeg(o,a,b))continue;
          const distance=Math.hypot(b[3]-a[3],b[4]-a[4]);
          requireThat(distance<=24002,'Excess vehicle travel '+o.id+' '+distance);
          largest=Math.max(largest,distance);
          legs++;
        }
      }
      requireThat(legs>0&&selectedUnit&&log.front.length>1,'Missing vehicles, orders or front');
      const outer=[...log.objects.values()].filter(o=>o.side==='enemy'&&o.layer==='defence'&&visible(o));
      requireThat(outer.length>0,'No exterior defences on Ground');
      const {o,t}=selectedUnit;
      seek(t,true);inspect(o.id);drawMap();
      requireThat($('summary').textContent.includes('Formation movement'),'No movement history');
      requireThat(hits.some(hit=>hit.o.id===o.id),'Missing unit on Ground');
      requireThat($('summary').querySelectorAll('.groundDepth i').length>=3,'Missing depth comparison');
      const flank='flank / centre / flank';
      requireThat(groups.some(unit=>unit.states.some(s=>s[8].includes(flank))),'Missing flank depths');
      requireThat(!personalObject(o).states.some(s=>s[8].includes(flank)||s[10]),'Exact front in unit view');
      // Synthetic stop and communication gap, independent of the chosen seed.
      const fake={id:'gv/test',layer:'vehicles',states:[
        ['s',0,'gv/test',0,0,0,'March',1000,'','',2],
        ['s',H,'gv/test',100,0,0,'Deployed',1000,'','',0],
        ['s',3*H,'gv/test',100,0,0,'March',1000,'','',2],
        ['s',5*H,'gv/test',400,0,0,'Deployed',1000,'','',0]]};
      requireThat(sample(fake,H/2)[3]===50&&sample(fake,2*H)[3]===100&&sample(fake,4*H)[3]===100,
                  'Stalled before a halt or drifted across a missing hour');
      changeView('own');
      requireThat($('groundControls').hidden,'Movement timeline leaked');
      requireThat(!log.objects.has(o.id)&&!outer.some(site=>log.objects.has(site.id)),'Revealed enemy roster');
      requireThat(sample(fake,H/2)[3]===0,'Objective interpolation in report view');
      changeView('');
      return {samples,legs,largest,airDefences:outer.length,selected:o.id};
    });
    console.log(result);
    const index=await page.evaluate(()=>library.findIndex(([label])=>label==='counterattack'));
    if(index>=0){
      await page.selectOption('#runs',String(index));
      await page.waitForFunction(i=>$('intro').hidden&&log.index===i,index,{timeout:180000});
      const reversal=await page.evaluate(()=>{
        const counter=log.movements.find(e=>e[4]==='Counterattack');
        if(!counter||counter[1]!==now||counter[3]!==selected)throw Error('Missed counterattack');
        const retreat=log.movements.find(e=>e[4]==='Falling back'&&e[1]===counter[1]);
        if(!retreat)throw Error('Missing opposing withdrawal');
        const line=t=>log.front[upper(log.front,t)-1][2].join(',');
        const out={hour:now/H,own:selected,enemy:retreat[3]};
        if(line(0)===line(now)||line(0)!==line(log.end))throw Error('Front failed to advance and return');
        $('movementType').value='Falling back';$('nextMovement').click();
        if(log.objects.get(selected).side!=='enemy')throw Error('Movement filter ignored');
        return out;
      });
      console.log(reversal);
    }
    assert.deepEqual(errors,[]);
  }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
