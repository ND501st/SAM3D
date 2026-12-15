"""Build the crew's body parts in Blender from code and export them for Unreal (roadmap 8.10).

A crewman is drawn as rigid parts that simcore poses (simcore/crew_body.hpp, PartsOf): each part has its origin at its
proximal joint, its bone along +X and its "up" along +Z (Blender +Y is the part's left), so Unreal's FBX import lands
it with the bone along the mesh's +X and up along +Z, the frame USimCrewBodyComponent puts it in. The parts are sized
from data/crew/body.json (the same numbers simcore uses), so a joint of one part meets the next.

    SM_Crew_Pelvis      origin between the hip joints; +X up to the waist, +Z forward
    SM_Crew_Torso       origin between the hip joints; +X up the spine to the shoulder joints, +Z forward (the chest)
    SM_Crew_Neck        origin at the base of the neck; +X up to the head's pivot
    SM_Crew_Head        origin at the head's pivot; +X the face's direction, +Z up: the padded tank helmet
                        (shlemofon) with its ribs and earphone cups, the face
    SM_Crew_UpperArm    shoulder to elbow          SM_Crew_Forearm   elbow to wrist (the sleeve, the wrist)
    SM_Crew_Hand<Shape>_<L|R>   wrist to the fingers, +Z the back of the hand: Rest, Point (index out), Grip (fist)
    SM_Crew_Thigh       hip joint to knee, +Z the top of the thigh
    SM_Crew_Shin        knee to ankle, +Z the front: the trouser, then the tall boot
    SM_Crew_Foot        ankle to the toe, +Z up: the boot

Looks (by eye, sam3d): an olive-khaki field uniform, a black padded tank helmet with an intercom headset, tall black
boots, a brown belt. Material slots M_CrewCloth, M_CrewSkin, M_CrewHelmet, M_CrewBoot, M_CrewBelt.

    "C:/Program Files/Blender Foundation/Blender 4.2/blender.exe" --background --python tools/blender/build_crew_body.py
    ... -- --preview out/crew_body              # also render the parts laid out

Writes art/crew_body/<name>.fbx and art/crew_body/crew_body.blend (Git LFS).
"""
import json
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(REPO, 'art', 'crew_body')
BODY = os.path.join(REPO, 'data', 'crew', 'body.json')
SLOTS = ['M_CrewCloth', 'M_CrewSkin', 'M_CrewHelmet', 'M_CrewBoot', 'M_CrewBelt']
COLOURS = {'M_CrewCloth': (0.20, 0.22, 0.13, 1), 'M_CrewSkin': (0.62, 0.45, 0.36, 1), 'M_CrewHelmet': (0.03, 0.03, 0.03, 1),
           'M_CrewBoot': (0.02, 0.02, 0.02, 1), 'M_CrewBelt': (0.25, 0.14, 0.07, 1)}


def load_dims():
    """The lengths simcore/crew_body.hpp derives from data/crew/body.json (BodyDims)."""
    with open(BODY, encoding='utf-8') as f:
        b = json.load(f)
    h = b['body']['stature_m']
    fr = b['fractions']
    d = {
        'upper_arm': fr['upper_arm'] * h, 'forearm': fr['forearm'] * h, 'hand': fr['hand'] * h,
        'thigh': (fr['hip'] - fr['knee']) * h, 'shank': (fr['knee'] - fr['ankle']) * h, 'foot': fr['foot'] * h,
        'torso': (fr['shoulder'] - fr['hip']) * h, 'eye_above_shoulder': (fr['eye'] - fr['shoulder']) * h,
        'shoulder_half': 0.5 * fr['shoulder_breadth'] * h - 0.04, 'hip_half': 0.5 * fr['hip_breadth'] * h - 0.07,
        'ankle': fr['ankle'] * h, 'eye_ahead': b['seat']['eye_ahead_m'], 'hip_above_seat': b['seat']['hip_above_seat_m'],
    }
    d['grip'] = 0.45 * d['hand']
    d['point'] = 0.95 * d['hand']
    return d


