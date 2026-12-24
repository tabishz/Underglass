# Machine A parts. Authored in game units with UE axes (y is mirrored on the way out). Run: bash Tools/blender.sh Tools/art/machine/build.py
import bpy,bmesh,math,random,os,json
from mathutils import Vector,Matrix,noise
ROOT=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../..'));OUT=ROOT+'/Art/Export/machine';R=random.Random(7);os.makedirs(OUT,exist_ok=True)
def B(p):return Vector((p[0],-p[1],p[2]))/100.0
def mat(n):return bpy.data.materials.get(n) or bpy.data.materials.new(n)
parts=[];cols=[]
def obj(bm,m,bevel=0.0,wear=True,smooth=True,name='p'):
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    me=bpy.data.meshes.new(name);bm.to_mesh(me);bm.free();o=bpy.data.objects.new(name,me);bpy.context.collection.objects.link(o);me.materials.append(mat(m))
    if bevel>0:
        md=o.modifiers.new('b','BEVEL');md.width=bevel/100;md.segments=2;md.limit_method='ANGLE';md.angle_limit=math.radians(40)
        bpy.context.view_layer.objects.active=o;bpy.ops.object.modifier_apply(modifier='b')
    paint(o,bevel);parts.append(o);return o
def paint(o,bevel):
    me=o.data;uv=me.uv_layers.new(name='UVMap');col=me.color_attributes.new(name='Col',type='FLOAT_COLOR',domain='CORNER')
    off=Vector((R.uniform(0,9),R.uniform(0,9)));tone=R.uniform(.2,.8)
    zs=[v.co.z for v in me.vertices];z0=min(zs)
    for f in me.polygons:
        n=f.normal;a=(abs(n.x),abs(n.y),abs(n.z));ax=a.index(max(a));f.use_smooth=max(a)<.999 and bevel>0 or (bevel==0 and max(a)<.95)
        edge=bevel>0 and f.area<(bevel/100.0)*0.9
        for li in f.loop_indices:
            p=me.vertices[me.loops[li].vertex_index].co
            q=(p.y,p.z) if ax==0 else (p.x,p.z) if ax==1 else (p.x,p.y)
            uv.data[li].uv=(q[0]+off.x,q[1]+off.y)
            nz=noise.noise(p*3.1);g=max(0.0,.45-(p.z-z0)*2.5)+max(0,nz)*.35
            col.data[li].color=((.75 if edge else .05)*(.7+.6*noise.noise(p*7)),min(1,g),tone,0.0)
def box(c,s,m,bevel=3,rot=None,jit=0.0):
    bm=bmesh.new();bmesh.ops.create_cube(bm,size=1)
    M=Matrix.Translation(B(c))@(rot.to_4x4() if rot else Matrix.Identity(4))@Matrix.Diagonal((s[0]/100,s[1]/100,s[2]/100,1))
    bm.transform(M)
    return obj(bm,m,bevel)
def Rot(ax,deg):return Matrix.Rotation(math.radians(deg),3,ax)   # in blender space
def lathe(prof,c,m,axis='z',n=40,bevel=0,crimp=0.0,cn=0):
    # prof: list of (radius, height) along the axis
    bm=bmesh.new();rings=[]
    for r,h in prof:
        ring=[]
        for i in range(n):
            a=2*math.pi*i/n;rr=r*(1+crimp*math.cos(a*cn)) if cn else r
            u,v=rr*math.cos(a),rr*math.sin(a)
            p=(u,v,h) if axis=='z' else (u,h,v) if axis=='y' else (h,u,v)
            ring.append(bm.verts.new(B((c[0]+p[0],c[1]+p[1],c[2]+p[2]))))
        rings.append(ring)
    for a,b in zip(rings,rings[1:]):
        for i in range(n):bm.faces.new((a[i],a[(i+1)%n],b[(i+1)%n],b[i]))
    if prof[0][0]>0.01:bm.faces.new(rings[0])
    if prof[-1][0]>0.01:bm.faces.new(rings[-1])
    bmesh.ops.remove_doubles(bm,verts=bm.verts,dist=1e-5)
    return obj(bm,m,bevel)
