"""First-person camera, offline: what the player sees with an item (and hands) at the game's own anchors.
Unreal: X forward, Y right, Z up, cm. Blender here: X forward, Y left, Z up, metres."""
import bpy, os, sys, json, math, numpy as np
from mathutils import Matrix, Vector
PROJ='/home/user/Jim/QuietRiftEnigma'; MESH=PROJ+'/Content/Meshes'
MAN=json.load(open(MESH+'/QR_PBR_Manifest.json'))['meshes']
def ue_mat(loc,rot,scale=(1,1,1)):
    """loc cm (X,Y,Z), rot (pitch,yaw,roll) degrees -> Blender 4x4 (metres)"""
    p,y,r=[math.radians(a) for a in rot]
    # UE: extrinsic roll, pitch, yaw; mirrored into right-handed axes (Y flips)
    M=Matrix.Rotation(-y,4,'Z')@Matrix.Rotation(-p,4,'Y')@Matrix.Rotation(r,4,'X')
    return Matrix.Translation((loc[0]/100,-loc[1]/100,loc[2]/100))@M@Matrix.Diagonal((scale[0],scale[1],scale[2],1))
def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
def pbr(name,rec):
    mats=[]
    for i,s in enumerate(rec['slots']):
        m=bpy.data.materials.new(f'{name}_{i}'); m.use_nodes=True; nt=m.node_tree; b=nt.nodes['Principled BSDF']
        def img(k,nc):
            p=os.path.join(MESH,s[k]) if s.get(k) else None
            if not p or not os.path.exists(p): return None
            t=nt.nodes.new('ShaderNodeTexImage'); t.image=bpy.data.images.load(p,check_existing=True)
            if nc: t.image.colorspace_settings.name='Non-Color'
            return t
        bc=img('bc',False); n=img('n',True); orm=img('orm',True)
        if bc: nt.links.new(bc.outputs['Color'],b.inputs['Base Color'])
        if orm:
            sp=nt.nodes.new('ShaderNodeSeparateColor'); nt.links.new(orm.outputs['Color'],sp.inputs[0]); nt.links.new(sp.outputs[1],b.inputs['Roughness']); nt.links.new(sp.outputs[2],b.inputs['Metallic'])
        if n:
            sp=nt.nodes.new('ShaderNodeSeparateColor'); inv=nt.nodes.new('ShaderNodeMath'); inv.operation='SUBTRACT'; inv.inputs[0].default_value=1; cm=nt.nodes.new('ShaderNodeCombineColor')
            nt.links.new(n.outputs['Color'],sp.inputs[0]); nt.links.new(sp.outputs[0],cm.inputs[0]); nt.links.new(sp.outputs[1],inv.inputs[1]); nt.links.new(inv.outputs[0],cm.inputs[1]); nt.links.new(sp.outputs[2],cm.inputs[2])
            nm=nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(cm.outputs[0],nm.inputs['Color']); nt.links.new(nm.outputs[0],b.inputs['Normal'])
        mats.append(m)
    return mats
_cache={}
def load_item(name):
    """Import SM_<...>.fbx, return one mesh object at identity (origin = grip) with its baked look."""
    if name in _cache:
        o=bpy.data.objects.new(name,_cache[name]); bpy.context.scene.collection.objects.link(o); return o
    rec=MAN.get(name); path=f"{MESH}/{rec['folder']}/{name}.fbx" if rec else None
    if not path or not os.path.exists(path):
        import glob; g=glob.glob(f'{MESH}/**/{name}.fbx',recursive=True); path=g[0]
    before=set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=path); new=[o for o in bpy.data.objects if o not in before]
    ms=[o for o in new if o.type=='MESH' and not o.name.startswith('UCX')]
    dg=bpy.context.evaluated_depsgraph_get()
    import bmesh
    bm=bmesh.new(); mats=[]
    for o in ms:
        me=o.data.copy(); me.transform(o.matrix_world); base=len(mats)
        for m in o.data.materials: mats.append(m)
        for p in me.polygons: p.material_index+=base
        bm.from_mesh(me)
    me=bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    socks={o.name.split('.')[0]:o.matrix_world.copy() for o in new if o.type=='EMPTY'}
    pm=pbr(name,rec) if rec else []
    for m in (pm if len(pm)==max(1,len(mats)) else mats): me.materials.append(m)
    for o in new: bpy.data.objects.remove(o)
    me['socks']=json.dumps({k:[list(r) for r in v] for k,v in socks.items()})
    _cache[name]=me; o=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(o); return o
def co(me):
    a=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',a); return a.reshape(-1,3).astype(float)
def anchor(name,rec=None):
    """the class rules of AQRCharacter::RefreshHeldItemMesh"""
    me=_cache[name]; p=co(me)*100; reach=p[:,0].max(); socks=json.loads(me['socks']); gun=any('Muzzle' in k for k in socks); kind=(MAN.get(name) or {}).get('kind','')
    if 'SHIELD' in name: return (46,-6,-36),(0,-25,0)
    if not gun and reach>90: return (14,16,-26),(10,-4,0)
    if gun and reach>35: return (20,11,-19),(-1,-2,0)
    if gun: return (32,10,-16),(-1,-3,0)
    if reach>20: return (30,18,-30),(40,-8,0)
    return (30,12,-17),(-5,-10,0)
def world(hdr=None,strength=1.0,bg=(.35,.42,.5)):
    sc=bpy.context.scene; w=bpy.data.worlds.get('W') or bpy.data.worlds.new('W'); sc.world=w; w.use_nodes=True; nt=w.node_tree
    b=nt.nodes['Background']; b.inputs[1].default_value=strength
    if hdr and os.path.exists(hdr):
        t=nt.nodes.new('ShaderNodeTexEnvironment'); t.image=bpy.data.images.load(hdr,check_existing=True); nt.links.new(t.outputs[0],b.inputs[0])
    else: b.inputs[0].default_value=(*bg,1)
def camera(fov=90,res=(960,540),samples=24,loc=(0,0,0),look=None):
    sc=bpy.context.scene; sc.render.engine='CYCLES'; sc.cycles.device='CPU'; sc.cycles.samples=samples; sc.cycles.use_denoising=True
    sc.render.threads_mode='FIXED'; sc.render.threads=3; sc.render.resolution_x,sc.render.resolution_y=res; sc.render.resolution_percentage=100
    sc.view_settings.view_transform='AgX'; sc.render.film_transparent=False
    c=bpy.data.objects.get('cam') or bpy.data.objects.new('cam',bpy.data.cameras.new('cam'))
    if c.name not in sc.collection.objects: sc.collection.objects.link(c)
    sc.camera=c; c.data.sensor_fit='HORIZONTAL'; c.data.angle=math.radians(fov); c.data.clip_start=.01; c.location=loc
    d=Vector(look)-Vector(loc) if look is not None else Vector((1,0,0)); c.rotation_euler=d.to_track_quat('-Z','Y').to_euler(); return c
def sun(energy=3.0,dirn=(-.35,.55,-.8),col=(1,.95,.88),angle=3):
    l=bpy.data.lights.get('sun') or bpy.data.lights.new('sun','SUN'); l.energy=energy; l.color=col; l.angle=math.radians(angle)
    o=bpy.data.objects.get('sun') or bpy.data.objects.new('sun',l)
    if o.name not in bpy.context.scene.collection.objects: bpy.context.scene.collection.objects.link(o)
    o.rotation_euler=Vector(dirn).to_track_quat('-Z','Y').to_euler()
def shot(path): bpy.context.scene.render.filepath=path; bpy.ops.render.render(write_still=True)