class Part:
    """Collects closed shells into one bmesh with per-face material indices (Blender coordinates)."""

    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()

    def add(self, verts, faces, slot):
        vs = [self.bm.verts.new(v) for v in verts]
        idx = SLOTS.index(slot)
        for f in faces:
            face = self.bm.faces.new([vs[i] for i in f])
            face.material_index = idx

    def loft(self, rings, slot, cap=True):
        """Skin a list of closed rings (same point count) into a tube, capped at both ends."""
        n = len(rings[0])
        verts = [p for ring in rings for p in ring]
        faces = []
        for s in range(len(rings) - 1):
            for i in range(n):
                a, b = s * n + i, s * n + (i + 1) % n
                faces.append((a, b, b + n, a + n))
        if cap:
            faces.append(tuple(reversed(range(n))))
            last = (len(rings) - 1) * n
            faces.append(tuple(range(last, last + n)))
        self.add(verts, faces, slot)

    def along_x(self, sections, slot, seg=16):
        """A body of revolution-like shell along +X: sections are (x, centre_z, half_y, half_z) ellipses."""
        rings = []
        for x, cz, ry, rz in sections:
            rings.append([(x, ry * math.cos(2 * math.pi * i / seg), cz + rz * math.sin(2 * math.pi * i / seg))
                          for i in range(seg)])
        self.loft(rings, slot)

    def capsule(self, x0, x1, r0, r1, slot, seg=14, centre=(0.0, 0.0)):
        """A tapered capsule from x0 (radius r0) to x1 (radius r1), rounded ends."""
        cy, cz = centre
        secs = []
        for k in range(4):  # the near cap
            a = math.pi / 2 * (1 - k / 4)
            secs.append((x0 - r0 * math.sin(a) * 0.8, r0 * math.cos(a)))
        steps = 4
        for k in range(steps + 1):
            t = k / steps
            secs.append((x0 + (x1 - x0) * t, r0 + (r1 - r0) * t))
        for k in range(1, 5):  # the far cap
            a = math.pi / 2 * k / 4
            secs.append((x1 + r1 * math.sin(a) * 0.8, max(r1 * math.cos(a), 0.002)))
        rings = []
        for x, r in secs:
            r = max(r, 0.002)
            rings.append([(x, cy + r * math.cos(2 * math.pi * i / seg), cz + r * math.sin(2 * math.pi * i / seg))
                          for i in range(seg)])
        self.loft(rings, slot)

    def tube(self, points, radius, slot, seg=10):
        """A rounded tube through points (a finger, a rib)."""
        pts = [Vector(p) for p in points]
        rings = []
        for k, p in enumerate(pts):
            d = (pts[min(k + 1, len(pts) - 1)] - pts[max(k - 1, 0)]).normalized()
            a = Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((1, 0, 0))
            u = d.cross(a).normalized()
            v = d.cross(u).normalized()
            r = radius * (0.85 if k in (0, len(pts) - 1) else 1.0)
            rings.append([tuple(p + (u * math.cos(2 * math.pi * i / seg) + v * math.sin(2 * math.pi * i / seg)) * r)
                          for i in range(seg)])
        # round the ends a little: one shrunken ring beyond each end
        d0 = (pts[0] - pts[1]).normalized()
        d1 = (pts[-1] - pts[-2]).normalized()
        start = [tuple(Vector(q) + d0 * radius * 0.6 - (Vector(q) - pts[0]) * 0.5) for q in rings[0]]
        end = [tuple(Vector(q) + d1 * radius * 0.6 - (Vector(q) - pts[-1]) * 0.5) for q in rings[-1]]
        self.loft([start] + rings + [end], slot)

    def ellipsoid(self, centre, radii, slot, seg=20, rings_n=12, skip=None):
        """An ellipsoid; `skip(centroid)` leaves out the faces it returns True for (an opening)."""
        cx, cy, cz = centre
        rx, ry, rz = radii
        verts = [(cx, cy, cz - rz)]
        for j in range(1, rings_n):
            phi = math.pi * j / rings_n - math.pi / 2
            for i in range(seg):
                th = 2 * math.pi * i / seg
                verts.append((cx + rx * math.cos(phi) * math.cos(th), cy + ry * math.cos(phi) * math.sin(th),
                              cz + rz * math.sin(phi)))
        verts.append((cx, cy, cz + rz))
        faces = []
        for i in range(seg):
            faces.append((0, 1 + (i + 1) % seg, 1 + i))
        for j in range(rings_n - 2):
            a0 = 1 + j * seg
            a1 = 1 + (j + 1) * seg
            for i in range(seg):
                faces.append((a0 + i, a0 + (i + 1) % seg, a1 + (i + 1) % seg, a1 + i))
        top = len(verts) - 1
        last = 1 + (rings_n - 2) * seg
        for i in range(seg):
            faces.append((last + i, last + (i + 1) % seg, top))
        if skip is not None:
            def centroid(f):
                return tuple(sum(verts[k][a] for k in f) / len(f) for a in range(3))
            faces = [f for f in faces if not skip(centroid(f))]
        self.add(verts, faces, slot)

    def cylinder_y(self, centre, radius, width, slot, seg=18):
        """A short cylinder across Y (an earphone cup)."""
        cx, cy, cz = centre
        rings = []
        for off in (-0.5 * width, 0.5 * width):
            rings.append([(cx + radius * math.cos(2 * math.pi * i / seg), cy + off, cz + radius * math.sin(2 * math.pi * i / seg))
                          for i in range(seg)])
        self.loft(rings, slot)

    def finish(self):
        mesh = bpy.data.meshes.new(self.name)
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces[:])
        bmesh.ops.triangulate(self.bm, faces=[f for f in self.bm.faces if len(f.verts) > 4])
        self.bm.to_mesh(mesh)
        self.bm.free()
        used = sorted({p.material_index for p in mesh.polygons})
        for p in mesh.polygons:
            p.material_index = used.index(p.material_index)
        for s in [SLOTS[i] for i in used]:
            mat = bpy.data.materials.get(s) or bpy.data.materials.new(s)
            mat.diffuse_color = COLOURS[s]
            mat.use_nodes = True
            shader = mat.node_tree.nodes.get('Principled BSDF')
            shader.inputs['Base Color'].default_value = COLOURS[s]
            shader.inputs['Roughness'].default_value = .48 if s in (L,B,G) else .79
            mesh.materials.append(mat)
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        mesh.shade_smooth()
        if hasattr(mesh, 'set_sharp_from_angle'):
            mesh.set_sharp_from_angle(angle=math.radians(60))
        return obj


