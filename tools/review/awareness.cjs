// Browser regression. Uses a tiny synthetic recording with unambiguous wrong, late and missing reports,
// then checks the same invariants on the real campaigns and local exercises bundled in the viewer.
const assert=require('node:assert/strict');
const {pathToFileURL}=require('node:url');
const {chromium}=require('playwright');
const fix=(t,by,key,subject,name,source,seen,status,x,scope='staff',owner='',side='scene')=>
  ['k',t,by,key,subject,'localAir',side,name,source,seen,status,x,250,200,180,740,'estimate',scope,owner];
const rows=[
  ['m',1,'nato',2,0,'Test',0],['f',0,[0,100,0,400]],
  ['n','A','vehicles','own','Launcher A','station',''],
  ['n','B','vehicles','own','Launcher B','station',''],
  ['n','C','vehicles','own','Truck C','truck',''],
  ['n','secret','localAir','enemy','SECRET CALLSIGN','hidden type',''],
  ['s',0,'A',0,0,0,'Deployed',1000,'','',0],
  ['s',0,'B',100,0,0,'Deployed',1000,'','',0],
  ['s',0,'C',500,0,0,'Deployed',1000,'','',0],
  ['s',0,'secret',900,0,0,'Flying',1000,'SECRET LOAD','',1],
  ['s',8000,'secret',1500,0,0,'Destroyed',0,'SECRET CAUSE','',1],
  ['e',8000,'kills','secret','SECRET KILL','SECRET WEAPON','A',1500,0,0,'scene'],
  ['b',0,'own',[50,60,70,80],0],['b',0,'enemy',[50,80,70,90],0],
  fix(1000,'own',1,'secret','Return','A radar',1000,'Detected',301,'local','A'),
  fix(1500,'own',2,'secret','Return','B radar',1500,'Detected',502,'local','B'),
  fix(2000,'own',1,'secret','Recognised type','A radar',1900,'Identified',303,'local','A','enemy'),
  ['l',3000,1],
  fix(4000,'own',3,'secret','Reported bandit','Delayed call',1150,'Reported',550,'staff','','enemy'),
  fix(5000,'own',1,'secret','Recognised type','A radar',5000,'Identified',404,'local','A','enemy'),
  fix(5000,'enemy',4,'A','Suspected launcher','Air reconnaissance',2100,'Reported',265,'staff','','own'),
  ['l',6500,1],['l',7000,2],['l',11000,3],
  ['end',12000]
];
const pack=data=>Buffer.from(data.map(r=>JSON.stringify(r)).join('\n')+'\n');
async function run(){
  const browser=await chromium.launch({channel:'chrome',headless:true});
  try{
    const page=await browser.newPage({viewport:{width:1360,height:840}});
    const errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.on('console',e=>{if(e.type()==='error')errors.push(e.text())});
    await page.goto(pathToFileURL(process.argv[2]).href);
    await page.waitForFunction(()=>$('intro').hidden||!library.length);
    const total=await page.locator('#runs option').count();
    const load=async data=>{
      await page.setInputFiles('#file',{name:'delayed.samlog',mimeType:'application/octet-stream',buffer:pack(data)});
      await page.waitForFunction(()=>$('intro').hidden);
    };
    const mode=async id=>page.evaluate(id=>changeView(id),id);
    const at=async t=>page.evaluate(t=>seek(t),t);
    const mapState=async()=>page.evaluate(()=>hits.filter(h=>h.o?.plot).map(h=>[h.o.name,h.s[3],h.s[6],h.s[11][8]]));
    const checkHidden=async()=>{
      const text=await page.locator('body').innerText();
      assert(!text.includes('SECRET'),text.slice(-500));
      assert(await page.evaluate(()=>!matches.some(e=>e[1]>now||JSON.stringify(e).includes('SECRET'))));
    };
    await load(rows);
    await page.evaluate(()=>{seek(1800);inspect('A')});
    await page.locator('#summary .look').click();
    assert.deepEqual(await mapState(),[['Return · #1',301,'Detected','A radar']]);
    await checkHidden();
    await page.click('[data-tab="inspect"]');
    await page.fill('#search','Recognised');
    assert.equal(await page.evaluate(()=>items.length),0);
    await page.fill('#search','');
    await page.click('[data-tab="events"]');
    await page.click('#next');
    assert.equal(await page.evaluate(()=>now),2000);
    assert.deepEqual(await mapState(),[['Recognised type · #1',303,'Identified','A radar']]);
    // Run backwards across the identification, then change direction without stopping.
    await page.selectOption('#speed','0.5');
    await page.click('#reverse');
    await page.waitForFunction(()=>now<2000);
    await page.keyboard.press('Space');
    assert.deepEqual(await mapState(),[['Return · #1',301,'Detected','A radar']]);
    await checkHidden();
    const paused=await page.evaluate(()=>now);
    await page.keyboard.press('Space');
    await page.waitForFunction(t=>now<t,paused);
    await page.click('#play');
    await page.waitForFunction(()=>now>=2000);
    await page.click('#play');
    assert.equal((await mapState())[0][0],'Recognised type · #1');
    // An explicit restart at a boundary wraps once. Reaching the boundary auto-pauses.
    await page.selectOption('#speed','21600');
    await at(0);
    await page.keyboard.press('r');
    await page.waitForFunction(()=>now===log.start&&!$('reverse').classList.contains('running'));
    await page.click('#play');
    await page.waitForFunction(()=>now===log.end&&!$('play').classList.contains('running'));
    await page.selectOption('#speed','1');
    await at(3000);
    assert.deepEqual(await mapState(),[]);
    assert(await page.evaluate(()=>matches.at(-1)[4].includes('Contact lost')&&!matches.some(e=>e[2]==='kills')));
    await at(5000);
    assert(await page.evaluate(()=>matches.at(-1)[4].includes('Reacquired')));
    await at(1800);
    const earlier=await mapState();
    for(const id of ['B','A','B','A']){
      await mode(id);
      assert.equal((await mapState())[0][1],id==='B'?502:301);
      await checkHidden();
    }
    assert.deepEqual(await mapState(),earlier);
    await mode('C');
    assert.deepEqual(await page.evaluate(()=>hits.map(h=>h.o.id)),['C']);
    assert.match(await page.locator('#basis').innerText(),/Self only/);
    await page.click('#truth');
    await page.click('#perspective');
    await page.getByRole('button',{name:'Pannonia',exact:true}).click();
    assert.deepEqual(await mapState(),[]);
    await page.check('#field');
    assert.equal((await mapState()).length,2);
    await page.uncheck('#field');
    await at(3999);
    assert.deepEqual(await mapState(),[]);
    await at(4000);
    const reported=[['Reported bandit',550,'Reported','Delayed call']];
    assert.deepEqual(await mapState(),reported);
    await page.evaluate(()=>inspect('plot/3'));
    assert.match(await page.locator('#summary').innerText(),/Observed[\s\S]*Received/);
    await at(8200);
    assert.deepEqual(await mapState(),reported);
    await checkHidden();
    await at(11000);
    assert.deepEqual(await mapState(),[]);
    await at(0);
    assert.equal(await page.evaluate(()=>selected),'');
    assert(!(await page.locator('body').innerText()).includes('Reported bandit'));
    await mode('enemy');await at(5000);
    assert.deepEqual(await mapState(),[['Suspected launcher',265,'Reported','Air reconnaissance']]);
    assert.deepEqual(await page.evaluate(()=>log.front[0][2]),[50,80,70,90]);
    await mode('own');
    assert.deepEqual(await page.evaluate(()=>log.front[0][2]),[50,60,70,80]);
    await mode('');
    await page.evaluate(()=>setTab('events','contacts'));
    assert(await page.evaluate(()=>matches.some(e=>e[4].includes('Contact lost'))));
    await page.evaluate(()=>{seek(5200);inspect('secret')});
    assert.match(await page.locator('#summary').innerText(),/Pannonia/);
    // Two observers see different fixes. The subject is far away from both of those fixes.
    const methods=['search','echo','track','optic','eye'];
    const sampleRows=rows.filter(r=>!['k','l','end'].includes(r[0]));
    for(let n=0;n<methods.length;n++){
      const t=(n+1)*1000;
      sampleRows.push([...fix(t,'own',n+1,'secret','Return','A sight',t,'Detected',301+n,'local','A'),methods[n]]);
      sampleRows.push(['l',t+800,n+1]);
    }
    const bearing=fix(6000,'own',6,'secret','Bearing','A sight',6000,'Detected',null,'local','A');
    bearing[12]=bearing[13]=null;
    sampleRows.push([...bearing,'optic',90000],['l',6800,6],
      [...fix(1100,'own',7,'secret','Return','B sight',1100,'Detected',601,'local','B'),'search'],
      ['l',5800,7],['end',12000]);
    await load(sampleRows);
    const lineState=()=>page.evaluate(()=>sensorLines.map(l=>[l.k,l.source.id,l.s[3],l.bearing]));
    await page.evaluate(()=>{cx=300;cy=125;z=.5;seek(1100)});
    assert.equal((await lineState()).length,2);
    await mode('own');
    assert.deepEqual(await lineState(),[]);
    await mode('A');
    for(const i of [4,0,3,1,2,0]){
      const t=(i+1)*1000;
      await at(t);
      assert.deepEqual(await lineState(),[[methods[i],'A',301+i,false]]);
      assert(await page.evaluate(()=>{
        const line=sensorLines[0];
        return Math.abs(line.tx-line.x-z*line.s[3])<1e-6&&
          nearSensor((line.x+line.tx)/2,(line.y+line.ty)/2)?.o.plot;
      }));
      await checkHidden();
      await at(t+800);assert.deepEqual(await lineState(),[]);
    }
    await at(6200);
    assert.deepEqual(await lineState(),[['optic','A',null,true]]);
    assert(await page.evaluate(()=>Math.abs(sensorLines[0].tx-sensorLines[0].x-50)<1e-6));
    await page.click('#layers');
    await page.getByLabel('Optical / TV',{exact:true}).uncheck();
    assert.deepEqual(await lineState(),[]);
    await at(1500);
    assert.deepEqual(await lineState(),[['search','A',301,false]]);
    await page.getByLabel('Show lines',{exact:true}).uncheck();
    assert.deepEqual(await lineState(),[]);
    await page.click('#layers');
    await page.click('#clock');
    await page.fill('#timeInput','D01 00:00:04.250');
    await page.press('#timeInput','Enter');
    assert.equal(await page.evaluate(()=>now),4250);
    await checkHidden();
    console.log('Passed five sensor methods, bearing only, delayed visibility, observer isolation, time entry and filtering');
    await load(rows.filter(r=>['m','s','n','e','end'].includes(r[0])));
    assert(await page.locator('#perspective').isHidden());
    assert.equal(await page.evaluate(()=>log.events.length),1);
    console.log('Passed delay, identity, wrong fix, loss, reacquisition, no feed, local toggle, rewind, switch and old-format tests');
    for(let i=0;i<total;i++){
      await page.selectOption('#runs',String(i));
      await page.waitForFunction(()=>$('intro').hidden);
      const report=await page.evaluate(()=>{
        if(!recording.aware)return 'legacy';
        const errors=[];
        const test=id=>{
          changeView(id);
          const stamp=()=>JSON.stringify(hits.map(h=>[h.o?.id,h.o?.name,h.s?.slice(3,7)]));
          const t=now, visible=stamp();
          seek(log.end);seek(log.start);seek(t);
          if(visible!==stamp())errors.push('seek '+id);
          for(const h of hits){
            if(!h.o||!h.s||h.s[1]>now||!h.o.plot&&h.o.side!==log.side)errors.push('unreported '+id);
            if(h.o?.plot&&h.o.viewer!==log.side)errors.push('wrong side');
          }
          if(matches.some(e=>e[1]>now||e[11]))errors.push('future or raw signals');
        };
        test('own');test('enemy');
        const demo=library[+$('runs').value][0];
        if(demo==='new-nato-6'&&recording.m[3]===6&&log.end===336*H){
          // A different combat resolver changes when the first strike is ordered.
          // Retain the previous recording as a supported fixture.
          const strike=recording.events.find(e=>e[2]==='kills'&&e[3]==='dombas_heliport');
          const booked=strike?.snapshotTime??strike?.[1];
          const impact=strike?.[1];
          if(booked===13*H&&impact!==46134297)errors.push('Dombas impact time');
          if(booked!==13*H&&booked!==44*H)errors.push('unexpected Dombas assessment fixture');
          changeView('');seek(impact);inspect('dombas_heliport');
          const compare=[...$('summary').querySelectorAll('button')].find(b=>b.textContent==='See plot');
          if(!compare)errors.push('missing assessment link');
          else{
            compare.click();
            if(perspective!=='enemy'||now!==impact||!$('summary').innerText.includes('estimated function 100%'))
              errors.push('Dombas at damage step');
            seek(booked+H-1);
            if($('summary').innerText.includes('Destruction claimed'))errors.push('pilot report arrived early');
            seek(booked+H);
            if(!$('summary').innerText.includes('estimated function 46%')||!$('summary').innerText.includes('Destruction claimed'))
              errors.push('pilot report missing');
            seek(booked);
            if($('summary').innerText.includes('Destruction claimed'))errors.push('claim leaked into past');
          }
        }
        if(demo==='scene'||demo==='unreal'&&recording.aware){
          const loss=recording.events.find(e=>e[2]==='kills'&&e[4].includes('aim7f'));
          if(!loss||!isDead(sample(recording.objects.get(loss[3]),loss[1]))||
            isDead(sample(recording.objects.get(loss[3]),loss[1]-1)))errors.push('fighter kill time');
        }
        if(demo==='optics'||demo==='unreal-tv'){
          changeView('');seek(log.end);inspect('Station/a/1',null,false);
          const lastPlot=$('summary').querySelector('.lastPlot');
          if(!lastPlot||!$('summary').innerText.includes('Missile 1'))errors.push('missing Osa kill attribution');
          else{
            lastPlot.click();
            if(perspective!=='Station/post'||now>=422750||!selected.startsWith('plot/'))errors.push('wrong shooter view');
          }
          changeView('Station/post');seek(393350);fitMap();
          if(sensorLines.length!==1||sensorLines[0].k!=='optic'||!sensorLines[0].s[8].includes('command board'))
            errors.push('optical tracking with board range');
          seek(422750);if(sensorLines.length)errors.push('optical track did not end');
          seek(393349);if(sensorLines.length)errors.push('future TV track');
        }
        if(demo==='guns'){
          const loss=recording.events.find(e=>e[2]==='kills'&&e[4].includes('Jackal21-1'));
          if(!loss||loss[6]!=='Station/gun/zu23_plant'||!loss[4].includes('shell_23_zu23'))errors.push('gun kill attribution');
          else{
            changeView('');seek(loss[1]);inspect(loss[3],null,false);
            const link=$('summary').querySelector('.lastPlot');
            if(!link||!$('summary').innerText.includes('Destroyed'))errors.push('missing destroyed state or prior sight');
            else{
              link.click();
              if(perspective!==loss[6]||now>=loss[1]||$('summary').innerText.includes('Jackal21-1'))
                errors.push('gun sight links to hidden identity or wrong time');
            }
          }
          const eye=recording.sensors.find(o=>o.observer.includes('/gun/zu23')&&o.states[0][11][19]==='eye');
          const radar=recording.sensors.find(o=>o.observer.includes('/gun/')&&o.states[0][11][19]==='track');
          for(const o of [eye,radar]){
            if(!o){errors.push('missing gun pass');continue}
            changeView(o.observer);seek(o.states[0][1]);fitMap();
            if(!sensorLines.some(l=>l.plot.id===o.id&&l.s[8].includes('Gun pass')))errors.push('missing gun sight');
            seek(o.states[0][1]-1);if(sensorLines.some(l=>l.plot.id===o.id))errors.push('gun contact too early');
          }
        }
        if(demo==='linked'){
          seek(210000);
          const losses=recording.events.filter(e=>e[2]==='kills');
          if(new Set(losses.map(e=>recording.objects.get(e[3])?.name)).size!==losses.length||losses.length!==4)
            errors.push('linked loss mirror '+losses.length);
          for(const e of losses){
            const mirror=recording.objects.get(e[3])?.mirror;
            if(!mirror||!recording.casualties.get(mirror)?.includes(e)||
               !isDead(sample(recording.objects.get(mirror),e[1])))errors.push('mirrored casualty '+e[3]);
          }
          const counts=[], sensors=[];
          for(const id of ['Post/post','Osa 21/post','Post/v/22','Post/v/24']){
            changeView(id);
            fitMap();sensors.push(sensorLines.map(l=>l.k).join('/'));
            counts.push(log.tracks.filter(o=>{const s=sample(o);return s&&!inactive(s)}).length);
          }
          if(sensors.join()!==',search/search/search/search,track,track')errors.push('linked sensors '+sensors);
          if(counts.join()!=='5,4,1,1')errors.push('linked observers '+counts);
        }
        for(const type of ['army','formation','regiment','desk','vehicle','pilot','station']){
          const obs=[...recording.observers.values()].find(o=>o.type===type&&available(o));
          if(obs)test(obs.id);
        }
        const all=[...recording.plots.values()];
        const span=all.find(o=>o.id.startsWith('plot/R')&&o.states.some(away));
        if(span){
          changeView(span.observer);
          const start=span.states[0][1], end=span.states.find(away)[1];
          seek(start);
          if(!hits.some(h=>h.o?.id===span.id)&&span.states[0][3]!=null){
            const active=sample(log.objects.get(span.id));
            if(!active||inactive(active))errors.push('coverage missing');
          }
          seek(end);if(hits.some(h=>h.o?.id===span.id))errors.push('coverage did not end');
        }
        if(library[+$('runs').value][0]==='pu12m battery'){
          seek(200000);changeView('Station/v/22');
          if(!log.tracks.length||log.tracks.some(o=>o.observer!=='Station/launcher/22'))errors.push('wrong sensor');
        }
        changeView('');
        return {errors,mode:log.m[5],plots:all.length,changes:log.changes.length};
      });
      if(report!=='legacy')assert.deepEqual(report.errors,[]);
      console.log(i+1,report);
    }
    assert.deepEqual(errors,[]);
  }finally{await browser.close()}
}
run().catch(e=>{console.error(e);process.exitCode=1});
