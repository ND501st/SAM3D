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
    page.on('pageerror',e=>{errors.push(e.message);console.error(e.message)});
    page.on('console',message=>{if(message.type()==='error')console.error(message.text().slice(0,250))});
    await page.goto(pathToFileURL(process.argv[2]).href,{timeout:120000});
    await page.waitForFunction(()=>$('intro').hidden&&log.index===0,null,{timeout:180000});
    const overview=await page.evaluate(async()=>{
      document.querySelector('[data-view="ground"]').click();
      if(!exactGround()||$('groundOverview').hidden||follow)throw Error('Expected objective overview');
      function checkMap(full){
        const byId=new Map(hits.filter(h=>h.o).map(h=>[h.o.id,h]));
        const w=map.clientWidth,h=map.clientHeight;
        let total=0;
        for(const o of log.objects.values()){
          if(!onGround(o)||o.role==='section'||!visible(o))continue;
          const s=sample(o);
          if(s?.[3]==null||inactive(s)||isDead(s)&&!isOn('lost'))continue;
          const x=w/2+(s[3]-cx)*z,y=h/2-(s[4]-cy)*z;
          if(x<0||x>w||y<0||y>h){
            if(full)throw Error('Fit excluded '+o.id);
            continue;
          }
          const marker=byId.get(o.id);
          if(!marker||Math.hypot(marker.x-x,marker.y-y)>.001)throw Error('Hidden or misplaced '+o.id);
          if(o.layer==='vehicles')total++;
        }
        if(!total||!$('groundCount').textContent.startsWith(total.toLocaleString()+' '))throw Error('Vehicle count '+total);
        return total;
      }
      seek(6.5*H,true);$('groundFit').click();
      const start=checkMap(true);
      const division=log.objects.get('force/pact_mrd_35');
      function fitSelected(o){
        inspect(o.id,null,false);
        const control=[...$('summary').querySelectorAll('button')].find(b=>b.textContent==='Fit formation');
        if(!control)throw Error('Missing Fit formation for '+o.name);
        const reference=fitZoom;
        control.click();
        if(follow||fitZoom!==reference||z<reference*2)throw Error('Unexpected formation camera');
        const markers=new Map(hits.filter(h=>h.o).map(h=>[h.o.id,h]));
        for(const v of log.hulls.get(o.id)){
          const s=sample(v);
          if(!s||inactive(s)||!visible(v)||isDead(s)&&!isOn('lost'))continue;
          const h=markers.get(v.id);
          if(!h||h.x<0||h.y<0||h.x>map.clientWidth||h.y>map.clientHeight)
            throw Error('Formation framing excluded '+v.id);
        }
        checkMap(false);
        $('groundFit').click();
      }
      if(division){
        fitSelected(division);
        const child=log.objects.get(log.hulls.get(division.id).find(v=>v.parent!==division.id).parent);
        fitSelected(child);
      }
      for(const t of [log.m[6],12*H,log.end,6.5*H]){
        seek(t,true);checkMap(true);
      }
      const h=hits.find(t=>t.o?.id.startsWith('gv/enemy/')&&t.s[10]===2);
      if(start<1000||!h)throw Error('No moving opposing serials');
      inspectAt(h,h.x,h.y);
      const stack=$('groundStack');
      if(stack.hidden||stack.options.length<3)throw Error('Missing stacked unit picker');
      const other=[...stack.options].find(o=>o.value&&o.value!==h.o.id);
      stack.value=other.value;stack.dispatchEvent(new Event('change'));
      if(selected!==other.value||follow)throw Error('Picker lost selection or moved the camera');
      checkMap(true);
      const before=sample(h.o);
      seek(6.75*H,true);
      checkMap(true);
      if(Math.hypot(before[3]-sample(h.o)[3],before[4]-sample(h.o)[4])<.001)throw Error('Vehicle froze');
      scaleAt(h.x,h.y,14);checkMap(false);
      disabled.add('group');drawMap();checkMap(false);disabled.delete('group');
      $('groundFit').click();
      const code=viewCode();
      $('groundAll').click();
      if(exactGround()||!$('groundCount').hidden)throw Error('Could not return to grouped view');
      await restoreCode(code);
      if(!exactGround())throw Error('View code lost placement preference');
      $('groundAll').click();$('groundAll').click();
      disabled.add('enemy');drawMap();
      if(hits.some(hit=>hit.o?.side==='enemy'))throw Error('Ignored side filter');
      disabled.delete('enemy');
      views.add('air');paintViews();drawMap();checkMap(true);
      if(hits.some(h=>h.o&&Math.hypot(h.x-map.clientWidth/2-(h.s[3]-cx)*z,
         h.y-map.clientHeight/2+(h.s[4]-cy)*z)>.001))throw Error('Shifted a marker in mixed view');
      changeView('own');
      if(exactGround()||!$('groundOverview').hidden||hits.some(hit=>hit.o?.id.startsWith('gv/enemy/')))
        throw Error('Roster visible in restricted view');
      changeView('');views.delete('air');paintViews();$('groundFit').click();
      return {start,after:checkMap(true)};
    });
    console.log(overview);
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
      requireThat(!personalObject(o).states.some(s=>s[8].includes(flank)||s[8].includes('assigned width')||s[10]),
                  'Exact front or deployment in unit view');
      const bursts=log.events.filter(e=>e[2]==='weapons'&&e[4].startsWith('Vehicle AA · '));
      if(bursts.length){
        $('movementType').value='Vehicle AA';
        $('nextMovement').click();
        requireThat(bursts.includes(focusEvent)&&selected===focusEvent[3]&&now===focusEvent[1],
                    'Vehicle fire did not select the firing hull and time');
        requireThat(visible(log.objects.get(selected))&&log.objects.has(focusEvent[6]),'Missing vehicle fire participants');
        if(bursts.length>1){
          const first=focusEvent;
          $('nextMovement').click();
          requireThat(focusEvent!==first,'Stuck on one burst');
        }
        $('movementType').value='all';
      }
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
      requireThat(!$('movementType').options.length&&!$('groundStatus').textContent,'Objective passes leaked');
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
        if(!exactGround()||$('groundOverview').hidden||follow)throw Error('Overview lost on recording switch');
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
      console.log(await page.evaluate(()=>{
        if(!log.groundExamples.has('Bridge crossing'))throw Error('No recorded bridge crossings');
        const visited=[];
        for(const kind of ['Road march','Forest cover','Bridge crossing']){
          $('movementType').value=kind;
          $('nextMovement').click();
          const unit=log.objects.get(selected),s=sample(unit);
          if(!unit.id.startsWith('gv/')||!s[8].includes(kind)||!follow||!hits.some(h=>h.o?.id===selected))
            throw Error('Failed to frame '+kind);
          if(kind==='Bridge crossing'&&!geo.decks.some(([x,y])=>Math.hypot(x-s[3],y-s[4])<52))
            throw Error('Selected a crossing away from the road deck');
          visited.push([kind,unit.id,now/H]);
        }
        return visited;
      }));
    }
    for(const [record,role] of [['nato-screen','Cavalry screen'],['nato-advance','Brigades in depth'],['rava-line','Line groups with raiding party']]){
      const i=await page.evaluate(name=>library.findIndex(([label])=>label===name),record);
      if(i<0)continue;
      await page.selectOption('#runs',String(i));
      await page.waitForFunction(i=>$('intro').hidden&&log.index===i,i,{timeout:180000});
      console.log(await page.evaluate(role=>{
        const obj=log.objects.get(selected);
        if(!exactGround()||obj?.side!=='enemy'||!$('summary').textContent.includes(role+' · assigned width'))
          throw Error('Missing deployment in Ground '+role);
        if(library[log.index][0]==='nato-advance'&&(log.m[6]!==96*H||log.end!==120*H||
            !obj.states.some(s=>s[6]==='Advancing'&&s[10]===2)))throw Error('No day-five NATO advance');
        const fleet=log.hulls.get(selected);
        const live=fleet.filter(o=>sample(o)&&!isDead(sample(o)));
        const placed=new Set(hits.filter(h=>h.o).map(h=>h.o.id));
        if(live.some(o=>!placed.has(o.id)))throw Error('Missing '+role+' vehicles');
        if(personalObject(obj).states.some(s=>s[8].includes('assigned width')))throw Error('Assignment exposed');
        return {role,selected,vehicles:live.length,hour:now/H};
      },role));
    }
    const support=await page.evaluate(()=>library.findIndex(([label])=>label==='pact-support'));
    if(support>=0){
      await page.selectOption('#runs',String(support));
      await page.waitForFunction(i=>$('intro').hidden&&log.index===i,support,{timeout:180000});
      console.log(await page.evaluate(()=>{
        if(!exactGround()||!focusEvent?.groundRelease||!visible(log.objects.get(selected)))throw Error('Missing attack pass');
        const results={};
        for(const [kind,rows] of log.groundSupport){
          $('movementType').value=kind;
          $('nextMovement').click();
          if(!rows.includes(focusEvent)||selected!==focusEvent[3]||now!==focusEvent[1])throw Error('Support filter '+kind);
          results[kind]=rows.length;
        }
        return results;
      }));
    }
    const chapters=[['nato-cas','A-10A releases'],['pact-cas','Su-25 releases'],['rocket-support','Rocket salvos']];
    if(support>=0 && await page.evaluate(()=>log.groundSupport.has('Su-25 releases')))
      chapters.push(['pact-support','Su-25 releases']);
    for(const [chapter,kind] of chapters){
      const index=await page.evaluate(name=>library.findIndex(([label])=>label===name),chapter);
      if(index<0)continue;
      if(!await page.evaluate(i=>log.index===i,index)){
        await page.selectOption('#runs',String(index));
        await page.waitForFunction(i=>$('intro').hidden&&log.index===i,index,{timeout:180000});
      }else{
        await page.selectOption('#movementType',kind);
        await page.click('#nextMovement');
      }
      console.log(await page.evaluate(key=>{
        const events=log.groundSupport.get(key);
        if(!events?.length||!events.includes(focusEvent))throw Error('Missing '+key);
        const e=focusEvent,unit=log.objects.get(e[3]);
        const release=log.supportWeapons.get(unit.id)?.find(r=>r[4].startsWith('Release · ')&&r[1]===e[1]);
        const hit=log.supportWeapons.get(unit.id)?.find(r=>/^(Hit|Miss|No effect) · /.test(r[4])&&r[1]>=e[1]);
        if(!release||!hit||!unit.motion?.length||!visible(unit))throw Error('Unverified release '+unit.id);
        if($('speed').value!=='1')throw Error('Release would play too fast to inspect');
        const plan=log.events.find(r=>r[2]==='plans'&&r[3]===log.objects.get(unit.parent)?.parent);
        if(plan?.[5].includes('Ground contact · reported grid')&&!$('summary').textContent.includes('old when the mission was planned'))
          throw Error('Missing age of filed ground report');
        if(key==='Rocket salvos'&&(!e.path||e.path.family!=='Rocket'||!pathVisible(e.path)||
          e.path.stop!==hit[1]||hit[1]<=release[1]))throw Error('Missing salvo path or wrong impact clock');
        const path=recording.byWeapon.get(unit.id)?.find(p=>p.start===e[1]&&p.source===unit.id);
        if(path&&['Rocket','AGM'].includes(path.family)){
          if(!pathVisible(path))throw Error('Selected weapon hidden in Ground');
          for(const [x,y] of [path.from,path.to])
            if(Math.abs(x-cx)*z>map.clientWidth/2||Math.abs(y-cy)*z>map.clientHeight/2)
              throw Error('Delivery endpoint off screen');
        }
        if(hit[1]>e[1]){
          const go=[...document.querySelectorAll('.supportPass button')].find(b=>b.textContent.startsWith('Go to impact'));
          if(!go)throw Error('Missing impact control');
          go.click();
          if(now!==hit[1]||focusEvent!==hit)throw Error('Wrong impact');
          const back=[...document.querySelectorAll('.supportPass button')].find(b=>b.textContent==='Back to release');
          if(!back)throw Error('No return to launch');
          back.click();
          if(now!==e[1])throw Error('Wrong release time');
          $('nextMovement').click();
          if(focusEvent!==events[(events.indexOf(e)+1)%events.length])throw Error('Lost place after impact');
        }
        disabled.add(unit.side);groundOptions();
        if([...$('movementType').options].some(o=>o.value===key))throw Error('Filtered side in menu');
        disabled.delete(unit.side);groundOptions();
        const result={key,releases:events.length,unit:unit.id,load:release[5],result:hit[4],delay:hit[1]-e[1]};
        changeView('own');
        if($('movementType').options.length||$('summary').querySelector('.supportPass')||$('groundStatus').textContent)
          throw Error('Objective release leaked into restricted view');
        changeView('');
        return result;
      },kind));
    }
    const loss=await page.evaluate(()=>library.findIndex(([label])=>label==='rava-aa'));
    if(loss>=0){
      await page.selectOption('#runs',String(loss));
      await page.waitForFunction(i=>$('intro').hidden&&log.index===i,loss,{timeout:180000});
      console.log(await page.evaluate(()=>{
        const e=focusEvent;
        if(!exactGround()||!e||e[4]!=='Vehicle AA · Aircraft lost'||selected!==e[3])throw Error('Missing lethal burst');
        const kills=log.events.filter(k=>k[2]==='kills'&&k[3]===e[6]&&k[6]===e[3]);
        if(kills.length!==1||log.events.some(r=>r[3]===e[6]&&r[1]>=e[1]&&r[4]==='Release · CAS load'))
          throw Error('Incorrect loss or release after death');
        return {shooter:selected,target:e[6],loss:kills[0][4]};
      }));
    }
    const campaign=await page.evaluate(()=>library.findIndex(([label])=>label==='rear-pressure'));
    if(campaign>=0){
      await page.selectOption('#runs',String(campaign));
      await page.waitForFunction(i=>$('intro').hidden&&log.index===i,campaign,{timeout:180000});
      console.log(await page.evaluate(()=>{
        if(!exactGround()||!log.objects.get(selected)||!log.groundSupport.get('Ground fire')?.length)
          throw Error('Missing campaign ground engagement');
        const out=sample(log.objects.get(selected));
        const line=sample(log.objects.get('force/tank_brigade'));
        if(out[6]!=='Withdrawing'||!out[8].includes('Handovers 1')||!line||line[6]==='Relief column')
          throw Error('Missing campaign handover');
        return {handover:now/H,retiring:selected,replacement:line[6],groundKills:log.groundSupport.get('Ground fire').length};
      }));
    }
    const field=await page.evaluate(()=>library.findIndex(([label])=>label==='field-cycle'));
    if(field>=0){
      await page.selectOption('#runs',String(field));
      await page.waitForFunction(i=>$('intro').hidden&&log.index===i,field,{timeout:180000});
      console.log(await page.evaluate(()=>{
        if(!exactGround()||log.end!==168*H)throw Error('Missing field exercise');
        const kinds=new Set(log.movements.map(e=>e[4]));
        for(const kind of ['Relief column','Withdrawing','Rebuilding','Rebuilt reserve','Mustering']){
          if(!kinds.has(kind))throw Error('No '+kind);
        }
        const rows=log.groundSupport.get('Ground fire');
        const abandoned=log.groundSupport.get('Abandoned vehicles');
        if(!rows?.length||!abandoned?.length)throw Error('Missing losses');
        for(const e of rows){
          const victim=log.objects.get(e[3]),shooter=log.objects.get(e[6]);
          const a=sample(victim,e[1]),b=sample(shooter,e[1]);
          if(!a||!b||a[6]!=='Destroyed'||victim.side===shooter.side||
              Math.hypot(a[3]-b[3],a[4]-b[4])>3703)throw Error('Inconsistent ground exchange '+e[3]);
        }
        $('movementType').value='Ground fire';$('nextMovement').click();
        const e=focusEvent;
        if(!e?.groundKill||selected!==e[3]||now!==e[1])throw Error('Failed to jump to wreck');
        if(![e[3],e[6]].every(id=>hits.some(h=>h.o?.id===id)))throw Error('Pair not in frame');
        const source=[...$('summary').querySelectorAll('button')].find(b=>b.textContent.startsWith('Firing vehicle'));
        if(!source)throw Error('Missing firing vehicle');
        source.click();
        if(selected!==e[6])throw Error('Shooter link');
        disabled.add('enemy');groundOptions();
        if([...$('movementType').options].some(o=>o.value==='Ground fire'))throw Error('Hidden opponent');
        disabled.delete('enemy');groundOptions();
        const rebuilt=log.movements.find(e=>e[4]==='Rebuilt reserve'&&log.objects.get(e[3]).side==='own');
        openMovement(rebuilt);
        const info=sample(log.objects.get(selected))[8];
        if(!info.includes('refit capacity')||!info.includes('Handovers')||!info.includes('replacements left'))
          throw Error('Missing rear capacity');
        if(personalObject(log.objects.get(selected)).states.some(s=>s[8].includes('refit capacity')))
          throw Error('Objective capacity in restricted report');
        changeView('own');
        if($('movementType').options.length||$('groundStatus').textContent)throw Error('Ground loss leak');
        changeView('');
        return {groundFire:rows.length,abandoned:abandoned.length,reformed:rebuilt[3],hour:rebuilt[1]/H};
      }));
    }
    const outage=await page.evaluate(()=>library.findIndex(([label])=>label==='rear-outage'));
    if(outage>=0){
      await page.selectOption('#runs',String(outage));
      await page.waitForFunction(i=>$('intro').hidden&&log.index===i,outage,{timeout:180000});
      console.log(await page.evaluate(()=>{
        const losses=log.groundSupport.get('Assembly losses');
        if(selected!=='force/tank_brigade'||now!==11*H||!losses?.length)throw Error('Missing exercise outage');
        const brigade=log.objects.get(selected);
        const hit=sample(brigade);
        if(hit[7]>920||hit[7]<900||!hit[8].includes('refit capacity 6%')||
          !sample(brigade,73*H)[8].includes('refit capacity 100%'))throw Error('Missing outage or restoration '+hit[8]);
        $('movementType').value='Assembly losses';$('nextMovement').click();
        if(!losses.includes(focusEvent)||!focusEvent[5].includes('polna_barracks')||!isDead(sample(log.objects.get(selected))))
          throw Error('Assembly loss jump');
        return {assembly:losses.length,vehicle:selected,hour:now/H};
      }));
    }
    assert.deepEqual(errors,[]);
  }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