# ------------------------------------------------------------------------------------------------ the parts

ROLES = ['commander', 'deputy_commander', 'senior_operator', 'operator', 'driver']
C, S, H, B, L, T, G, E, A, M = ['M_Crew'+k for k in
    ('Cloth','Skin','Helmet','Boot','Belt','Trim','Brass','Ivory','Hair','Lip')]
SLOTS.extend([T,G,E,A,M])
COLOURS.update({k:(*v,1) for k,v in {
    C:(.213,.177,.088), S:(.53,.285,.176), T:(.135,.115,.055), G:(.38,.24,.09),
    L:(.119,.052,.026), E:(.68,.59,.46), A:(.062,.033,.018), M:(.32,.105,.075)}.items()})


def slab(p, pts, offset, mat):
    p.loft([pts, [tuple(Vector(v)+Vector(offset)) for v in pts]], mat)


def block(p,x,y,z,a,b,c,mat):
    slab(p,[(x+i*a/2,y+j*b/2,z-c/2) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]],(0,0,c),mat)


def kit(p,role):
    # Compact hip equipment carried on the belt, inside the elbow envelope.
    if role in ROLES[:2]:
        mat = L if role == ROLES[0] else T
        block(p,.056,.169,-.024,.191,.047,.15,mat)
        block(p,.111,.195,-.024,.087,.011,.154,mat)
        for z in [-.067,.019]:
            block(p,.068,.203,z,.092,.009,.019,L)
            block(p,.056,.209,z,.018,.005,.024,G)
            block(p,.056,.212,z,.012,.003,.016,A)
        if mat == L:
            for side in [-1,1]:
                path = [(.15,.158,0),(.22,.116,.085),(.36,.002,.132),(.46,-.072,.097),(.536,-.115,.049),(.554,-.115,0)]
                if side==-1:
                    path=[(.15,.16,0),(.22,.116,.075),(.36,.002,.108),(.46,-.072,.094),(.536,-.115,.063),(.554,-.115,0)]
                path = [(x,y,z*side) for x,y,z in path]
                for a,b in zip(path,path[1:]):
                    slab(p,[a,b,(b[0],b[1]-.022,b[2]),(a[0],a[1]-.022,a[2])],(0,0,.005*side),L)
    elif role == 'senior_operator':
        slab(p,[(.35,.049,.121),(.35,.113,.092),(.435,.113,.093),(.435,.049,.114)],(0,0,-.009),L)
        p.tube([(.435,.049,.112),(.435,.113,.091)],.002,E)
        p.tube([(.341,.118,.093),(.44,.118,.096)],.004,G)
    elif role == 'operator':
        p.ellipsoid((.054,.166,-.025),(.091,.047,.068),T)
        block(p,.141,.166,-.025,.034,.042,.039,G)
        block(p,.093,.212,-.025,.076,.008,.023,C)
        p.ellipsoid((.069,.218,-.025),(.008,.003,.008),G)
    elif role == 'driver':
        block(p,.087,.167,.012,.116,.033,.084,G)
        for i in range(4):
            p.tube([(.049,.175,.02*i-.019),(-.018+.008*abs(i-1),.169,.02*i-.016)],.011,G)
        p.tube([(.105,.179,.047),(.051,.19,.077)],.015,G)