def tube(pts,r,m,n=8):
    bm=bmesh.new();rings=[];P=[Vector(p) for p in pts]
    for i,p in enumerate(P):
        t=(P[min(i+1,len(P)-1)]-P[max(i-1,0)]).normalized();u=t.orthogonal().normalized() if i==0 else (u-t*u.dot(t)).normalized();v=t.cross(u)
        rings.append([bm.verts.new(B(p+(u*math.cos(2*math.pi*k/n)+v*math.sin(2*math.pi*k/n))*r)) for k in range(n)])
    for a,b in zip(rings,rings[1:]):
        for i in range(n):bm.faces.new((a[i],a[(i+1)%n],b[(i+1)%n],b[i]))
    bm.faces.new(rings[0]);bm.faces.new(rings[-1])
    return obj(bm,m,0)
def hull(pts,kind='UCX'):
    bm=bmesh.new();vs=[bm.verts.new(B(p)) for p in pts];r=bmesh.ops.convex_hull(bm,input=vs);bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    me=bpy.data.meshes.new('c');bm.to_mesh(me);bm.free();o=bpy.data.objects.new('c',me);bpy.context.collection.objects.link(o);o['kind']=kind;cols.append(o)
def hbox(c,s):hull([(c[0]+sx*s[0]/2,c[1]+sy*s[1]/2,c[2]+sz*s[2]/2) for sx in(-1,1) for sy in(-1,1) for sz in(-1,1)])
def hprism(r,h0,h1,axis='z',n=32,c=(0,0,0)):
    P=[]
    for i in range(n):
        u,v=r*math.cos(2*math.pi*i/n),r*math.sin(2*math.pi*i/n)
        for h in(h0,h1):p=(u,v,h) if axis=='z' else (u,h,v);P.append((c[0]+p[0],c[1]+p[1],c[2]+p[2]))
    hull(P)
man=[]
def done(name,collision='convex'):
    global parts,cols
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts:o.select_set(True)
    bpy.context.view_layer.objects.active=parts[0]
    if len(parts)>1:bpy.ops.object.join()
    o=bpy.context.view_layer.objects.active;o.name=name
    pts=[v.co for v in o.data.vertices];size=[max(p[i] for p in pts)-min(p[i] for p in pts) for i in range(3)]
    for i,c in enumerate(cols):
        c.name='%s_%s_%02d'%(c['kind'],name,i);c.select_set(True)
    bpy.ops.export_scene.fbx(filepath=OUT+'/'+name+'.fbx',use_selection=True,object_types={'MESH'},global_scale=1.0,apply_unit_scale=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='-Y',axis_up='Z',mesh_smooth_type='FACE',colors_type='LINEAR')
    man.append(dict(name=name,size_m=size,collision=collision,tris=sum(len(p.vertices)-2 for p in o.data.polygons)))
    bpy.ops.object.delete()
    for o in list(bpy.data.objects):bpy.data.objects.remove(o)
    parts=[];cols=[]
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete()
# ---- the school desk: origin at the centre of its top surface
for i in range(5):
    y=-760+380*i;box((0,y,-30),(4000,374,60),'aged_wood',7)
hbox((0,0,-30),(4000,1894,60))
for x in(-1850,1850):
    for y in(-800,800):box((x,y,-1230),(150,150,2340),'dark_wood',14);hbox((x,y,-1230),(150,150,2340))
for y in(-840,840):box((0,y,-170),(3600,50,220),'dark_wood',8)
for x in(-1900,1900):box((x,0,-170),(50,1550,220),'dark_wood',8)
lathe([(120,0),(125,6),(104,9),(98,2),(0,2)],(1700,620,0),'brass',n=48)   # ink well ring
lathe([(96,2.5),(0,2.6)],(1700,620,0),'iron_paint',n=48)
tube([(-1500,880,1),(300,880,1)],9,'dark_wood');tube([(-700,-905,1),(900,-903,1)],7,'dark_wood')   # pencil groove beads
for k in range(26):                                                       # a child's scratches
    x,y=R.uniform(-1800,1800),R.uniform(-850,850);a=R.uniform(0,3.14);l=R.uniform(30,110)
    tube([(x,y,.2),(x+math.cos(a)*l,y+math.sin(a)*l,.4)],R.uniform(1,2.2),'dark_wood',5)
