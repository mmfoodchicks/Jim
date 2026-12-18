"""Blender 4.3: blender -b -t 4 -P build_atlas.py. Output beside script."""
import bpy as b, math as m, random, os
from mathutils import Vector as V
os.chdir(os.path.dirname(os.path.abspath(__file__)))
b.ops.wm.read_factory_settings(use_empty=True)
s=b.context.scene
rng=random.Random(2042)
def mat(name,rgb,metal=0,rough=.48,emit=0):
    a=b.data.materials.new(name);a.use_nodes=True
    p=a.node_tree.nodes.get('Principled BSDF')
    for k,v in [('Base Color',(*rgb,1)),('Metallic',metal),('Roughness',rough),('Emission Color',(*rgb,1)),('Emission Strength',emit)]:p.inputs[k].default_value=v
    return a
case=mat('Magnesium',(.135,.145,.154),.76,.36)
rub=mat('Elastomer',(.012,.016,.019))
bone=mat('Ceramic',(.67,.55,.395),.22)
silver=mat('Milled',(.48,.51,.53),.9,.28)
dark=mat('Gasket',(.004,.007,.01),.15)
orange=mat('Rescue',(.95,.18,.023),.25)
aqua=mat('Signal',(.13,.79,.87),0,.4,1.2)
lens=mat('Optics',(.012,.046,.085),.65,.14)
screen=mat('ATLAS_Display',(.005,.018,.029),.1,.32)
def finish(o,a,g='Body',bev=0):
    o.name=g;o.data.materials.append(a);o['group']=g
    if bev>=.1:
        md=o.modifiers.new('Fillet','BEVEL');md.width=bev;md.segments=2 if bev>.35 else 1;md.harden_normals=True
        o.modifiers.new('Normals','WEIGHTED_NORMAL')
    return o