def tailor(p,s,role):
    # Front from the same elliptical sections as the tunic.
    def panel(x,y,lift):
        rows=[(.1,-.005,.152,.096),(.25,0,.156,.1),(.36,.01,.172,.115),
              (s-.05,0,.19,.1),(s+.015,-.005,.20,.075),(s+.055,-.01,.10,.055)]
        for a,b in zip(rows,rows[1:]):
            if x<=b[0]:
                q=(x-a[0])/(b[0]-a[0])
                z,w,h=[u+(v-u)*q for u,v in zip(a[1:],b[1:])]
                return (x,y,z+h*math.sqrt(max(0,1-(y/w)**2))+lift)
    for a,b in zip([.15,.25,.36,s-.05],[.25,.36,s-.05,s+.012]):
        slab(p,[panel(x,y,.002) for x,y in [(a,-.016),(a,.016),(b,.016),(b,-.016)]],(0,0,-.005),C)
    for i in range(5):
        p.ellipsoid(panel(.186+.076*i,0,.004),(.009,.009,.004),T,12,6)
    for sign in [-1,1]:
        for a,b in [(.254,.36),(.36,.387)]:
            slab(p,[panel(x,sign*y,.006) for x,y in [(a,.034),(a,.131),(b,.131),(b,.034)]],(0,0,-.013),C)
        slab(p,[panel(x,sign*y,.014) for x,y in [(.389,.032),(.389,.132),(.357,.132),(.344,.082),(.357,.032)]],(0,0,-.01),T)
        p.ellipsoid(panel(.359,.082*sign,.016),(.007,.007,.005),G,12,6)
        slab(p,[(s+.064,.007*sign,.055),(s+.055,.074*sign,.044),(s+.018,.095*sign,.062),
                (s-.017,.049*sign,.094)],(0,0,-.02),T)
        slab(p,[(s+.061,.088*sign,-.032),(s+.06,.088*sign,.026),
                (s+.025,.186*sign,.026),(s+.025,.186*sign,-.032)],(-.013,0,0),T)
        p.ellipsoid((s+.057,.101*sign,0),(.004,.008,.008),G)
        block(p,.127,.071*sign,.086,.055,.016,.011,L)
    p.along_x([(s+.034,0,.081,.06),(s+.078,0,.068,.057)],T)
    block(p,.128,0,.1,.046,.068,.012,G)
    if role=='commander':
        block(p,.128,0,.107,.036,.055,.005,L)
        for x in (.118,.137):
            block(p,x,.01,.111,.004,.042,.004,G)
    else:
        star=[(.128+math.cos(i*math.pi/5)*(.016 if i%2==0 else .007),
               math.sin(i*math.pi/5)*(.016 if i%2==0 else .007),.106) for i in range(10)]
        slab(p,star,(0,0,.002),T)
    p.along_x([(-.042,-.014,.185,.129),(-.035,-.014,.185,.129),(.041,-.012,.179,.119),(.106,-.006,.158,.102)],C,32)
    p.along_x([(-.044,-.014,.186,.13),(-.038,-.014,.186,.13)],T,32)
    kit(p,role)