for x,y in((-1900,-870),(1900,-870),(-1900,870),(1900,870),(0,-870),(0,870)):lathe([(16,0),(15,4),(0,6)],(x,y,0),'brass',n=16)
done('SM_MC_Desk')
# ---- plank from the bench: origin at the bench end
L=math.hypot(930,400);ang=math.degrees(math.atan2(400,930))
box((0,465,-216),(260,L,32),'aged_wood',6,rot=Rot('X',ang))
for y in(60,860):
    z=-y*400/930-.5
    for x in(-90,90):lathe([(11,0),(10,5),(0,7)],(x,y,z-1),'steel',n=12)
for y in range(140,860,110):box((0,y,-y*400/930+2),(230,22,14),'dark_wood',4,rot=Rot('X',ang))
done('SM_MC_Plank','complex')
# ---- ruler: origin on the hinge, 15 uu toward the high end of its middle
box((-15,0,0),(1000,100,14),'aged_wood',2.5)
for i in range(61):
    x=-490+i*16;l=30 if i%10==0 else 20 if i%5==0 else 12
    box((x-15+0,-50+l/2+3,7.1),(2.4,l,.8),'iron_paint',0)
for x in(-505,475):box((x,0,0),(22,103,16.5),'brass',2)
tube([(455,-52,9),(455,0,10.5),(455,52,9),(455,52,-9),(455,-52,-9),(455,-52,9)],2.4,'twine')
hbox((-15,0,0),(1000,100,14))
for x in(-27,27):box((x,0,-13),(10,104,14),'dark_wood',2);hbox((x,0,-13),(10,104,14))   # two cleats sit either side of the reel: no axle, just weight
box((300,0,32),(16,100,50),'dark_wood',2);hbox((300,0,32),(16,100,50))   # a stop block so the landed weight cannot skate back over the reel
done('SM_MC_Ruler')
# ---- cotton reel lying down as the fulcrum (origin on the desk)
lathe([(0,-86),(34,-85),(34,-70),(16,-66),(16,66),(34,70),(34,85),(0,86)],(0,0,34),'aged_wood',axis='y',n=32)
for i in range(60):
    y=-60+i*2.03;tube([(math.cos(a*math.pi/12)*(27+1.2*math.sin(i)),y+a*.085,34+math.sin(a*math.pi/12)*(27+1.2*math.sin(i))) for a in range(25)],1.15,'twine',4)
