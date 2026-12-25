// A content fingerprint finds the same uncompressed log even after a rename or gzip repack.
// CRC is a lookup key, not authentication. A pasted code is data, never script or a path.
const crcTable=Uint32Array.from({length:256},(_,n)=>{
  for(let k=0;k<8;k++)n=n&1?0xedb88320^(n>>>1):n>>>1;
  return n;
});
function crcUpdate(crc,bytes){
  for(let i=0;i<bytes.length;i++)crc=crcTable[(crc^bytes[i])&255]^(crc>>>8);
  return crc;
}
const hex32=n=>(n>>>0).toString(16).padStart(8,'0');
const fingerprints=library.map(([,data])=>{
  if(data.crc)return data.crc;
  const bytes=Uint8Array.from(atob(data.slice(-16)),c=>c.charCodeAt(0));
  if(bytes.length<8)return '';
  return hex32(new DataView(bytes.buffer).getUint32(bytes.length-8,true));
});
let messageTimeout;
function feedback(message){
  const note=$('feedback');
  note.textContent=message;note.hidden=false;clearTimeout(messageTimeout);
  messageTimeout=setTimeout(()=>note.hidden=true,2700);
}
const codeLabel=id=>id&&log.objects.has(id)?log.objects.get(id).name:'';
function viewCode(){
  const event=focusEvent?['events','changes'].map(k=>log[k].indexOf(focusEvent)):null;
  const plane=log.objects.get(selected);
  const position=!knownView()&&plane?.slot&&!plane.shared?sample(plane)?.slice(3,6):null;
  const state={
    eastNorthAgl:position,
    run:library[recording.index][0],clock:clock(now,false,true),asset:selected,name:codeLabel(selected),
    pin:pinned,other:codeLabel(pinned),pov:perspective,field:$('field').checked,
    groundMode:groundOverview()?($('groundAll').checked?'exact':'grouped'):undefined,
    map:[cx,cy,z,fitZoom],follow,followEye,window:[left,span],tab,scope:$('scope').value,
    query:$('search').value,cause,event,views:[...views],off:[...disabled],height:rangeHeight,
    hide:$('sidebar').hidden,speed:$('speed').value,direction,mix:$('mix').checked
  };
  const data={};
  for(const [k,v] of Object.entries(state)){
    if(v==null||v===''||v===false||Array.isArray(v)&&v.length===0)continue;
    data[k]=v;
  }
  const payload=btoa(Array.from(new TextEncoder().encode(JSON.stringify(data)),b=>String.fromCharCode(b)).join(''))
    .replaceAll('+','-').replaceAll('/','_').replace(/=+$/,'');
  return 'PCR1.'+recording.fingerprint+'.'+now+'.'+payload;
}
function reviewCodeDialog(note,code=''){
  $('codeNote').textContent=note;
  $('codeText').value=code;
  if(!$('viewCode').open)$('viewCode').showModal();
  $('codeText').focus();$('codeText').select();
}
async function copyView(){
  if(!log||!$('intro').hidden)return;
  pause();
  const code=viewCode();
  const success=()=>feedback('View copied · '+clock(now,false,true));
  try{await navigator.clipboard.writeText(code);success();return}catch{}
  // Some offline browsers restrict the async clipboard on file: URLs.
  const tmp=el('textarea',document.body);
  tmp.style.cssText='position:fixed;left:-10000px;top:0';tmp.value=code;tmp.select();
  let copied=false;
  try{copied=document.execCommand('copy')}catch{}
  tmp.remove();
  if(copied)success();
  else reviewCodeDialog('Automatic copy was blocked. Press Ctrl+C to copy the selected code.',code);
}
async function restoreCode(input){
  const match=input.trim().match(/^PCR1\.([a-f0-9]{8})\.(-?\d+)\.([a-zA-Z0-9_-]+)$/);
  if(!match||input.length>65536)throw Error('Invalid or incomplete review code.');
  const [,fingerprint,time,payload]=match;
  const v=JSON.parse(new TextDecoder().decode(Uint8Array.from(atob(payload.replaceAll('-','+').replaceAll('_','/')),c=>c.charCodeAt(0))));
  const ms=Number(time);
  if(!v||!Number.isSafeInteger(ms)||!Array.isArray(v.map)||v.map.length!==4||!Array.isArray(v.window)||v.window.length!==2||
    ![...v.map,...v.window].every(Number.isFinite)||v.map[2]<=0||v.map[2]>100||v.map[3]<=0||
    v.map[3]>100||v.map[2]<1e-10||v.map.some(n=>Math.abs(n)>1e12)||
    (v.event&&(!Array.isArray(v.event)||v.event.length!==2||!v.event.every(Number.isSafeInteger)))||
    ['asset','pin','query','scope','pov','cause'].some(k=>v[k]!=null&&typeof v[k]!=='string')||
    v.window[1]<1||!['events','damage','losses','inspect'].includes(v.tab)||
    (v.pov&&['damage','losses'].includes(v.tab))||![v.off||[],v.views||[]].every(a=>Array.isArray(a)&&a.every(x=>typeof x==='string'))||
    (v.views||[]).some(k=>!Object.hasOwn(mapLayers,k)))throw Error('Invalid view settings.');
  const i=recording?.fingerprint===fingerprint?recording.index:fingerprints.indexOf(fingerprint);
  if(i<0)throw Error('Open the matching recording first · '+String(v.run)+' · '+fingerprint);
  pause();
  if(recording?.index!==i){
    $('runs').value=String(i);
    await loadRecording(i);
  }
  if(recording?.fingerprint!==fingerprint||ms<recording.start||ms>recording.end)throw Error('This recording does not match the code.');
  if(v.pov&&!recording.observers.has(v.pov)&&!['own','enemy'].includes(v.pov))throw Error('Unknown observer.');
  now=ms;changeView(v.pov||'',!!v.field);
  if([v.asset,v.pin].some(id=>id&&!log.objects.has(id)&&!(id===v.asset&&v.event)))throw Error('The asset is missing from this view.');
  // A full-history bookmark can carry a longer timeline than this viewer offers.
  // Keep the recorded instant and selection, and fit the available history.
  if(v.window[0]<=log.start&&v.window[0]+v.window[1]>=log.end&&v.window[1]>log.end-log.start)
    v.window=[log.start,log.end-log.start];
  if(!Array.from($('window').options).some(o=>+o.value===v.window[1]))throw Error('Unsupported timeline window.');
  [cx,cy,z,fitZoom]=v.map;[left,span]=v.window;
  $('window').value=String(span);
  $('speed').value=String(v.speed);if(!$('speed').value)$('speed').value='1';
  $('mix').checked=!!v.mix;
  direction=v.direction===-1?-1:1;showPlayback();
  rangeHeight=['low','high'].includes(v.height)?v.height:'auto';
  views.clear();for(const k of v.views||[])views.add(k);
  if(v.groundMode)$('groundAll').checked=v.groundMode==='exact';
  disabled=new Set(v.off||[]);paintViews();filterPanel();
  selected=v.asset||'';pinAsset(v.pin||'');
  if(v.event){
    const [a,b]=v.event;
    let e=a>=0?log.events[a]:log.changes[b];
    if(a>=0&&log.originalEvents&&e?.[1]!==ms){
      const original=log.originalEvents[a];
      if(original?.snapshotTime===ms||original?.[1]===ms)e=original;
    }
    if(!e||e[1]!==ms&&e.snapshotTime!==ms||selected&&!log.objects.has(selected)&&e[3]!==selected&&e[6]!==selected)
      throw Error('This event is missing from the recording.');
    focusEvent=e;
  }
  follow=!!v.follow;followEye=!!v.followEye;
  setTab(v.tab,v.scope);
  $('search').value=v.query||'';cause=v.cause||'';
  $('sidebar').hidden=!!v.hide;
  refresh();
  $('viewCode').close();
  feedback('Restored · '+clock(now,false,true));
}
function restoreInput(code){
  restoreCode(code).catch(e=>reviewCodeDialog(e.message,code));
}
$('copyView').onclick=copyView;
$('restoreView').onclick=()=>{pause();reviewCodeDialog('Paste the code here to return to the recorded view.')};
$('applyCode').onclick=()=>restoreInput($('codeText').value);
$('closeCode').onclick=()=>$('viewCode').close();
window.addEventListener('paste',e=>{
  if(document.querySelector('dialog[open]')||['INPUT','TEXTAREA','SELECT'].includes(e.target.tagName))return;
  const code=e.clipboardData?.getData('text/plain').trim();
  if(code?.startsWith('PCR1.')){e.preventDefault();restoreInput(code)}
});
