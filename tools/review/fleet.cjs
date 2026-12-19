// node tools/review/fleet.cjs viewer.html
// Fixture order: NATO and Pact continuous sessions followed by their strategic campaigns.
const {chromium}=require('playwright');
const {pathToFileURL}=require('node:url');
const assert=require('node:assert/strict');
(async()=>{
 const b=await chromium.launch({channel:'chrome',headless:true});
 try{
 const p=await b.newPage({viewport:{width:1500,height:900}});
 const errors=[];
 p.on('pageerror',e=>errors.push(e.message));
 await p.goto(pathToFileURL(process.argv[2]).href);
 for(let i=0;i<4;i++){
 if(i)await p.selectOption('#runs',String(i));
 await p.waitForFunction(i=>$('intro').hidden&&log.index===i,i);
 if(i<2)assert(await p.evaluate(()=>selected.startsWith('tail/')&&follow&&sample(log.objects.get(selected))[6]==='CAP'));
 if(i>=2)assert(await p.evaluate(()=>follow&&sample(log.objects.get(selected))[6]==='Intercept'));
 await p.click('#ownFlight');
 const result=await p.evaluate(()=>{
   const obj=log.objects.get(selected);
   for(const tail of log.objects.values()){
     if(tail.layer!=='fleet')continue;
     const loss=tail.states.findIndex(v=>v[6]==='Lost');
     if(loss>=0&&loss!==tail.states.length-1)throw Error('Track survives loss '+tail.id);
   }
   const s=obj.states.find((s,i,a)=>s[10]&&(s[5]>500||s[6]==='Ferry'||s[8].includes('Strategic estimate'))&&a[i+1]?.[10]&&a[i+1][1]>s[1]&&
      Math.hypot(a[i+1][3]-s[3],a[i+1][4]-s[4])>1);
   if(!s)return [selected,now,false];
   const t=(s[1]+obj.states[obj.states.indexOf(s)+1][1])/2;
   seek(t);
   return [selected,now,hits.some(hit=>hit.o.id===selected),sample(obj)[6],sample(obj)[5],ownFlightEvents().length];
 });
 console.log(result);assert(result[0].startsWith('tail/'));assert(result[2]);
 }
 assert.deepEqual(errors,[]);
 }finally{await b.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
