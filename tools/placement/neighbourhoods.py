"""Civilian river terminals and additional uses on surveyed free plots."""
import cmath
import json
import math
from collections import defaultdict
from geometry import Index, Rect, xy
from library import ROOT, draw

ROADS = {"road", "main_road"}


class Neighbourhoods:
    def __init__(self, plan):
        self.p = plan
        self.lib = plan.lib
        self.quays = []
        self.cover = Index(24)
        self.sites = []
        data = json.loads((ROOT/"data/maps/pannonia.json").read_text(encoding="utf8"))
        port = next(a for a in data["landmarks"] if a["id"]=="capital_port")
        self.capital_port = 1000*complex(port["east_km"],port["north_km"])

    def surface(self, key, asset, rect, z, role="ground"):
        # Draped underlays share a parcel with objects resting on them.
        self.p.emit(key, asset, role, rect.p, z, rect.u, span_m=[round(rect.w,4),round(rect.d,4)],
                    u_repeat=round(rect.w/self.lib.items[asset]["size"][0],5))

    def shore(self):
        # Left-handed stretches are reversed so local +Y always points inland.
        options = []
        centres = [t for t in self.p.towns if t.kind != "village"]
        for name,kind,width,points in self.p.layout.lines:
            if kind != "water" or width < 50:
                continue
            for i in range(1,len(points)-1):
                x,y,z = points[i]
                p = complex(x,y)
                if i % 3 or self.p.on_bridge(p,170):
                    continue
                a = complex(*points[i-1][:2])
                b = complex(*points[i+1][:2])
                if min(abs(p-a),abs(b-p))<.01 or abs(b-a)<1 or abs((p-a)/abs(p-a)-(b-p)/abs(b-p))>.045:
                    continue
                house = min(centres,key=lambda t:abs(t.p-p))
                # A freight landing needs a market or a nearby transport crossing.
                distance = abs(house.p-p)
                if distance > house.radius+5600 and not self.p.on_bridge(p,1350):
                    continue
                for sign in (-1,1):
                    u = sign*(b-a)/abs(b-a)
                    q = p+1j*u*width/2
                    end = q+1j*u*84
                    road = self.p.net.nearby(end,480,ROADS)
                    if not road or ((road[0]-end)*u.conjugate()).imag < -2:
                        continue
                    score = abs(road[0]-end)+.045*distance
                    if house.name=="capital":
                        score += .18*abs(q-self.capital_port)
                    options.append((score,house,name,q,u,z,road))
        for _,town,river,q,u,stage,road in sorted(options,key=lambda v:v[0]):
            if any(abs(q-complex(*a["xy"])) < 3400 for a in self.quays):
                continue
            if sum(a["place"]==town.name for a in self.quays) >= (2 if town.kind=="city" else 1):
                continue
            # Keep a clear working apron, central approach, mooring envelope
            # and a continuous drivable route to the nearest existing road.
            apron = Rect(q+1j*u*21,u,112,35)
            ramp = Rect(q+1j*u*61,u,11,46)
            end = q+1j*u*84
            tip,line = road
            length = abs(tip-end)
            if length<1 or self.p.free(apron) or self.p.free(ramp):
                continue
            spur = Rect((tip+end)*.5,(tip-end)/length,length,6)
            if self.p.net.conflicts(spur,line.name) or any(spur.overlaps(r,.3) for r in
                    self.p.reserved.around(spur.p,spur.radius()+1)):
                continue
            berth = Rect(q-1j*u*10,u,102,22)
            if any(seg.kind!="water" and berth.overlaps(seg.rect,4.) for seg in
                   self.p.net.index.around(berth.p,berth.radius()+5)):
                continue
            deck,foot,path = [self.p.layout.probe(r,True) for r in (apron,ramp,spur)]
            if any(isinstance(s,str) for s in (deck,foot,path)):
                continue
            join = self.p.layout.probe(Rect(end,u,9,1))
            height = stage + 1.45
            if isinstance(join,str) or abs(height-join[0])>4.05 or deck[0]+deck[1]>height-.1:
                continue
            if foot[1]>2.6 or path[1]>.08*length+.12:
                continue
            # Reject bends and check the water is still under the entire barge.
            if not all(self.p.net.nearby(q+u*complex(t,-10),self.width_at(q)-3,{"water"})
                       for t in (-44,-22,0,22,44)):
                continue
            key = f"port/{river}/{round(q.real)}/{round(q.imag)}"
            # A neighbouring district can add its own landing without
            # changing the cargo or the sawmill in an existing town.
            mode = "cargo" if town.kind=="city" else ("timber" if draw(town.name,"wharf")>.5 else "bulk")
            if mode=="cargo" and any(a["place"]==town.name for a in self.quays):
                mode="timber"
            self.quays.append(dict(key=key,place=town.name,river=river,xy=xy(q),
                                   angle=cmath.phase(u),stage=stage,deck=height,mode=mode))
            for r in (apron,ramp,spur,berth):
                self.p.reserve(r)
            self.surface(key+"/drive","R016",spur,path[0],"port_drive")
            # The crane travels beside the water. No cargo in the central
            # vehicle aisle or between the crane legs.
            solids=[]
            def dock(asset,x,y,program):
                row=self.lib.items[asset]
                facts=frozenset(program.split())
                if asset not in self.lib.eligible(asset[0],"industrial",row["slot"],facts):
                    raise ValueError((asset,program))
                rect=Rect(q+u*complex(x,y),u,*row["size"][:2])
                if abs(x)-rect.w/2<5 or abs(x)+rect.w/2>55 or y-rect.d/2<7 or y+rect.d/2>37:
                    return
                if any(rect.overlaps(o,.45) for o in solids):
                    return
                solids.append(rect)
                self.p.emit(f"{key}/deck/{len(solids)}",asset,"dock",rect.p,height+.015,u,
                            zone="industrial",facts=sorted(facts),quay=key)
            dock("B089",-29,26,"wharf water")
            if mode=="cargo":
                dock("B088",30,24,"cold_store")
            elif mode=="timber":
                dock("B083",31,27,"water sawmill")
            kits={"cargo":("P082","P085","P086","P097","P098","P099","P166","P167"),
                  "timber":("P101","P102","P120","P138"),
                  "bulk":("P125","P126","P127","P128","P135","P139")}
            for i in range(12):
                stock=kits[mode] if i>=6 else kits["cargo"]
                dock(stock[i%len(stock)],(-49 if i<6 else 9)+(i%6)*7.7,10.4,
                     {"cargo":"","timber":"sawmill","bulk":"aggregate"}[mode])
            if mode=="bulk":
                for i in range(3):
                    dock(kits["bulk"][i],14+15*i,25,"aggregate")
            if len(self.quays)>=7:
                break

    def width_at(self,p):
        hit=self.p.net.nearby(p,72,{"water"})
        return hit[1].width/2 if hit else 0

    @staticmethod
    def paving(zone,p,use):
        # A neighbourhood shares its stock of paving. Older centres have
        # sett work, small squares sometimes keep the original river cobbles.
        block=(math.floor(p.real/175),math.floor(p.imag/175))
        value=draw("paving",zone,block)
        if use=="works":
            return "R003" if value<.6 else "R002" if value<.8 else "R008"
        if use=="square":
            return "R004" if value<.62 else ("R007" if zone=="city" else "R005")
        if zone=="village":
            return "R005" if value<.63 else "R008"
        if use=="estate":
            return "R007" if value<.53 else "R003" if value<.82 else "R001"
        return "R004" if value<.37 else "R006" if value<.49 else "R007"

    def pad(self,key,code,zone,facts,point,u,forecourt=5.,style="R007"):
        """A real new parcel. The building and its court must both fit."""
        m=self.lib.items[code]
        if code not in self.lib.eligible("B",zone,m["slot"],frozenset(facts)):
            return False
        w,d,_=m["size"]
        area=Rect(point-u*1j*forecourt*.5,u,w+2.4,d+forecourt+1.5)
        if self.p.free(area,.75):
            return False
        sample=self.p.layout.probe(area,True)
        if isinstance(sample,str) or sample[1]>.32:
            return False
        base=self.p.layout.probe(Rect(point,u,w,d),True)
        if isinstance(base,str) or base[1]>.24:
            return False
        self.p.reserve(Rect(point,u,w,d))
        # A prime walking path always remains open to the centre of the facade.
        self.p.reserve(Rect(point-u*1j*(d+forecourt)/2,u,3.,forecourt+1.))
        self.cover.insert(area,area.p,area.p,area.radius())
        self.p.emit(key,code,"infill",point,base[0],u,zone=zone,facts=sorted(facts))
        if zone in ("town","village","city"):
            style=self.paving(zone,point,"front")
        self.surface(key+"/court",style,area,sample[0])
        self.sites.append((key,code,zone,point,u,w,d))
        return True

    def streets(self):
        frontages=defaultdict(list)
        for name,parts in sorted(self.p.net.roads.items()):
            source=self.p.net.sources[name]
            if not source.startswith("street_"):
                continue
            place=source[7:].rsplit("_",1)[0]
            start,end=parts[0].a,parts[-1].b
            length=abs(end-start)
            if length<36:
                continue
            u=(end-start)/length
            for t in (.5,.25,.75):
                for side in (1,-1):
                    frontages[place].append((start+t*(end-start),side*u,parts[0].width*.5))
        for town in self.p.towns:
            zone=town.kind
            # Different-sized catchments support different public services.
            if zone=="village":
                uses=["019 post","018 school","022 inn","023 meeting_hall","021 fire_station","020 chapel","026 almshouse"]
                uses.sort(key=lambda s:draw(town.name,s))
                uses=uses[:2 if town.radius<600 else 4]
                if self.p.chance(town.name,"orchard",.46):
                    uses.append("010 orchard")
            elif zone=="town":
                uses=["038 shopping_street","035 library","032 cinema","004 market","039 bank","033 hotel",
                      "037 exchange","044 club","031 shopping_street","041 shopping_street",
                      "042 shopping_street","045 shopping_street"]
                if town.name!="kesmark":
                    uses[1:]=sorted(uses[1:],key=lambda s:draw(town.name,s))
                uses=uses[:5+int(draw(town.name,"retail")*8)]
            else:
                uses=["060 market","052 hospital","053 district_office","055 theatre","058 hotel",
                      "063 college","051 campus storeys_6","059 bus_terminal","057 pool","062 bookshop","061 press",
                      "038 shopping_street","031 shopping_street","041 shopping_street",
                      "042 shopping_street","045 shopping_street","050 storeys_3","049 storeys_4",
                      "048 storeys_6"]
            candidates=sorted(frontages[town.name],key=lambda f:abs(f[0]-town.p))
            for purpose in uses:
                number,*needs=purpose.split()
                fact=needs[0]
                code="B"+number
                w,d,_=self.lib.items[code]["size"]
                key=f"district/{town.name}/{fact}/{code}"
                space=8 if zone=="city" else 6
                for p,u,r in candidates[:800]:
                    if code=="B051" and not any(k=="B063" and abs(c-p)<190 for key0,k,zone0,c,*extent in self.sites):
                        continue
                    if abs(p-town.p)>town.radius or any(abs(p-q)<w*.5+10 for q in self.centres[town.name]):
                        continue
                    # On a through street pick the building line, not the street centre.
                    centre=p+u*1j*(r+2+space+d/2)
                    if self.pad(key,code,zone,needs,centre,u,space,"R005" if zone=="village" else "R007"):
                        self.centres[town.name].append(p)
                        break
            if zone!="village":
                self.square(town,candidates)
            elif self.p.chance(town.name,"well",.65):
                self.village(town,candidates)

    def square(self,town,candidates):
        # Setts, perimeter stalls and trees leave the middle of the square open.
        for width,depth in ((40,25),(32,20),(23,16)):
            for p,u,r in candidates[:220]:
                y=1j*u
                centre=p+y*(r+1.25+depth*.5)
                rect=Rect(centre,u,width,depth)
                if self.p.free(rect) or self.covered(rect):
                    continue
                sample=self.p.layout.probe(rect,True)
                if isinstance(sample,str) or sample[1]>.4:
                    continue
                self.cover.insert(rect,centre,centre,rect.radius())
                key=f"square/{town.name}"
                self.surface(key,self.paving(town.kind,centre,"square"),rect,sample[0])
                for side in (-1,1):
                    self.surface(key+f"/border/{side}","R006",
                                 Rect(centre+u*side*(width/2-1.8),u,1.15,depth),sample[0],"border")
                    for j in range(3):
                        q=centre+u*complex(side*(width*.5-4),depth*(j-1)*.27)
                        self.p.prop(key+f"/produce/{side}/{j}","P196",q,-side*y,"stall")
                    # Keep the guard and the sapling in the outer strip
                    # between two stalls, outside the pavement through route.
                    if depth>=20:
                        for j in (-1,1):
                            q=centre+u*complex(side*(width*.5-1.75),depth*j*.148)
                            self.p.prop(key+f"/tree/{side}/{j}","P199",q,u,"sapling")
                    for j in range(2):
                        q=centre+u*complex(side*(width*.5-1.7),(j-.5)*(depth-2.4))
                        lamp=("P041","P047","P048")[int(draw(town.name,"promenade")*3)]
                        self.p.prop(key+f"/lamp/{side}/{j}",lamp,q,u,"promenade")
                for i,code in enumerate(("P192","P193","P080","P181","P188","P187")):
                    q=centre+u*complex((i%3-1)*4,(1 if i<3 else -1)*(depth/2-1.5))
                    self.p.prop(key+f"/fixture/{i}",code,q,u,"plaza")
                self.p.reserve(rect)
                self.squares.append(dict(place=town.name,xy=xy(centre),angle=cmath.phase(u),width=width,depth=depth))
                return

    def covered(self,r):
        return any(r.overlaps(v,.2) for v in self.cover.around(r.p,r.radius()+1))

    def outbuildings(self,sites):
        # Use existing plant and farm axes. Each recipe describes a particular
        # activity with its own building and the supplies it handles.
        for b,zone,_,street,facts in sites:
            if zone=="farm" and b.part=="farm" and abs(b.length-14)<.01:
                kinds=["066","067","071 machinery","072 dairy","073 cattle","074","076 horticulture",
                       "077 feed","078 packing","080 cooperative_office","006","007 silo_pad"]
                if self.p.net.nearby(b.p,180,{"water"}):
                    kinds.append("082 irrigation")
                uses=[kinds[int(draw(b.key,"crop")*len(kinds))]]
                offsets=[(45,0),(-45,0),(0,42),(0,-42),(52,36),(-52,-36)]
                # Outlying mixed farms occasionally support a second household.
                # Keep water-dependent operations on a surveyed dry bank.
                if self.p.chance(b.key,"second household",.085) and not self.p.zone_at(b.p,self.p.towns):
                    uses.append("065")
                if self.p.net.nearby(b.p,135,{"water"}) and "082 irrigation" not in uses:
                    uses.append("082 irrigation")
            elif zone=="industrial":
                place=self.p.zone_at(b.p,self.p.works)
                if not place or place.name in self.works_done or place.kind!="factory":
                    continue
                self.works_done.add(place.name)
                # Sector follows the works across districts and seed changes.
                industries={"place_starov_factory":"084 brickworks","place_kamenec_factory":"087 flour",
                            "place_novy_most_factory":"096 foundry","place_zelezna_factory":"092 textiles"}
                uses=[industries.get(place.name,"086 water_tower"),"098 weighbridge"]
                if "092 textiles" in uses:
                    uses.append("100 spinning")
                if "084 brickworks" in uses:
                    uses.append("085 glassworks")
                if place.name=="kesmark_sugar":
                    uses=["009 boiler_plant","098 weighbridge"]
                offsets=[(x,y) for x in (92,-92,138,-138) for y in (0,42,-42,95,-95)]
                if place.name=="csepely_works":
                    # Search the perimeter of the whole courtyard, including
                    # the far side of the older halls. Keep the service loop.
                    uses=["098 weighbridge"]
                    campus=[(x,y) for x in range(-190,191,10) for y in range(-190,191,10)
                            if math.hypot(x,y)<min(208,place.radius)]
                    offsets=sorted(campus,key=lambda a:abs(complex(*a)))

            elif zone=="station" and b.part=="station" and "rail" in facts:
                uses=["043 rail","007 silo_pad"]
                offsets=[(x,y) for x in (-55,52,-87,110,-121) for y in (0,32,-35,51)]
            else:
                continue
            for use in uses:
                number,*programme=use.split()
                code="B"+number
                for dx,dy in offsets:
                    origin=place.p if zone=="industrial" and place.name=="csepely_works" else b.p
                    q=origin+b.u*complex(dx,dy)
                    if code=="B082" and not self.p.net.nearby(q,80,{"water"}):
                        continue
                    if code=="B043" and not self.p.net.nearby(q,50,{"rail"}):
                        continue
                    if self.pad(f"{b.key}/annex/{code}",code,zone,programme,q,b.u,6,
                                "R008" if zone=="farm" else "R003"):
                        break

    def court_objects(self):
        sets={
            "B010":["017","038"],"B019":["191","077"], "B018":["077","058"], "B022":["058","195"],
            "B023":["077"], "B026":["183"], "B038":["185","184","197","185","184"],
            "B004":["196","081","083","096"], "B060":["196","083","196","096"],
            "B033":["192","181"],"B035":["181","194"],"B032":["192","188"],
            "B059":["072","181","186"],"B062":["181","187"],"B039":["187","188"],
            "B071":["178","161","163"],"B072":["016","016"],"B073":["020","015","039"],
            "B074":["015","020"],"B078":["081","083"],"B009":["121","131","124"],
            "B096":["132","143"],"B085":["100","100"],"B043":["053","111"],
            "B008":["153","154","147"],"B098":["156","157","158"]
        }
        for key,code,zone,p,u,w,d in self.sites:
            if zone in ("farm","industrial"):
                # A tool leaning on a long wall, away from the forecourt.
                tool="P176" if zone=="farm" else "P116"
                self.p.prop(key+"/tool",tool,p+u*complex(.24*w,d*.5+.37),-u,"rear")
            if code=="B096":
                self.p.prop(key+"/slag","P132",p+u*complex(-.25*w,d*.5+3.2),-u,"stock")
            if code in ("B008","B009","B096"):
                # The feed to the workshop follows its side wall.
                for j in (-1,1):
                    q=p+u*complex(w*.5+3.2,j*(d*.5+4.))
                    self.p.prop(key+f"/line/{j}","P052",q,1j*u,"pole")
            if code in ("B073","B074","B098"):
                gate="P031" if code=="B098" else "P028"
                # Open leaf stored parallel to the right of the vehicle lane.
                self.p.prop(key+"/return",gate,p+u*complex(4.,-d*.5-3.25),1j*u,"return")
            for i,prop in enumerate(sets.get(code,())):
                a="P"+prop
                if zone not in self.lib.items[a]["zones"].split():
                    continue
                x=(-1 if i%2==0 else 1)*min(w*.5-1,3.+(i//2)*2.7)
                pos=p+u*complex(x,-d*.5-2.7)
                self.p.prop(f"{key}/court/{i}",a,pos,u,"court")
    def gardens(self,sites):
        for b,zone,_,street,facts in sites:
            # Faces are quantised to the house axes, even round a street bend.
            if street and abs(street[0]-b.p)>1:
                offset=(street[0]-b.p)/b.u
                outward=b.u*1j**round(cmath.phase(offset)*2/math.pi)
            else:
                outward=-1j*b.u
            u=1j*outward
            span=Rect(b.p,b.u,b.length,b.width)
            if zone in ("industrial","station","farm") or b.use in (1,2,3):
                # The visible skirt of the working surface is narrow at shop
                # fronts. Larger factories get individual loading aprons.
                apron=4.8 if zone=="industrial" else (2.5 if zone in ("station","farm") else .95)
                style=(self.paving(zone,b.p,"works") if zone=="industrial" else "R008" if zone=="farm"
                       else "R007" if zone=="station" else self.paving(zone,b.p,"front"))
                for grow in (apron,.85):
                    base=Rect(b.p,b.u,b.length+grow*2,b.width+grow*2)
                    if self.p.net.conflicts(base) or self.covered(base):
                        continue
                    self.surface(b.key+"/yard",style,base,b.height)
                    self.cover.insert(base,base.p,base.p,base.radius())
                    break
                if zone in ("industrial","station"):
                    self.loading(b,zone,span,u,outward,facts)
                elif zone=="farm":
                    farm=("grain","potatoes","beet","dairy","sheaves")[int(draw(b.key,"use")*5)]
                    for i in range(3):
                        tag=f"{b.key}/farm/{i}"
                        choices={"grain":["009","011"],"potatoes":["140","010"],"beet":["007","168"],
                                 "dairy":["016","020"],"sheaves":["003","005"]}[farm]
                        self.p.prop(tag,"P"+choices[i%2],b.p+u*complex((i-1)*5,span.half(outward)+6),u,"harvest")
                elif b.use==1:
                    self.p.prop(b.key+"/produce","P"+("083","081","084","096")[int(draw(b.key,1)*4)],
                                b.p+u*complex(-span.half(u)*.75,-span.half(outward)-1.4),u,"goods")
                continue
            if b.part=="flats":
                # A paved entrance apron and an occasional shared garden bench.
                width=min(14,1.45*span.half(u))
                r=Rect(b.p+outward*(span.half(outward)+1.55),u,width,3.)
                if not self.covered(r) and not self.p.net.conflicts(r):
                    self.surface(b.key+"/landing",self.paving(zone,b.p,"estate"),r,b.height)
                    self.cover.insert(r,r.p,r.p,r.radius())
                if self.p.chance(b.key,"green",.45):
                    self.p.prop(b.key+"/bench","P183",b.p-outward*(span.half(outward)+6),u,"park")
                continue
            if b.part!="house" or not street:
                continue
            key=b.key+"/garden"
            odds={"village":.92,"town":.51,"city":.29}[zone]
            if not self.p.chance(key,"plot",odds):
                continue
            width=9.2 if zone=="village" else 7.9
            depth=13.2 if zone=="village" else 9.4
            rear=b.p-outward*(span.half(outward)+2.9+depth/2)
            plot=Rect(rear,u,width,depth)
            if self.p.free(plot,.2) or self.covered(plot):
                continue
            sample=self.p.layout.probe(plot,True)
            if isinstance(sample,str) or sample[1]>.59:
                continue
            self.cover.insert(plot,rear,rear,plot.radius())
            self.surface(key+"/turf","R011",plot,sample[0])
            veg=self.p.chance(key,"vegetables",.63)
            for side in (-1,1):
                bed=Rect(rear+u*side*width*.211,1j*u,depth*.71,width*.32)
                self.surface(key+f"/bed/{side}",("R009" if side>0 else "R010") if veg else "R012",
                             bed,sample[0],"border")
            # The wicket is on the garden's return. Keep the side facing
            # the house open. Street entrances are separately reserved.
            if self.p.chance(key,"fenced",.73):
                panel=self.lib.pick(key,zone,"panel")
                pitch=self.lib.items[panel]["size"][0]+.03
                for side in (-1,1):
                    count=int((depth-.75)/pitch)
                    for j in range(count):
                        a=rear+u*complex(side*(width/2-.18),depth/2-.47-(j+.5)*pitch)
                        self.p.prop(key+f"/side/{side}/{j}",panel,a,1j*u,"enclosure")
                for j in (-1,0,1):
                    kit=panel if j else "P030"
                    delta=(pitch+self.lib.items["P030"]["size"][0])*.5+.025
                    self.p.prop(key+f"/back/{j}",kit,rear+u*complex(j*delta,depth/2-.16),u,"enclosure")
            if zone=="village":
                equipment=("P175","P176","P177","P123")
                tool=equipment[int(draw(key,"tools")*len(equipment))]
                # Beside the rear wall, well off the access side.
                a=b.p+u*complex(1.6,span.half(outward)+.57)
                self.p.prop(key+"/tool",tool,a,-u,"rear")
                for j,kit in enumerate(("P008","P018") if veg else ("P038","P017")):
                    self.p.prop(key+f"/crop/{j}",kit,rear+u*complex(0,(j-.5)*4.),u,"garden")
            self.p.reserve(plot)

    def loading(self,b,zone,span,u,outward,facts):
        if zone=="station":
            goods=["046","053","111","150","182"] if "rail" in facts else ["082","086","166","167"]
        else:
            supplies=[["154","153","159","143"],["125","126","129","130","135","139"],
                      ["147","155","156","157","158","160"],["121","122","124","121"]]
            goods=supplies[int(draw(b.key,"material")*len(supplies))]
        # A loading face gets a distinct strip of hardstanding. Split at
        # the entrance so the draped access link remains visible.
        for side in (-1,1):
            width=min(18.,span.half(u)-4.5)
            if width<=3.:
                continue
            for depth in (10.,6.):
                pad=Rect(b.p+u*complex(side*(4.+width*.5),span.half(outward)+4.9+depth*.5),u,width,depth)
                if self.covered(pad) or self.p.net.conflicts(pad):
                    continue
                sample=self.p.layout.probe(pad,True)
                if isinstance(sample,str) or sample[1]>.42:
                    continue
                self.surface(b.key+f"/loading_pad/{side}","R003" if zone=="industrial" else "R008",pad,sample[0])
                self.cover.insert(pad,pad.p,pad.p,pad.radius())
                break
        for i,k in enumerate(goods):
            q=b.p+u*complex((i+.5-len(goods)/2)*5.5,span.half(outward)+6.8)
            self.p.prop(b.key+f"/loading/{i}","P"+k,q,u,"freight")
        if "csepely_works" in facts and zone=="industrial":
            # Steel deliveries stay off the central lane. Keep staff lockers
            # sheltered against a side wall of the engineering workshops.
            for kit,role,offset in (("P146","freight",8.6),("P165","service",1.35)):
                for sign in (-1,1):
                    p=b.p+u*complex(7.*sign,span.half(outward)+offset)
                    if self.p.prop(b.key+"/engineering/"+kit,kit,p,u,role) is not None:
                        break

    def returns(self,b,zone,profile,street,facts):
        # Closed gate models are parked beside the entrance, parallel to
        # the path. They never cut across the width reserved for a vehicle.
        gate=self.gates.get(b.key)
        if not gate or not street:
            return
        u=cmath.rect(1,math.radians(gate["yaw_deg"]))
        code={"industrial":"P031","farm":"P028" if "livestock" in facts else "P029",
              "village":"P029","town":"P030","city":"P030"}.get(zone)
        if not code or not self.p.chance(b.key,"return",.28):
            return
        w=self.lib.items[code]["size"][0]
        for side in (-1,1):
            q=complex(*gate["xy"])+u*complex(side*(gate["clear_m"]*.5+.41),w*.5+.45)
            if self.p.prop(b.key+"/open_gate",code,q,1j*u,"return") is not None:
                break

    def junction_furniture(self):
        # Yield at a minor-street mouth onto a through road. Test both
        # verge and approach direction from the actual connected arms.
        for j in self.p.nodes:
            if j["kind"] not in ("tee","cross") or len(j["roads"])!=2:
                continue
            node=self.p.net.nodes[tuple(j["node_key"])]
            main=[s for s in node["roads"].values() if s.kind=="main_road"]
            lanes=[s for s in node["roads"].values() if s.kind=="road"]
            if len(main)!=1 or len(lanes)!=1:
                continue
            for arm in node["arms"]:
                q=node["p"]+arm*22
                found=self.p.net.nearby(q,1.,ROADS)
                if not found:
                    continue
                road=found[1]
                fact="yield" if road.kind=="road" else "priority"
                self.p.approach_sign(f"priority/{xy(node['p'])}/{xy(q)}",found[0],arm,road.width,"road",fact)

    def village(self,town,candidates):
        # An unpaved verge at the village green. Skip crowded or sloping sites.
        for p,u,r in candidates[:36]:
            q=p+u*1j*(r+5.6)
            court=Rect(q,u,6.4,5.8)
            if self.p.free(court) or self.covered(court):
                continue
            sample=self.p.layout.probe(court,True)
            if isinstance(sample,str) or sample[1]>.16:
                continue
            key="well/"+town.name
            if self.p.prop(key,"P200",q,u,"well") is None:
                continue
            self.surface(key+"/cobbles","R005",court,sample[0])
            self.p.prop(key+"/bucket","P173",q+u*2,u,"garden")
            self.p.reserve(court)
            break

    def run(self,sites):
        self.works_done=set()
        self.centres=defaultdict(list)
        self.squares=[]
        self.gates={g["host"]:g for g in self.p.openings}
        self.shore()
        self.junction_furniture()
        self.streets()
        self.outbuildings(sites)
        self.court_objects()
        for s in sites:
            self.returns(*s)
        self.gardens(sites)