def portrait(h,u,role):
    # Horizontal cross sections in mm. Independent jaw, cheek, chin, bridge and brow profiles.
    idx=ROLES.index(role) if role else 3
    jaw,cheek,length,nose,brow=[(51,69,1.05,22,5),(62,73,1,17,6),(43,65,.96,16,3),
                                (53,73,.93,15,4),(60,75,1.02,14,5)][idx]
    def pt(x,y,z):
        return (x*.001,y*.001,u+z*.001*length)
    rings=[]
    for z,w,front,rear in [(-102,17,73,33),(-96,33,84,3),(-79,jaw,86,-29),
        (-62,jaw+5,89,-45),(-43,cheek-4,88,-61),(-22,cheek,90,-72),
        (-10,cheek,89,-77),(0,cheek-1,84,-78),(12,cheek,91,-79),
        (29,cheek+1,89,-78),(54,65,78,-65),(78,49,55,-52),(91,24,32,-20)]:
        ring=[]
        for i in range(48):
            a=i*math.pi/24
            c=math.cos(a)
            x=rear+(front-rear)*(.5+.5*math.copysign(abs(c)**.65,c))
            y=w*math.sin(a)
            if z==-22 and c>0:
                x+=5*math.exp(-((abs(y)-38)/18)**2)
            ring.append(pt(x,y,z))
        rings.append(ring)
    h.loft(rings,S)
    h.loft([[pt(x+rx*math.cos(i*math.pi/10),ry*math.sin(i*math.pi/10),z) for i in range(20)]
            for z,x,rx,ry in [(-39,88,6,6),(-33,92,8,13),(-28,94,nose-5,11),(-21,91,nose-6,9),(3,85,8,7),(15,84,6,9)]],S)
    for side in [-1,1]:
        def line(coords,r,mat):
            h.tube([pt(x,y*side,z) for x,y,z in coords],r*.001,mat,8)
        def oval(x,y,z,a,b,c,mat):
            h.ellipsoid(pt(x,y*side,z),(.001*a,.001*b,.001*c),mat,16,8)
        oval(92,10,-32,8,7,5,S)
        oval(97,9,-35,3,4,1.6,A)
        oval(80,30,0,6.5,14,5,E)
        oval(86,29,0,1.4,4.7,4.8,A)
        oval(87,29,0,1,2.4,3,B)
        oval(88,28,2,.6,.8,.8,E)
        line([(83,16,-1),(86,25,4),(85,33,5),(80,42,2),(76,46,0)],2,S)
        line([(85,17,-1),(86,30,-5),(80,41,-3)],1.7,S)
        line([(89,12,12),(86,24,14),(81,37,16),(73,50,11)],brow,A if idx!=2 else L)
        line([(89,0,-55),(89,7,-54),(86,16,-56),(84,23,-58)],3,M)
        line([(89,0,-61),(88,10,-61),(84,22,-58)],3.1,M)
        line([(92,0,-58),(89,12,-58),(84,23,-58)],1,A)
        if idx==0:
            line([(92,2,-46),(91,13,-48),(87,22,-52),(83,26,-57)],5,A)
        h.cylinder_y(pt(-8,side*108,-5),.027,.007,B)
        h.cylinder_y(pt(-8,side*113,-5),.019,.004,H)
        for z in (-26,16):
            oval(-8,112,z,2.3,2,2.3,G)
        oval(15,71,-22,28,13,43,H)
        line([(3,77,-34),(22,70,-58),(38,59,-81),(55,28,-101),(55,0,-105)],6,H)
        line([(14,79,18),(39,74,29),(67,58,34),(92,21,36)],10,H)
    h.tube([pt(47, -69,24),pt(79,-49,34),pt(95,0,36),pt(79,49,34),pt(47,69,24)],.012,H)



