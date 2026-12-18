// Run with the offline viewer. The local fixture crosses both limits in each direction.
// Capture copyView's payload in memory so the regression never overwrites a user's clipboard.
const assert=require('node:assert/strict');
const {pathToFileURL}=require('node:url');
const {chromium}=require('playwright');
const flight=['n','F','air','enemy','Viper · F-15','sweep',''];
const position=(t,x)=>['s',t,'F',x,0,3000,'Airborne',1000,'','',1];
const rows=[
  ['m',1,'nato',2,0,'Test',0],['f',0,[0,100,0,400]],
  ['n','A','defence','own','Site','sam_site','','s75m2',40000],
  ['s',0,'A',0,0,0,'Operating',1000,'Launcher stock 6','',0],
  flight,position(0,220000),position(10000,20000),position(20000,220000),
  ['k',0,'enemy',1,'A','defence','own','Suspected site','Survey',0,'Prior',
    3000,1000,0,2000,500,'Assessed system s75m2\nAssessed radius 37000 m','staff',''],
  ['k',9000,'own',2,'F','air','enemy','Contact','Station',9000,'Detected',40000,0,3000,100,700,'','local','A','search'],
  ['l',11000,2],
  ['e',9400,'alerts','F','Report sent · HQ','Call 3','post/HQ',39000,0,3000,'sent'],
  ['e',9800,'alerts','F','Report received · HQ','Call 3','post/HQ',39000,0,3000,'received'],
  ['e',10000,'missiles','F','2 anti-radar missiles','Flight','A',0,0,0,'ARM',null,
    ['pass',20000,0,3000,0,0,0,'test_arm']],
  ['e',11000,'missiles','F','AGM launched','Release','A',40000,0,3000,'Store',null,
    ['launch',40000,0,3000,0,0,0,'agm65b',14000,'Station','Viper',1,'','standoff']],
  ['e',14000,'missiles','F','AGM impact','Release','A',0,0,0,'Store',null,
    ['end',0,0,0,0,0,0,'agm65b',14000,'Station','Viper',1,'impact','']],
  ['end',20000]
];
async function main(){
  const browser=await chromium.launch({channel:'chrome',headless:true});
  try{
    const p=await browser.newPage({viewport:{width:1360,height:850}});
    const errors=[];
    p.on('pageerror',e=>errors.push(e.message));
    p.setDefaultTimeout(60000);
    await p.addInitScript(()=>Object.defineProperty(navigator,'clipboard',{value:{writeText:async v=>{window.copied=v}}}));
    await p.goto(pathToFileURL(process.argv[2]).href,{timeout:120000});
    const ready=()=>p.waitForFunction(()=>$('intro').hidden||!library.length);
    await ready();
    const labels=await p.locator('#runs option').allTextContents();
    const open=async label=>{await p.selectOption('#runs',{label});await ready()};
    const load=async data=>{
      await p.setInputFiles('#file',{name:'test.samlog',mimeType:'application/octet-stream',
        buffer:Buffer.from(data.map(r=>JSON.stringify(r)).join('\n')+'\n')});
      await ready();
    };
    if(labels.includes('NATO · 14 days · Individual tracks')){
      await open('NATO · 14 days · Individual tracks');
      const ledger=await p.evaluate(()=>{
        const id='raid/60/3/member/1';
        setTab('damage','aircraft');
        const damage=matches.find(e=>e.member===id);
        showEvent(damage);
        const before=sample(log.objects.get(selected))[6];
        setTab('losses','enemy');
        const loss=matches.find(e=>e.member===id);
        showEvent(loss);
        const after=sample(log.objects.get(selected))[6];
        seek(loss[1]-1);
        return [before,after,sample(log.objects.get(selected))[6],damage[1],loss[1],loss[10]];
      });
      assert.deepEqual(ledger,['Damaged','Lost','Damaged',304815432,306033593,'friendly fire']);
      console.log('Buick 72-1 · damage, later friendly-fire loss and rewind passed');
    }
    if(labels.includes('Warsaw Pact · 14 days · Individual tracks')){
      await open('Warsaw Pact · 14 days · Individual tracks');
      await p.click('[data-tab="damage"]');
      await p.selectOption('#scope','aircraft');
      const damage=await p.evaluate(async()=>{
        const e=matches.find(x=>x[1]===6550787&&x.member==='raid/13/4/member/1');
        const clean=matches.length>0&&matches.every(x=>x[2]==='damage'&&damageGroup(x)==='aircraft');
        const code=viewCode();
        setTab('losses','all');
        const independent=matches.every(x=>x[2]==='kills'&&x!==e);
        await restoreCode(code);
        const restored=tab==='damage'&&$('scope').value==='aircraft';
        showEvent(e);
        const target=log.objects.get(selected), at=sample(target)[6];
        seek(e[1]-1);
        const before=sample(target)[6];
        changeView('enemy');
        const hidden=document.querySelector('[data-tab="damage"]').hidden;
        changeView('');
        return [clean,independent,restored,target.id,at,before,hidden];
      });
      assert.deepEqual(damage,[true,true,true,'raid/13/4/member/1','Damaged','Airborne',true]);
      const report=await p.evaluate(async()=>{
        const flight=log.objects.get('raid/16/1'), t=7076410;
        const planes=flight.members.map(id=>log.objects.get(id));
        seek(t-1);inspect(flight.id);
        const before=flightStatus(flight);
        const locations=new Set(planes.map(o=>sample(o).slice(3,6).join(',')));
        seek(t);
        const after=flightStatus(flight);
        const loss=sample(planes[0]).slice(3,7);
        const buttons=$('summary').querySelectorAll('.flightRoster button:has(span)');
        buttons[0].click();
        const code=viewCode();
        seek(7864213);
        const ended=planes.map(o=>sample(o)[6]);
        const stopped=JSON.stringify(sample(planes[0]).slice(3,7))===JSON.stringify(loss);
        await restoreCode(code);
        const restored=[selected,now];
        seek(t-1);
        return [before,locations.size,after,loss,buttons.length,ended,stopped,restored,sample(planes[0])[6]];
      });
      console.log('Damage ledger, scope, timecode and perspective isolation passed');
      assert.deepEqual(report,['4 of 4 remaining',4,'3 of 4 remaining · 1 lost',
        [-50754.716981,78358.490566,2500,'Lost'],4,['Lost','Exited','Exited','Exited'],true,['raid/16/1/member/1',7076410],'Airborne']);
    }
    if(labels.includes('Warsaw Pact · Revised')){
      await open('Warsaw Pact · Revised');
      const status=await p.evaluate(async()=>{
        const id='raid/175/1',t=612827755;
        const view={run:'new-warsaw pact-6',asset:id,map:[17500,-57700,.0293825,.002254],
          window:[0,1209600000],tab:'inspect',scope:'all',event:[14523,-1],views:['air']};
        await restoreCode('PCR1.a58a2557.'+t+'.'+btoa(JSON.stringify(view)).replace(/=+$/,''));
        const group=log.objects.get(id);
        const at=flightStatus(group);
        const roster=$('summary').querySelector('.flightRoster').textContent;
        seek(t-1);const before=flightStatus(group);
        seek(614245968);
        return [at,before,roster.includes('crew captured'),roster.includes('shared flight positions'),
          group.members.map(k=>sample(log.objects.get(k))[6])];
      });
      console.log('Archived MiG-27 roster and timecode restored');
      assert.deepEqual(status,['3 of 4 remaining · 1 lost','4 of 4 remaining',true,true,['Lost','Exited','Exited','Exited']]);
    }
    if(labels.includes('Warsaw Pact · Bor impact review')){
      await open('Warsaw Pact · Bor impact review');
      const timing=await p.evaluate(()=>{
        const id='rc_north', site=log.objects.get(id);
        const shot=log.paths.find(x=>x.family==='AGM'&&x.target===id);
        const lost=log.events.filter(e=>e[2]==='kills'&&e[3]===id&&e[1]<10800001);
        const staff=projection('own').objects.get(id);
        const enemy=projection('enemy').tracks.find(o=>o.states[0][11][4]===id&&o.scope==='staff');
        const at=(o,t)=>o.states[upper(o.states,t)-1][6];
        seek(shot.stop);inspect(id);
        const disabled=site.parts.filter(k=>sample(log.objects.get(k))[6]==='Disabled');
        seek(shot.stop-1);
        return [shot.start,shot.stop,lost.map(e=>e[1]),sample(site)[6],at(site,shot.stop),site.parts.length,
          disabled.length,at(staff,shot.stop),at(staff,10800000),at(enemy,shot.stop),at(enemy,10800000),at(enemy,18000000)];
      });
      assert.deepEqual(timing,[7436719,7450433,[7450433],'Operating','Destroyed',8,5,
        'Operating','Destroyed','Reported','Destruction claimed','Assessed destroyed']);
    }
    if(labels.includes('NATO · Revised')){
      await open('NATO · Revised');
      const details=await p.evaluate(()=>{
        seek(1000);inspect('s75_capital_nw');
        return [rangeRings[0].search,rangeRings[0].fire,$('summary').querySelectorAll('.parts button').length];
      });
      assert.deepEqual(details,[180000,40000,11]);
      await p.locator('#summary .parts button').filter({hasText:'guidance radar'}).click();
      await p.locator('#summary .pinAsset').click();
      const expected=await p.evaluate(()=>{
        const f=[...log.objects.values()].find(o=>o.layer==='air'&&o.name.includes('f15')&&o.states.some(s=>s[6]==='Airborne'));
        seek(f.states.find(s=>s[6]==='Airborne')[1]);inspect(f.id);
        return [selected,pinned,now,cx,cy,z,follow];
      });
      assert.match(expected[1],/s75_radar/);
      assert.match(await p.locator('#summary .pair').innerText(),/Search 180 km/);
      await p.click('#copyView');
      const code=await p.evaluate(()=>window.copied);
      assert.match(code,/^PCR1\.[0-9a-f]{8}\.\d+\./);
      await open('Local · Osa TV sight');
      await p.evaluate(v=>restoreCode(v),code);
      assert.deepEqual(await p.evaluate(()=>[selected,pinned,now,cx,cy,z,follow]),expected);
      console.log('Battery roster, aircraft comparison and cross-recording restore passed');
    }
    if(labels.includes('Local · Gun crews')){
      await open('Local · Gun crews');
      const demo=await p.evaluate(()=>{
        seek(288850);inspect('Station/a/12');
        const seen=crewEvidence(log.objects.get(selected)).map(x=>x.a[7]);
        const shot=recording.paths.find(p=>p.family==='AGM'&&p.label==='tow');
        inspectWeapon(shot);
        const end=weaponLines.find(h=>h.p===shot)?.xy.at(-1);
        seek((shot.start+shot.stop)/2);
        const mid=weaponLines.find(h=>h.p===shot)?.xy.at(-1);
        return [seen,shot.outcome,end,mid];
      });
      assert(demo[0].includes('osa_battery_silent'));
      assert.equal(demo[1],'impact');assert.notDeepEqual(demo[2],demo[3]);
    }
    if(labels.includes('Local · Air battle')){
      await open('Local · Air battle');
      assert.deepEqual(await p.evaluate(()=>{
        seek(345100);inspect('Station/a/5');
        const on=$('summary').innerText.includes('Chaff × 4');
        seek(345099);
        return [on,$('summary').innerText.includes('Chaff × 4'),log.paths.some(p=>p.family==='SAM'&&p.outcome==='hit')];
      }),[true,false,true]);
    }
    if(labels.includes('Local · Radar jamming')){
      await open('Local · Radar jamming');
      assert.deepEqual(await p.evaluate(()=>{
        const source=log.events.find(e=>e[2]==='jamming'&&e[4].endsWith(' transmitting'))[6];
        const o=log.objects.get(source);
        return [219999,220000,404850,307400].map(t=>{seek(t);return activeJammers(activities(o)).size});
      }),[0,1,0,1]);
    }
    await load(rows);
    const state=await p.evaluate(()=>{
      inspect('F');
      return [0,5000,10000,15000,20000,10000].map(t=>{
        seek(t);
        return rangeRings.map(r=>[r.showSearch,r.showFire]);
      });
    });
    assert.deepEqual(state,[[],[[true,false]],[[true,true]],[[true,false]],[],[[true,true]]]);
    assert.match(await p.locator('.incoming').innerText(),/Search radar/);
    const before=await p.evaluate(()=>{seek(9550);return $('summary').innerText});
    assert.match(before,/Report sent/);assert.doesNotMatch(before,/Report received/);
    assert.deepEqual(await p.evaluate(()=>{
      seek(10000);
      const pass=weaponLines.map(h=>h.p.family);
      seek(12500);
      const a=weaponLines.find(h=>h.p.family==='AGM').p;
      const result=[pass,weaponShape(a,now).at(-1),a.outcome];
      disabled.add('path/ARM');seek(12500);result.push(weaponLines.map(h=>h.p.family));
      seek(2500);result.push(weaponLines.length);return result;
    }),[['ARM'],[20000,0,1500],'impact',['AGM'],0]);
    const eventRoundTrip=await p.evaluate(async()=>{
      disabled.delete('path/ARM');
      const event=recording.events.find(e=>e[10]==='ARM');
      showEvent(event);views.add('air');direction=-1;rangeHeight='low';
      const before=viewCode();
      changeView('enemy');seek(15000);
      await restoreCode(before);
      return [focusEvent===event,now,selected,views.has('air'),direction,rangeHeight,weaponLines.length];
    });
    assert.deepEqual(eventRoundTrip,[true,10000,'F',true,-1,'low',1]);
    const restricted=await p.evaluate(()=>{
      seek(10000);changeView('enemy');inspect('plot/1');
      return [rangeRings[0]?.s[3],rangeRings[0]?.fire,weaponLines.length,log.objects.has('A')];
    });
    assert.deepEqual(restricted,[3000,37000,0,false]);
    await p.keyboard.press('c');
    const code=await p.evaluate(()=>window.copied);
    await load([...rows.slice(0,-1),['end',21000]]);
    await p.evaluate(v=>restoreCode(v),code);
    assert.deepEqual(await p.evaluate(()=>[log.end,perspective,selected,now]),[20000,'enemy','plot/1',10000]);
    await assert.rejects(()=>p.evaluate(v=>restoreCode(v),code.replace(/\.[a-f0-9]{8}\./,'.00000000.')),/matching recording/);
    // An unavailable clipboard must leave the full code visibly selected for manual copy.
    const fallback=await p.evaluate(async()=>{
      const previous=navigator.clipboard.writeText, exec=document.execCommand;
      navigator.clipboard.writeText=async()=>{throw Error('blocked')};
      document.execCommand=()=>false;
      try{
        await copyView();
        const input=$('codeText');
        return $('viewCode').open&&input.value.startsWith('PCR1.')&&input.selectionStart===0&&input.selectionEnd===input.value.length;
      }finally{
        $('viewCode').close();navigator.clipboard.writeText=previous;document.execCommand=exec;
      }
    });
    assert(fallback);
    console.log('Boundaries, reverse, reports, path filters, observer estimates, same-name runs and invalid codes passed');
    for(const label of labels.filter(x=>x.includes('ARM drill'))){
      await open(label);
      const arc=await p.evaluate(()=>{
        const arm=recording.paths.find(p=>p.family==='ARM'&&p.stop>p.start);
        if(!arm)return null;
        inspectWeapon(arm);
        const n=weaponLines.find(h=>h.p===arm)?.xy.length;
        seek((arm.start+arm.stop)/2);
        const m=weaponLines.find(h=>h.p===arm)?.xy.length;
        seek(arm.start-1);
        return [arm.mode,n,m,weaponLines.some(h=>h.p===arm)];
      });
      console.log(label,arc);
      assert(arc&&arc[1]>=2&&arc[2]>=2&&!arc[3]);
    }
    await p.setViewportSize({width:320,height:670});
    assert(await p.evaluate(()=>Array.from(['clock','reverse','play','copyView']).every(id=>{
      const r=$(id).getBoundingClientRect();return r.left>=0&&r.right<=innerWidth&&r.bottom<=innerHeight;
    })));
    assert.deepEqual(errors,[]);
  }finally{await browser.close()}
}
main().catch(e=>{console.error(e);process.exitCode=1});
