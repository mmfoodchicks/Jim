import sys,os,time; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE)
import bpy,numpy as np, fpkit as K, rig, glove as G, fpv
from holds import *; from mathutils import Vector, Matrix
OUT=HERE+'/out'; want=sys.argv[sys.argv.index('--')+1:]; RES=(480,270)
fpv.reset(); o,q,W,mem,palm,g=G.base(); H=Hand(q,W); PO=Poses(H)
def mat(n,c,r):
    m=bpy.data.materials.new(n); m.use_nodes=True; b=m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value=(*c,1); b.inputs['Roughness'].default_value=r; return m
mg=mat('glove',(.10,.07,.055),.55); ms=mat('sleeve',(.30,.29,.25),.85); K.set_co(o.data,q); o.data.materials.clear(); o.data.materials.append(mg); [setattr(p,'use_smooth',True) for p in o.data.polygons]; o.hide_render=True
HD='/home/user/Jim/QuietRiftEnigma/Saved/QRArtCache/polyhaven_hdri'; hd=[os.path.join(d,f) for d,_,fs in os.walk(HD) for f in fs if f.endswith(('.hdr','.exr'))]
fpv.world(hdr=hd[0],strength=.9); fpv.sun(2.6,(.45,-.5,-.75)); fpv.camera(res=RES,samples=8); bpy.context.scene.camera.data.clip_start=.10; bpy.context.scene.render.threads=2
def put(tag,item,anchor,rot,hands,fov=90):
    T=np.eye(4); T[:3,:3]=item_R(rot); T[:3,3]=u2b(anchor); made=[]
    if item: i=fpv.load_item(item); i.matrix_world=Matrix(T.tolist()); made.append(i)
    for name,M,side in hands:
        pose,C=PO.get(name); M=M(C,T,side); mir=side=='L'; me=o.data.copy(); A=T@(MIR@M if mir else M)
        w=b2u(A[:3,3]); e=elbow(w,side); hs,raw=clamp(np.linalg.inv(A[:3,:3])@u2b(e-w)); d=b2u(A[:3,:3]@hs)          # where the forearm goes, camera space
        p=H.posed(dict(pose,bend=hs),A); K.set_co(me,p)
        if mir: me.flip_normals()
        x=bpy.data.objects.new('hand',me); bpy.context.scene.collection.objects.link(x); made.append(x); dd=unit(u2b(d))
        b=u2b(w)+dd*.030; L=.40; c=b+dd*L/2
        bpy.ops.mesh.primitive_cone_add(vertices=40,radius1=.043,radius2=.058,depth=L,end_fill_type='NOTHING',location=tuple(c),rotation=Vector(dd).to_track_quat('Z','Y').to_euler()); s=bpy.context.object; s.data.materials.append(ms); [setattr(p,'use_smooth',True) for p in s.data.polygons]; made.append(s)
        print('  %-8s %s %-7s wrist (%3.0f %3.0f %3.0f) elbow (%3.0f %3.0f %3.0f) raw bend %3.0f  forearm %s hand-space %s'%(tag,side,name,*w,*e,raw,unit(d).round(2),hs.round(2)))
    cam=bpy.context.scene.camera; cam.data.angle=math.radians(fov); fpv.shot(f'{OUT}/h_{tag}.png'); [bpy.data.objects.remove(x) for x in made]
R=np.array
AXE=rotator((.34,-.20,1),(-1,0,.34)); SWD=rotator((.42,-.30,1),(-1,0,.42))
def on(o_=(0,0,0),th=(1,0,0),keep=None): return lambda C,T,side: autobar(C,T,o_,th,side,keep)
def shift(o_,pitch=0.):
    a=math.radians(pitch); Ry=np.array([[math.cos(a),0,-math.sin(a)],[0,1,0],[math.sin(a),0,math.cos(a)]]); M=np.eye(4); M[:3,:3]=Ry; M[:3,3]=o_; return lambda C,T,side: M@C
HOLDS=dict(
 carbine=('SM_WPN_CARBINE',(26.5,10.5,-13.5),(1.5,-3,-2),[('trig',shift((0,0,0)),'R'),('cradle',shift((.225,0,.087)),'L')]),
 smg=('SM_WPN_SMG_COMPACT',(29,9.5,-12.5),(1.5,-3,-2),[('trig',shift((.004,0,.014),4),'R'),('cradle',shift((.142,0,.060)),'L')]),
 dmr=('SM_WPN_DMR',(25,11,-14.5),(1.5,-3,-2),[('trig',shift((0,0,0)),'R'),('cradle',shift((.235,0,.091)),'L')]),
 longr=('SM_WPN_LONGRANGE_SNIPER',(24,11,-14.5),(1.5,-3,-2),[('trig',shift((.004,0,-.002),8),'R'),('cradle',shift((.215,0,.079)),'L')]),
 bolt=('SM_WPN_BOLT_SNIPER',(30,10.5,-12.5),(1.5,-3,-2),[('stock',shift((0,0,0)),'R'),('cradle',shift((.285,0,.041)),'L')]),
 pistol=('SM_WPN_SERVICE_PISTOL',(38,9,-13),(1,-4,0),[('pistol',shift((0,0,0)),'R')]),
 axe=('SM_WPN_STONE_AXE',(40,17,-19),AXE,[('haft',on(),'R')]),
 sword=('SM_WPN_BLACKGLASS_SWORD',(40,17,-19),SWD,[('slim',on(),'R')]),
 knife=('SM_WPN_BONE_KNIFE',(38,14,-15),rotator((.80,-.42,.42),(-.42,0,.80)),[('slim',on(),'R')]),
 pick=('SM_WPN_PICKAXE',(40,17,-20),rotator((.40,-.30,1),(-1,0,.40)),[('haft',on(),'R')]),
 spear=('SM_WPN_STONE_SPEAR',(24,15,-19),(5,-7,0),[('haft',on(),'R'),('haft',on((.30,0,0)),'L')]),
 bow=('SM_WPN_SHORTBOW',(46,-15,-12),rotator((1,.12,.02),(-.02,.42,1)),[('haft',on((0,0,0),(0,0,1),lambda n:n[1]>.2),'L')]),
 shield=('SM_WPN_RIOT_SHIELD',(40,-15,-20),(0,8,0),[('slim',on((0,0,0),(0,0,1),lambda n:n[0]>.15),'L')]),
 can=('SM_CON_CONTACT_CLEANER_CAN',(38,14,-14),(0,-15,0),[('can',on((0,0,0),(0,0,1)),'R')]),
)
t=time.time()
for k in (want or HOLDS): it,a,r,h=HOLDS[k]; put(k,it,a,r,h)
print('%.0fs'%(time.time()-t))