def pelvis(d):
    p = Part('SM_Crew_Pelvis')
    # (x up, centre z forward, half width, half depth): the seat of the trousers to the waist
    p.along_x([(-0.11, -0.03, 0.10, 0.07), (-0.08, -0.025, 0.15, 0.10), (0.0, -0.02, 0.175, 0.11),
               (0.10, -0.01, 0.165, 0.10), (0.17, -0.005, 0.15, 0.095)], 'M_CrewCloth')
    return p.finish()


def torso(d, role=None):
    t = Part('SM_Crew_Torso' + ('_'+role if role else ''))
    s = d['torso']
    t.along_x([(0.10, -0.005, 0.152, 0.096), (0.25, 0.0, 0.156, 0.10), (0.36, 0.01, 0.172, 0.115),
               (s - 0.05, 0.0, 0.19, 0.10), (s + 0.015, -0.005, 0.20, 0.075), (s + 0.055, -0.01, 0.10, 0.055),
               (s + 0.075, -0.01, 0.06, 0.045)], 'M_CrewCloth', seg=20)
    # the belt round the waist
    t.along_x([(0.103, -0.008, 0.169, 0.106), (0.150, -0.007, 0.164, 0.105)], 'M_CrewBelt', seg=20)
    tailor(t,s,role)
    return t.finish()


def neck(d):
    n = Part('SM_Crew_Neck')
    n.capsule(-0.02, 0.09, 0.052, 0.048, 'M_CrewSkin')
    return n.finish()


def head(d, role=None):
    """The head about its pivot (the top of the neck): the eyes are eye_ahead forward and (eye_above_shoulder - 0.13) up
    (simcore SolveBody), the face just in front of them."""
    h = Part('SM_Crew_Head' + ('_'+role if role else ''))
    eye_up = d['eye_above_shoulder'] - 0.13
    eye_fwd = d['eye_ahead']
    portrait(h,eye_up,role)
    # the tank helmet over the crown, the back of the head down to the nape and the sides, open for the face
    hc = (-0.012, 0.0, eye_up + 0.015)
    hr = (0.108, 0.088, 0.12)
    h.ellipsoid(hc, hr, 'M_CrewHelmet', seg=24, rings_n=14,
                skip=lambda c: c[0] > 0.03 and c[2] < eye_up + 0.03)
    # its padded ribs, front to back over the crown
    for y in (-0.036, 0.0, 0.036):
        pts = []
        for k in range(9):
            a = math.radians(25 + 130 * k / 8)
            pts.append((hc[0] + (hr[0] + 0.004) * math.cos(a), y, hc[2] + (hr[2] + 0.004) * math.sin(a) * math.cos(math.asin(min(abs(y) / hr[1], 0.9)))))
        h.tube(pts, 0.012, 'M_CrewHelmet')
    # the earphone cups and the chin strap
    for side in (-1, 1):
        h.cylinder_y((-0.008, side * (hr[1] + 0.006), eye_up - 0.005), 0.036, 0.024, 'M_CrewHelmet')
    return h.finish()


def upper_arm(d):
    a = Part('SM_Crew_UpperArm')
    a.capsule(0.0, d['upper_arm'], 0.056, 0.044, 'M_CrewCloth')
    a.along_x([(-.049,0,.025,.03),(-.015,0,.061,.066),(.046,0,.065,.069),
               (.165,0,.055,.057),(.228,.004,.058,.054),(.249,-.003,.049,.05),(.26,.002,.055,.056),
               (.277,0,.048,.047),(.299,-.004,.052,.051),(.321,0,.046,.046)],C)
    return a.finish()