hbox((0,0,31),(30,170,62))
done('SM_MC_Fulcrum')
# ---- brass balance weight (origin at its middle)
lathe([(0,-55),(58,-55),(61,-50),(60,-42),(56,-38),(57,34),(61,40),(60,47),(40,52),(18,58),(14,70),(27,78),(29,90),(20,98),(0,100)],(0,0,0),'brass',n=48)
tube([(math.cos(a*math.pi/10)*16,math.sin(a*math.pi/10)*16,66) for a in range(21)],3.4,'twine')
tube([(16,0,66),(52,6,58),(66,12,20),(72,20,-30)],2.2,'twine')
hprism(59,-55,48,n=24);hprism(27,48,98,n=12)
done('SM_MC_Weight')
# ---- bamboo gutter pieces: split cane floor, two round rails, lashed
def trough(x0,x1,stop=False):
    L=x1-x0;cx=(x0+x1)/2
    for i in range(7):
        y=-72+24*i;tube([(x0,y,-9+abs(i-3)*.5),(cx,y+R.uniform(-1,1),-9.3+abs(i-3)*.5),(x1,y,-9+abs(i-3)*.5)],9.2+abs(i-3)*.2,'cork' if i==3 else 'aged_wood',10)
    for s in(-1,1):
        tube([(x0,s*96,14),(cx,s*97.5,15),(x1,s*96,14)],17,'aged_wood',14)
        for k in range(1,int(L//170)+1):lathe([(18.2,-5),(19.8,0),(18.2,5)],(x0+k*170-60,s*96.6,14),'dark_wood',axis='x',n=16)
    for x in(x0+28,x1-28):
        for d in(0,7,14):tube([(x+d,-113,14),(x+d,-95,-20),(x+d,0,-21),(x+d,95,-20),(x+d,113,14),(x+d,96,33),(x+d,85,14)],3,'twine',5)
    hbox((cx,0,-5),(L,200,10))
    for s in(-1,1):hbox((cx,s*96,19),(L,22,38))
    if stop:
        box((x1-8,0,20),(14,196,52),'cork',4);hbox((x1-8,0,20),(14,196,52))
trough(0,640,True)
lathe([(0,-112),(7,-112),(7,112),(0,112)],(0,0,-24),'steel',axis='y',n=12)
done('SM_MC_TroughA')
trough(-135,135);box((0,0,-23),(60,150,10),'dark_wood',3);done('SM_MC_TroughB')
trough(-420,420);done('SM_MC_TroughC')
# ---- corks under the gutter (origin on the desk, 100 tall: scale z in place)
lathe([(36,0),(38,4),(33,96),(30,100),(0,100)],(0,0,0),'cork',n=20);done('SM_MC_Stub','complex')
# ---- a deep tin cap on three threads, the little bucket (origin at its floor)
lathe([(0,-10),(66,-10),(70,-4),(69,52),(64,70),(59,70),(60,52),(58,0),(0,0)],(0,0,0),'brass',n=84,crimp=.045,cn=21)
lathe([(50,.4),(46,1.2),(0,1.0)],(0,0,0),'iron_paint',n=40)
for a in(90,210,330):
    c,s=math.cos(math.radians(a)),math.sin(math.radians(a));tube([(c*68,s*68,58),(c*40,s*40,112),(0,0,150)],2.2,'twine',6)
hbox((0,0,-6),(120,120,12))
for i in range(12):
    a=2*math.pi*i/12;hull([((r)*math.cos(a+d),(r)*math.sin(a+d),z) for r in(58,70) for d in(-.27,.27) for z in(-4,70)])
done('SM_MC_Cap')
# ---- matchstick latch with a hex nut tied on (origin at its middle, 180 long)
box((0,0,-8),(18,18,164),'aged_wood',2)
lathe([(0,70),(12,74),(15,86),(11,98),(0,101)],(0,0,0),'wax',n=16)
lathe([(12,40),(24,42),(24,62),(12,64)],(0,0,0),'steel',n=6,bevel=2)
for k in range(5):tube([(math.cos(a*math.pi/6)*12,math.sin(a*math.pi/6)*12,32+k*3+a*.2) for a in range(13)],1.8,'twine',5)
hbox((0,0,0),(18,18,180))
done('SM_MC_Peg')
# ---- cotton reel that rolls
lathe([(0,-66),(45,-65),(46,-55),(44,-52),(24,-48),(24,48),(44,52),(46,55),(45,65),(0,66)],(0,0,0),'aged_wood',axis='y',n=40)
for i in range(46):
    y=-46+i*2.0;tube([(math.cos(a*math.pi/12)*35,y+a*.083,math.sin(a*math.pi/12)*35) for a in range(25)],1.25,'twine',4)
lathe([(0,-67.5),(17,-67),(16,-66)],(0,0,0),'seedpacket',axis='y',n=24)
hprism(45.5,-66,66,axis='y',n=60)
done('SM_MC_Reel')
# ---- book wedge the reel waits on: falls toward +x (origin low end, on the desk)
for i in range(1):
    pts=[(-300,y,0) for y in(-90,90)]+[(0,y,0) for y in(-90,90)]+[(-300,y,44) for y in(-90,90)]+[(0,y,3) for y in(-90,90)]
    bm=bmesh.new();vs=[bm.verts.new(B(p)) for p in pts];bmesh.ops.convex_hull(bm,input=vs);obj(bm,'bookcloth',3);hull(pts)
box((-303,0,22),(8,186,46),'paper',2)
done('SM_MC_Ramp')
# ---- tall spool: the spare domino (origin at its middle, 220 tall)
lathe([(0,-110),(33,-109),(34,-96),(19,-90),(19,90),(34,96),(33,109),(0,110)],(0,0,0),'dark_wood',n=28)
for i in range(78):
    z=-86+i*2.2;tube([(math.cos(a*math.pi/10)*27,math.sin(a*math.pi/10)*27,z+a*.11) for a in range(21)],1.35,'twine',4)
lathe([(0,-110),(42,-109),(43,-101),(36,-96),(20,-95)],(0,0,0),'brass',n=36)
hprism(33.5,-96,110,n=16);hprism(42,-110,-96,n=20)
done('SM_MC_Spool')
# ---- seed packet domino (origin middle)
box((0,0,0),(34,130,210),'seedpacket',9);box((0,0,108),(8,132,18),'paper',2);box((0,0,-108),(8,132,14),'paper',2)
hbox((0,0,0),(34,130,224));done('SM_MC_Packet')
# ---- the small book (origin middle)
for x in(-28,28):box((x,0,0),(10,176,260),'bookcloth',3)
box((-2,6,0),(46,158,248),'paper',2);box((0,-85,0),(62,9,260),'bookcloth',4)
for z in(-80,80):box((0,-90,z),(58,3,10),'brass',1)
hbox((0,0,0),(66,180,260));done('SM_MC_Book')
# ---- jam jar lid with water (origin at its floor)
lathe([(0,-8),(98,-8),(103,-3),(102,26),(97,29),(95,24),(94,0),(0,0)],(0,0,0),'brass',n=64)
for k in range(3):lathe([(102,5+k*7),(105,7+k*7),(102,9+k*7)],(0,0,0),'brass',n=64)
hbox((0,0,-4),(180,180,8))
for i in range(10):
    a=2*math.pi*i/10;hull([(r*math.cos(a+d),r*math.sin(a+d),z) for r in(92,102) for d in(-.32,.32) for z in(-4,26)])
done('SM_MC_Lid')
lathe([(0,0),(92,0),(94,.8),(0,1.4)],(0,0,0),'glass',n=48);done('SM_MC_Water')
# ---- the glass marble, one true sphere for the physics
bm=bmesh.new();bmesh.ops.create_icosphere(bm,subdivisions=4,radius=.27);obj(bm,'glass',0)
tube([(-18,-4,-6),(-6,6,3),(7,-5,-2),(19,3,6)],3.2,'seedpacket',8)
bm=bmesh.new();bmesh.ops.create_icosphere(bm,subdivisions=2,radius=.27);me=bpy.data.meshes.new('s');bm.to_mesh(me);bm.free();o=bpy.data.objects.new('s',me);bpy.context.collection.objects.link(o);o['kind']='USP';cols.append(o)
done('SM_MC_Marble')
# ---- a nail-and-dowel arm that carries thread: post at the origin, arm reaching toward -y
box((0,0,150),(30,30,300),'dark_wood',5);box((0,-70,292),(24,170,22),'aged_wood',4)
lathe([(5,-30),(5,6),(9,8),(0,11)],(0,-140,290),'steel',n=10)
for k in range(6):tube([(math.cos(a*math.pi/6)*21,math.sin(a*math.pi/6)*21,268+k*5+a*.35) for a in range(13)],2.4,'twine',5)
lathe([(34,0),(30,14),(0,16)],(0,0,0),'wax',n=20)
hbox((0,0,150),(30,30,300))
done('SM_MC_Arm')
# ---- card backstop pinned upright (origin on the desk)
box((0,0,95),(12,200,190),'paper',2);box((-7,0,150),(2,120,50),'seedpacketb',0)
for y in(-70,70):lathe([(9,0),(8,4),(0,6)],(-8,y,185),'brass',axis='x',n=10)
hbox((0,0,95),(12,200,190));done('SM_MC_Card')
# ---- pull-cord bell (origin at its mouth)
lathe([(44,0),(46,5),(36,12),(30,40),(20,62),(8,68),(0,69)],(0,0,0),'brass',n=36)
lathe([(34,2),(26,36),(0,52)],(0,0,0),'iron_paint',n=36);lathe([(0,-14),(10,-8),(11,0),(0,8)],(0,0,0),'steel',n=14)
tube([(0,0,66),(2,1,84),(-2,0,100),(0,0,112)],3,'twine')
done('SM_MC_Bell','complex')
# ---- paper pinwheel: hub at origin, spins about y
for i in range(6):
    a=i*math.pi/3;p=lambda r,t,y:(r*math.cos(a+t),y,r*math.sin(a+t))
    bm=bmesh.new();v=[bm.verts.new(B(p(*q))) for q in((8,0,0),(150,0,4),(128,.55,-30),(8,.9,-2))];bm.faces.new(v)
    v2=[bm.verts.new(x.co+Vector((0,.008,0))) for x in v];bm.faces.new(v2[::-1])
    for j in range(4):bm.faces.new((v[j],v2[j],v2[(j+1)%4],v[(j+1)%4]))
    obj(bm,'seedpacketb' if i%2 else 'seedpacket',0)
lathe([(0,-18),(13,-16),(10,4),(0,6)],(0,0,0),'brass',axis='y',n=14)
done('SM_MC_Blades','complex')
# ---- the cog train: wheels of one tooth size (module 10), axis along y, facing you
def gear(z,dress):
    m=10.0;rp=m*z/2;ro=rp+m;ri=rp-1.25*m;pts=[]
    off=0 if z!=24 else math.pi/z          # a gap of the middle wheel meets a tooth of its neighbours
    for i in range(z):
        a=2*math.pi*i/z+off;st=2*math.pi/z
        for f,r in((-.36,ri),(-.27,ri),(-.23,rp),(-.12,ro),(.12,ro),(.23,rp),(.27,ri),(.36,ri)):
            pts.append((r*math.cos(a+f*st),r*math.sin(a+f*st)))
    bm=bmesh.new();v1=[bm.verts.new(B((x,-11,zz))) for x,zz in pts];v2=[bm.verts.new(B((x,11,zz))) for x,zz in pts];n=len(pts)
    for i in range(n):bm.faces.new((v1[i],v1[(i+1)%n],v2[(i+1)%n],v2[i]))
    bm.faces.new(v1);bm.faces.new(v2[::-1]);obj(bm,'aged_wood' if z==36 else 'brass' if z==12 else 'iron_paint',1.6)
    dress(rp)
def d12(r):
    lathe([(0,-30),(28,-29),(31,-24),(30,-12)],(0,0,0),'brass',axis='y',n=42,crimp=.05,cn=21);lathe([(0,-44),(6,-42),(6,-28)],(0,0,0),'steel',axis='y',n=10)
def d24(r):
    lathe([(0,-22),(78,-21),(86,-16),(84,-11)],(0,0,0),'seedpacket',axis='y',n=84,crimp=.04,cn=21)
    for a in range(4):lathe([(9,-27),(10,-22)],(34*math.cos(a*1.57+.78),0,34*math.sin(a*1.57+.78)),'iron_paint',axis='y',n=14)
    lathe([(0,-36),(12,-33),(12,-20)],(0,0,0),'brass',axis='y',n=12)
def d36(r):
    lathe([(150,-13),(150,-20),(136,-21),(134,-12)],(0,0,0),'brass',axis='y',n=64)
    for k in range(3):
        a=k*math.pi/3;tube([(-140*math.cos(a),-17,-140*math.sin(a)),(140*math.cos(a),-17,140*math.sin(a))],7,'dark_wood',8)
    lathe([(0,-34),(118,-33),(120,-28),(118,-22),(122,-18),(0,-18)],(0,0,0),'cork',axis='y',n=48)
    lathe([(0,-50),(14,-46),(14,-34)],(0,0,0),'steel',axis='y',n=12)
for z,d in((12,d12),(24,d24),(36,d36)):
    gear(z,d);done('SM_MC_Cog%d'%z,'complex')
# ---- a short pencil, 100 tall, stood as a post (scale it in height)
lathe([(14,0),(14,82),(3,97),(0,100)],(0,0,0),'seedpacketb',n=6,bevel=1.2);lathe([(14.2,82),(4,96)],(0,0,0),'aged_wood',n=6);lathe([(4.2,95.6),(0,101)],(0,0,0),'iron_paint',n=6)
hprism(14,0,96,n=6)
done('SM_MC_Pencil')
json.dump(man,open(OUT+'/manifest.json','w'),indent=1)
print('BUILT',len(man),sum(m['tris'] for m in man))
