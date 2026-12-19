// node tools/review/ground.cjs "Pannonia Review.html" (first two runs are full ground campaigns)
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const assert=require('node:assert/strict');
(async()=>{
 const b=await chromium.launch({channel:'chrome',headless:true});
 try{
  const p=await b.newPage({viewport:{width:1500,height:900}});
  const errors=[];
  p.on('pageerror',e=>{errors.push(e.message);console.error(e.message)});
  await p.goto(pathToFileURL(process.argv[2]).href);
  for(let i=0;i<2;i++){
   if(i)await p.selectOption('#runs',String(i));
   await p.waitForFunction(i=>$('intro').hidden&&log.index===i,i,{timeout:120000});
   const result=await p.evaluate(()=>{
    seek(log.m[6],true);
    inspect('force/mrd_9');
    const roster=log.hulls.get(selected);
    const tanks=roster.filter(o=>o.kind==='t55'&&sample(o));
    const tank=tanks[0];
    const select=[...$('summary').querySelectorAll('select')].find(s=>[...s.options].some(o=>o.value===tank.id));
    if(!select)throw Error('missing vehicle selector');
    select.value=tank.id;select.dispatchEvent(new Event('change'));
    const plotted=hits.some(h=>h.o?.id===tank.id)&&selected===tank.id;
    const lost=[...log.objects.values()].find(o=>o.id.startsWith('gv/')&&o.states.length>1&&isDead(o.states.at(-1)));
    const time=lost.states.at(-1)[1];
    inspect(lost.id);seek(time,true);
    const dead=isDead(sample(lost))&&$('summary').textContent.includes('Condition history');
    const kill=log.events.find(e=>e[2]==='kills'&&e[3]===lost.id);
    if(!kill||kill[1]!==time||lossGroup(kill)!=='hulls')throw Error('ground loss mismatch');
    seek(time-1,true);
    const rewound=!isDead(sample(lost));
    seek(log.end,true);
    const final=sample(lost);
    return {end:log.end,tanks:tanks.length,plotted,dead,rewound,stable:final[1]===time&&isDead(final),lost:lost.id};
   });
   console.log(result);
   assert.equal(result.tanks,156);
   assert(result.plotted&&result.dead&&result.rewound&&result.stable);
  }
  assert.deepEqual(errors,[]);
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