def forearm(d):
    f = Part('SM_Crew_Forearm')
    L = d['forearm']
    f.capsule(0.0, L - 0.03, 0.045, 0.034, 'M_CrewCloth')
    f.capsule(L - 0.04, L + 0.005, 0.026, 0.025, 'M_CrewSkin', seg=12)
    f.along_x([(L-.068,0,.041,.041),(L-.022,0,.039,.039)],T)
    f.along_x([(0,0,.046,.046),(.039,0,.053,.05),(.13,0,.05,.049),(L-.079,0,.044,.044),
               (L-.068,0,.048,.047),(L-.059,0,.039,.039)],C)
    f.ellipsoid((L-.045,0,.039),(.007,.007,.003),G)
    return f.finish()


def hand(d, shape, side):
    """A hand at the wrist, fingers along +X, back of the hand +Z. side +1 the right hand (its thumb on +Y, the body's
    side of it when the palm is down), -1 the left."""
    name = 'SM_Crew_Hand%s_%s' % (shape, 'R' if side > 0 else 'L')
    p = Part(name)
    p.along_x([(-0.005, -0.001, 0.026, 0.012), (0.03, -0.001, 0.042, 0.016), (0.09, -0.002, 0.044, 0.014),
               (0.105, -0.004, 0.038, 0.011)], 'M_CrewSkin', seg=14)
    s = side
    thumb_base = (0.02, s * 0.038, -0.010)
    fingers_y = [s * 0.030, s * 0.010, -s * 0.010, -s * 0.029]  # index on the thumb's side, the little finger outside
    lengths = [1.0, 1.05, 0.98, 0.82]
    tip = d['point']
    for k, (y, l) in enumerate(zip(fingers_y, lengths)):
        if shape == 'Point' and k == 0:
            p.tube([(0.10, y, 0.0), (0.14, y, -0.002), (tip - 0.008, y, -0.004)], 0.009, 'M_CrewSkin')
        elif shape == 'Rest':
            p.tube([(0.10, y, 0.0), (0.10 + 0.04 * l, y, -0.01), (0.10 + 0.07 * l, y, -0.03)], 0.009, 'M_CrewSkin')
        else:  # curled: a fist round a knob or a rim below the palm
            p.tube([(0.10, y, 0.0), (0.125, y, -0.022), (0.118, y, -0.048), (0.095, y, -0.056)], 0.0095, 'M_CrewSkin')
    if shape == 'Grip':
        p.tube([thumb_base, (0.065, s * 0.05, -0.035), (0.092, s * 0.03, -0.05)], 0.011, 'M_CrewSkin')
    else:
        p.tube([thumb_base, (0.06, s * 0.056, -0.018), (0.09, s * 0.05, -0.026)], 0.011, 'M_CrewSkin')
    return p.finish()


def thigh(d):
    t = Part('SM_Crew_Thigh')
    L = d['thigh']
    t.along_x([(-0.03, 0.0, 0.06, 0.06), (0.03, 0.005, 0.085, 0.08), (0.20, 0.0, 0.075, 0.068), (L - 0.05, -0.005, 0.06, 0.056),
               (L + 0.02, -0.005, 0.052, 0.05), (L + 0.05, -0.005, 0.03, 0.03)], 'M_CrewCloth')
    return t.finish()


def shin(d):
    s = Part('SM_Crew_Shin')
    L = d['shank']
    s.along_x([(-0.03, 0.0, 0.035, 0.035), (0.0, 0.0, 0.052, 0.052), (0.14, 0.0, 0.05, 0.05), (0.16, 0.0, 0.05, 0.05)],
              'M_CrewCloth')
    # the tall boot: its top just below the knee
    s.along_x([(0.13, 0.0, 0.058, 0.058), (0.16, 0.0, 0.06, 0.06), (L - 0.08, 0.0, 0.05, 0.05), (L + 0.01, 0.0, 0.047, 0.047),
               (L + 0.03, 0.0, 0.03, 0.03)], 'M_CrewBoot')
    s.along_x([(.127,0,.061,.061),(.144,0,.061,.061)],H)
    return s.finish()


