"""Build the Pannonia prop library or refresh selected categories."""
import sys, importlib, json, surfaces, mesh, kit

GROUPS={'harvest':'Farm & harvest','fences':'Fences & gates','lighting':'Lights & utilities',
        'signs':'Signs & wayfinding','cargo':'Boxes & freight','timber':'Timber & forestry',
        'bulk':'Piles & bulk goods','steelwork':'Steel & construction','yard':'Workshop & yard','street':'Street & garden'}

def build(wanted):
    if set(wanted)-GROUPS.keys(): raise SystemExit("Unknown category")
    out=mesh.ART
    if '--textures' in sys.argv or not (out/'textures').exists():
        surfaces.build(out/'textures')
    path=out/'catalogue.json'
    rows={m['number']:m for m in json.loads(path.read_text(encoding='utf8'))['models']} if path.exists() else {}
    for i,key in enumerate(GROUPS):
        if wanted and key not in wanted: continue
        group=importlib.import_module(key)
        assert len(group.titles)==20,(key,len(group.titles))
        for j,title in enumerate(group.titles,1):
            number=i*20+j
            slug='p%03d_'%number+title.lower().replace(' ','_').replace('-','_')
            mesh.start()
            kit.rng.seed(198500+number)
            group.draw(j)
            vertices=[v for part in mesh.parts.values() for vs,_ in part.values() for v in vs]
            base=min(v[1] for v in vertices)
            assert -.15<base<.15,(title,base)
            for part in mesh.parts.values():
                for vs,_ in part.values():
                    for q,v in enumerate(vs):
                        vs[q]=(v[0],v[1]-base,*v[2:])
            stats=mesh.save(slug)
            rows[number]=dict(number=number,id=slug,title=title,category=key,group=GROUPS[key],
                              view=getattr(group,'views',{}).get(j,(32,23)),
                              materials=sorted({m for p in mesh.parts.values() for m in p}),**stats)
    manifest=dict(licence='Own',author='SAM3D',units='m',size_axes=['x','y','height'],
                  source='Original scenery art',confidence='estimate',groups=GROUPS,
                  models=[rows[k] for k in sorted(rows)])
    path.write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n',encoding='utf8')

if __name__=='__main__':
    build([s for s in sys.argv[1:] if s!='--textures'])
