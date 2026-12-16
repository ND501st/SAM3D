"""Contact sheet of the latest Unreal pose checks."""
from pathlib import Path
import json
base=Path(__file__).resolve().parents[1]/'out/Fleet/Studio'
entries=json.loads((base/'verified.json').read_text(encoding='utf8'))
groups=json.loads((base/'stage.json').read_text())
assert len(entries)==len(groups)==70
for item in entries:
    item.update(groups[item['id']])
    assert all((base/file).stat().st_size for file in item['views'])
page="""<!doctype html><html lang="en"><meta charset="utf-8"><title>Pannonia • Unreal poses</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
*{box-sizing:border-box}body{margin:auto;width:min(95%,1440px);background:#141b19;color:#ebe9e1;font:15px/1.5 system-ui}
nav{position:sticky;top:0;background:#141b19e8;padding:14px 0;display:flex;align-items:center;gap:10px;flex-wrap:wrap;z-index:2}nav a{margin-right:auto}
a{color:#ffcb85;text-underline-offset:4px}button,select,input{padding:9px;border-radius:5px;background:#2c3933;color:inherit;border:1px solid #61736a;font:inherit;max-width:98%}
input{width:180px}button{cursor:pointer}h1{font-size:clamp(32px,5vw,66px);font-weight:500;letter-spacing:-.04em;margin:10px 0}main{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,470px),1fr));gap:20px;margin-bottom:50px}
article{border-radius:7px;background:#212a26;overflow:hidden;scroll-margin-top:128px}article:target{outline:2px solid #ffcb85}h3,footer{padding:14px 18px;margin:0}h3 a{float:right;font-size:14px;font-weight:400}
.row{display:flex;gap:1px}.row a{width:50%}img{display:block;width:100%}footer,p{color:#bec9c1}small{font:14px ui-monospace,monospace;color:#c7d6c0}#count{min-width:60px}
</style><nav><a href="index.html">← Mission review</a><input type="search" placeholder="Find a model" aria-label="Filter models"><select aria-label="Movement"><option value="">All motion</option><option value="links">Tracks</option><option value="props">Removable props</option><option value="wheels">Wheels</option><option value="turn">Full turns</option><option value="sweep">Sweeps</option></select><span id="count"></span></nav>
<h1>Unreal pose checks</h1>
<p>Each pair uses the same camera. The right view advances the display pose. Click a frame for the original capture or open the model to play the loop. Gallery views use scripted motion on a neutral floor. The separate mission review shows four examples in the live world.</p>
<main></main><script>
const rows=__DATA__,root=document.querySelector('main'),input=document.querySelector('input'),filter=document.querySelector('select');
for(const r of rows){
 const a=document.createElement('article');a.id=r.id;
 const details=['wheels','links','props','turn','sweep'].filter(k=>r[k]).map(k=>r[k]+' '+({turn:'full turn',sweep:'sweep'}[k]||k));
 if(r.id==='pu12m')details.push('8 mast sections');
 a.innerHTML='<h3><a href="../Orbit/index.html#'+r.id+'">Open model ↗</a>'+r.name+'</h3><div class="row">'+r.views.map((src,i)=>'<a href="'+src+'"><img width="1280" height="720" style="height:auto;aspect-ratio:16/9" loading="lazy" src="'+src+'" alt="'+r.id+(i?' moved':' rest')+'"></a>').join('')+'</div><footer><small>'+details.join('  ·  ')+'</small></footer>';
 root.appendChild(a);
}
function update(){
 let n=0;
 Array.from(root.children).forEach((a,i)=>{a.hidden=!!(filter.value&&!rows[i][filter.value])||!(a.id+' '+a.textContent).toLowerCase().includes(input.value.trim().toLowerCase());n+=!a.hidden});
 document.getElementById('count').textContent=n+' / 70';
}
input.oninput=filter.onchange=update;update();document.getElementById(location.hash.slice(1))?.scrollIntoView()
</script></html>"""
(base/'fleet.html').write_text(page.replace('__DATA__',json.dumps(entries)),encoding='utf8')