def foot(d):
    f = Part('SM_Crew_Foot')
    a = d['ankle']
    # (x forward, centre z, half width, half height): the boot from the heel to the toe, its sole on the floor
    secs = [(-0.065, -a + 0.025, 0.033, 0.025), (-0.04, -a + 0.045, 0.042, 0.048), (0.04, -a + 0.04, 0.046, 0.04),
            (0.13, -a + 0.03, 0.048, 0.03), (0.185, -a + 0.022, 0.04, 0.022), (0.205, -a + 0.016, 0.022, 0.016)]
    f.along_x(secs, 'M_CrewBoot')
    block(f,.07,0,-a+.009,.257,.079,.018,H)
    block(f,-.026,0,-a+.014,.073,.081,.027,B)
    return f.finish()


def build(d):
    objs = [pelvis(d), torso(d), neck(d), head(d), upper_arm(d), forearm(d), thigh(d), shin(d), foot(d)]
    for role in ROLES:
        objs.extend([head(d,role), torso(d,role)])
    for shape in ('Rest', 'Point', 'Grip'):
        for side in (-1, 1):
            objs.append(hand(d, shape, side))
    return objs


def export(obj):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = os.path.join(OUT, obj.name + '.fbx')
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, apply_unit_scale=True, apply_scale_options='FBX_SCALE_ALL',
                             axis_forward='-Y', axis_up='Z', use_mesh_modifiers=True, mesh_smooth_type='FACE',
                             add_leaf_bones=False, bake_anim=False)
    return path


def preview(objs, folder):
    """The parts laid out in a row, and lit."""
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items.keys() else 'BLENDER_EEVEE'
    scene.render.resolution_x, scene.render.resolution_y = 1400, 700
    for i, o in enumerate(objs):
        o.location = (0.0, -0.32 * i + 2.0, 0.0)
        for m in o.data.materials:
            m.use_nodes = True
            bsdf = m.node_tree.nodes.get('Principled BSDF')
            if bsdf is not None:
                bsdf.inputs['Base Color'].default_value = COLOURS[m.name.split('.')[0]]
                bsdf.inputs['Roughness'].default_value = 0.7
    cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam'))
    scene.collection.objects.link(cam)
    cam.data.type = 'ORTHO'
    cam.data.ortho_scale = 5.0
    cam.location = (0.25, 0.0, 2.5)
    cam.rotation_euler = (0.0, 0.0, math.radians(90))
    scene.camera = cam
    sun = bpy.data.objects.new('sun', bpy.data.lights.new('sun', 'SUN'))
    sun.data.energy = 4.0
    sun.rotation_euler = (math.radians(30), 0.0, math.radians(20))
    scene.collection.objects.link(sun)
    world = bpy.data.worlds.new('w')
    world.use_nodes = True
    world.node_tree.nodes['Background'].inputs['Color'].default_value = (0.7, 0.72, 0.75, 1)
    scene.world = world
    scene.render.filepath = os.path.join(folder, 'crew_parts_top.png')
    bpy.ops.render.render(write_still=True)
    cam.location = (0.25, -6.0, 0.0)
    cam.rotation_euler = (math.radians(90), 0.0, 0.0)
    scene.render.filepath = os.path.join(folder, 'crew_parts_side.png')
    bpy.ops.render.render(write_still=True)


def main():
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    folder = os.path.abspath(argv[argv.index('--preview') + 1]) if '--preview' in argv else None
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(OUT, exist_ok=True)
    d = load_dims()
    objs = build(d)
    for o in objs:
        print(o.name, 'faces', len(o.data.polygons), 'size', tuple(round(v, 3) for v in o.dimensions))
        export(o)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'crew_body.blend'))
    if folder:
        os.makedirs(folder, exist_ok=True)
        preview(objs, folder)
        print('preview in', folder)


if __name__ == '__main__':
    main()