# Dimensions in millimetres, front +Z. Rounded profiles with independent edge radii.
def plate(x,y,z,w,h,d,r,a,g='Body',f=.25):
    pts=[]
    for i,(u,v) in enumerate([(1,1),(-1,1),(-1,-1),(1,-1)]):
        steps=6 if r>3 else 3 if r>1 else 1
        for j in range(steps+1):
            t=(i+j/steps)*m.pi/2
            pts.append((u*(w/2-r)+r*m.cos(t),v*(h/2-r)+r*m.sin(t)))
    n=len(pts);faces=[tuple(reversed(range(n))),tuple(range(n,n*2))]
    faces += [(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
    mesh=b.data.meshes.new(g);mesh.from_pydata([(u,v,k*d/2) for k in (-1,1) for u,v in pts],[],faces);mesh.update()
    o=b.data.objects.new(g,mesh);s.collection.objects.link(o);o.location=(x,y,z)
    return finish(o,a,g,min(d*.4,f))
def disk(x,y,z,r,d,a,n=24):
    b.ops.mesh.primitive_cylinder_add(vertices=n,radius=r,depth=d,location=(x,y,z))
    return finish(b.context.object,a,bev=min(.14,d*.3))
def label(x,y,z,t,size,a,g='Body',back=False):
    b.ops.object.text_add(location=(x,y,z));o=b.context.object
    o.data.body=t;o.data.align_x='CENTER';o.data.align_y='CENTER';o.data.size=size;o.data.space_character=1.23;o.data.resolution_u=3
    if back:o.rotation_euler.y=m.pi
    b.ops.object.convert(target='MESH');finish(b.context.object,a,g)
plate(0,0,0,298,174,16,15,rub,f=2)
plate(0,0,5,295,171,8,14,case,f=1.3)
plate(0,0,-6,294,169,7,14,case,f=1.5)
plate(0,0,9,266,151,1.8,7,dark,f=.65)
plate(0,0,9.9,260,145,.65,4,lens)
# A dedicated, full UV0 plane for a 16:9 live display.
b.ops.mesh.primitive_plane_add(size=2,location=(0,0,10.3))
o=finish(b.context.object,screen,'Display');o.scale=(128,72,1)
for side in (-1,1):
    x=141*side
    plate(x,0,8,15,146,4,6,bone,f=.75)
    plate(x,0,-8,15,144,5,6,rub)
    for i in range(16):plate(x,i*6-45,-10.6,12,2,1,.8,dark)
    for end in (-1,1):
        plate(side*139,end*77,0,23,23,21,9,rub,f=1.8)
        X,Y=side*137,end*75
        for r,z,a,n in [(4,10.55,dark,24),(3.3,10.8,silver,24),(1.65,11.06,dark,6)]:disk(X,Y,z,r,.45,a,n)
        for i in range(4):
            plate(side*(144-i*2),end*(70+i*3.4),10.55,6,.9,.45,.35,case).rotation_euler.z=side*end*.51
    for j in range(6):
        plate(side*(87+j*4),-80,9.12,2,5,.48,.87,dark)
    # Rear attachment sockets
    for end in [-1,1]:
        plate(side*106,end*53,-10,27,9,3,3,rub)
        plate(side*106,end*53,-11.5,20,4,.5,1.8,silver)
plate(0,80,9.1,28,9,1,4,dark)
for x in (-6,6):
    disk(x,80,9.65,3.6,.5,case);disk(x,80,10,2.8,.4,lens);disk(x-.8,80.7,10.23,.55,.12,aqua)
label(-105,80,9.14,'A T L A S',6.8,silver)
label(0,-80,9.12,'FIELD SYSTEMS   /   A–07',3.3,bone)
plate(113,80,9.25,26,10,1.25,3,dark)
plate(113,80,10.45,23,8,2,2,orange,'Wake',.65)
label(113,80,11.5,'WAKE',4,dark,'Wake')
plate(75,80,9.22,33,8.5,.5,.7,bone)
for i in range(44):
    plate(61+i*.63,81.3,9.52,rng.choice([.19,.35,.5]),3.8,.11,.07,dark,f=0)
label(75,77.8,9.54,'INV  048732',2.25,dark)
disk(-24,80,9.15,1.3,.5,aqua)
plate(141,24,10,13,32,2,4,dark)
b.ops.mesh.primitive_cylinder_add(vertices=32,radius=5.2,depth=22,location=(141,24,9),rotation=(m.pi/2,0,0))
finish(b.context.object,rub,'Wheel',.4)
for i in range(28):
    t=i*m.tau/28
    plate(141+5.15*m.sin(t),24,9+5.15*m.cos(t),.65,20,.55,.27,case,'Wheel').rotation_euler.y=t
for y in (-24,-10):plate(-141,y,10,8,11,2,2,case)
for y,t in [(-24,'-'),(-10,'+')]: label(-141,y,11.1,t,6,bone)
plate(0,0,-9.6,162,121,2,9,dark)
plate(0,0,-10.6,159,118,2,8,case)
label(0,13,-11.7,'A T L A S',16,silver,back=True)
label(0,-2,-11.7,'SERVICE   /   ISOLATE BEFORE RELEASE',3.6,bone,back=True)
for i in range(9):disk(i*6-24,-46,-11.8,1.7,.6,bone)
for side in (-1,1):
    for i in range(7):plate(side*109,i*5-15,-9.55,31,2.6,.6,1,dark)
# Scuffed edges where the shell contacts a surface.
for i in range(88):
    x=rng.uniform(-127,127);y=rng.choice([-1,1])*rng.uniform(83.3,84.05)
    plate(x,y,9.02,rng.uniform(.32,2.7),rng.uniform(.13,.4),.065,.055,silver,f=0).rotation_euler.z=rng.uniform(-.34,.34)
# Evaluate modifiers once, consolidate static parts and preserve mechanical pivots.
b.ops.object.select_all(action='SELECT');b.ops.object.convert(target='MESH')
groups={}
for g,pivot in [('Body',(0,0,0)),('Wheel',(141,24,9)),('Wake',(113,80,10.45)),('Display',(0,0,10.3))]:
    b.ops.object.select_all(action='DESELECT')
    for o in list(s.objects):
        if o.get('group')==g:o.select_set(True);b.context.view_layer.objects.active=o
    if len(b.context.selected_objects)>1:b.ops.object.join()
    o=b.context.object;o.name='ATLAS_'+g
    s.cursor.location=pivot;b.ops.object.origin_set(type='ORIGIN_CURSOR')
    o.location*=.001;o.scale*=.001;b.ops.object.transform_apply(location=False,rotation=True,scale=True)
    groups[g]=o
s.cursor.location=(0,0,0)
for g in ['Wheel','Wake','Display']:groups[g].parent=groups['Body']
b.ops.export_scene.gltf(filepath=os.path.abspath('ATLAS.glb'),export_format='GLB',export_animations=False)
# Relative device-only animation study, neutral at the reading pose.
root=groups['Body'];s.render.fps=30;s.frame_start=1;s.frame_end=60
for frame,y,z,pitch,roll in [(1,-.245,-.072,59,-12),(7,-.085,-.036,27,-6),(14,.004,.002,-2,1),(18,0,0,0,0),(46,0,0,0,0),(51,-.036,-.016,13,-3),(60,-.245,-.072,59,-12)]:
    root.location=(0,y,z);root.rotation_euler=(m.radians(pitch),0,m.radians(roll))
    for prop in ['location','rotation_euler']:root.keyframe_insert(data_path=prop,frame=frame)
root.animation_data.action.name='ATLAS_Raise_Hold_Lower'
s.frame_set(24)
b.ops.export_scene.gltf(filepath=os.path.abspath('ATLAS_Motion.glb'),export_format='GLB',export_animations=True)
# Render-only boot graphics, excluded from both game exports.
screen.node_tree.nodes.get('Principled BSDF').inputs['Specular IOR Level'].default_value=.04
def boot(x,y,t,size,a):
    label(x,y,10.5,t,size,a)
    o=b.context.object;o.scale*=.001;o.location*=.001
white=mat('Display white',(.78,.88,.91),emit=1)
boot(0,9,'A T L A S',19,white)
boot(0,-10,'FIELD TERMINAL    /    07',4.3,aqua)
boot(-94,61,'SURFACE   /   OFFLINE',3.1,aqua)
boot(92,-61,'VERA    •    LOCAL',3.1,aqua)
for i in range(47):
    o=plate((i-23)*1.4,-35,10.5,.52,1.2+abs(m.sin(i*.55))*9*m.exp(-((i-23)/10)**2),.1,.2,aqua)
    o.scale*=.001;o.location*=.001
b.ops.mesh.primitive_plane_add(size=2,location=(0,0,-.0122));finish(b.context.object,mat('Stage',(.028,.039,.052)))
def aim(o):o.rotation_euler=(-o.location).to_track_quat('-Z','Y').to_euler()
b.ops.object.camera_add(location=(.083,-.213,.535));s.camera=b.context.object;aim(s.camera)
from mathutils import Euler
s.camera.rotation_euler=(s.camera.rotation_euler.to_matrix() @ Euler((0,0,-.29)).to_matrix()).to_euler();s.camera.data.lens=53;s.camera.data.clip_start=.005
for pos,power,col in [((-.25,.16,.36),4,(1,.84,.67)),((.24,-.16,.19),1.7,(.65,.84,1)),((.08,.31,.04),4,(.59,.8,1))]:
    b.ops.object.light_add(type='AREA',location=pos);l=b.context.object;aim(l);l.data.energy=power;l.data.size=.22;l.data.color=col
s.world=b.data.worlds.new('Studio');s.world.color=(.2,.22,.25)
s.render.engine='CYCLES';s.cycles.samples=18;s.cycles.use_denoising=False
s.render.resolution_x=1440;s.render.resolution_y=960;s.render.resolution_percentage=100
s.render.filepath=os.path.abspath('ATLAS.png');b.ops.render.render(write_still=True)
