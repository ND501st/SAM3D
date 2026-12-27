// node tools/review/relief.cjs "Ground Warfare.html"
// Paired chapters from front_study and compare_fronts.py.
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const assert=require('node:assert/strict');
(async()=>{
  const browser=await chromium.launch({channel:'chrome',headless:true});
  try{
    const page=await browser.newPage({viewport:{width:1600,height:960}});
    const errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    await page.goto(pathToFileURL(process.argv[2]).href,{timeout:180000});
    await page.waitForFunction(()=>$('intro').hidden&&log?.index===0,null,{timeout:180000});
    const chapters=await page.evaluate(()=>library.map(([name])=>name));
    const checked=new Set(),fronts=new Set();
    for(let i=0;i<chapters.length;i++){
      if(!chapters[i].startsWith('front-'))continue;
      if(i)await page.selectOption('#runs',String(i));
      await page.waitForFunction(j=>log?.index===j&&!!log.comparison?.length,i,{timeout:120000});
      const proof=await page.evaluate(()=>{
        const requireState=(ok,what)=>{if(!ok)throw Error(what)};
        requireState(groundOverview()&&!$('frontStudy').hidden,'Comparison missing');
        $('frontPeak').click();
        const peak=log.comparison.reduce((a,b)=>Math.abs(a[3])>=Math.abs(b[3])?a:b);
        const label=$('frontDelta').textContent;
        requireState(peak[1]===now&&label.includes('H+'+now/3600000),'Wrong peak');
        requireState(peak[2].length===log.front[0][2].length,'Wrong comparison front');
        $('showControl').click();
        requireState(!$('frontDelta').textContent,'Hidden comparison still present');
        $('showControl').click();
        const kinds=[];
        requireState(Number($('runs').value)===log.index,'Chapter selection out of sync');
        for(const kind of ['Regimental relief','Regiment retiring','Regiment refitting','Breaking contact',
                           'Consolidating','Pocket defence','Surrenders','Interdiction hits','Exploiting gap','Relief column']){
          if(!Array.from($('movementType').options).some(o=>o.value===kind))continue;
          $('movementType').value=kind;
          $('nextMovement').click();
          const unit=log.objects.get(selected),s=sample(unit);
          requireState(s&&visible(unit),kind+' not on the map');
          if(kind==='Interdiction hits'){
            requireState(focusEvent?.interdiction&&focusEvent[1]===now,'No hit record');
          }else if(kind==='Surrenders'){
            requireState(isDead(s)&&s[8].includes('Surrendered in pocket'),'Surrender not destroyed');
          }else{
            requireState(s[6]===kind,kind+' incorrectly shows '+s[6]);
            if(unit.layer==='regiments')requireState(s[8].includes('Divisional rotation'),'Missing rotation detail');
          }
          kinds.push(kind);
        }
        for(const kind of ['Interdiction orders','Moving reserve orders','Mustering reserve orders']){
          if(!Array.from($('movementType').options).some(o=>o.value===kind))continue;
          $('movementType').value=kind;$('nextMovement').click();
          requireState(focusEvent?.rearOrder&&focusEvent[1]===now&&
                       $('summary').textContent.includes(focusEvent.reportSource),'Strike order missing its evidence');
          kinds.push(kind);
        }
        const group=log.objects.get('group_southwest'),regiment=log.objects.get('reg/mrd_7/mrr_72');
        if(group&&regiment)for(let t=log.m[6];t<=log.end;t+=3600000){
          const a=sample(group,t),b=sample(regiment,t);
          if(a&&b)requireState(a[3]===b[3]&&a[4]===b[4],'South-western group drifted from 72nd at '+t);
        }
        const ids=log.m[2]==='nato'?['force/nato_pzd_5','reg/mrd_7/mrr_72']:['force/mrd_9','force/mrd_7'];
        for(const id of ids){
          const unit=log.objects.get(id);
          if(!unit?.states.length)continue;
          const t=now;
          $('groundUnit').value=id;
          $('groundUnit').dispatchEvent(new Event('change'));
          requireState(selected===id&&now===t&&visible(unit),'Formation selection lost time or position '+id);
        }
        return {side:log.m[2],label,shift:peak[3],kinds};
      });
      console.log(chapters[i],proof.label,proof.kinds.join(', '));
      for(const k of proof.kinds)checked.add(k);
      if(Math.abs(proof.shift)>=1)fronts.add(proof.side);
      if(process.argv[3]&&i===0){
        await page.click('#frontPeak');
        await page.screenshot({path:process.argv[3]});
      }
    }
    assert.deepEqual(errors,[]);
    for(const k of ['Regimental relief','Regiment retiring','Regiment refitting','Breaking contact',
                    'Consolidating','Surrenders','Interdiction hits','Moving reserve orders','Mustering reserve orders',
                    'Exploiting gap','Relief column'])assert.ok(checked.has(k),k);
    assert.equal(fronts.size,2);
  }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
