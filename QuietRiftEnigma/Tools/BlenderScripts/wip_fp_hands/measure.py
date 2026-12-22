"""grip cross-sections and top profile of every item with a Grip socket"""
import sys,os,json; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE)
import bpy,numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
ROOT='/home/user/Jim/QuietRiftEnigma/Content/Meshes'; M=json.load(open(ROOT+'/QR_PBR_Manifest.json'))['meshes']
want=[a for a in sys.argv[sys.argv.index('--')+1:]]; kinds=set(want)
paths={f[:-4]:os.path.join(d,f) for d,_,fs in os.walk(ROOT) for f in fs if f.endswith('.fbx')}
out={}
for n,r in sorted(M.items()):
    if r['kind'] not in kinds or n not in paths: continue
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=paths[n]); 
    ms=[o for o in bpy.data.objects if o.type=='MESH' and not o.name.startswith('UCX')]; V=[];F=[];b=0
    for o in ms:
        me=o.data; mw=np.array(o.matrix_world); co=np.empty(len(me.vertices)*3); me.vertices.foreach_get('co',co); co=co.reshape(-1,3)@mw[:3,:3].T+mw[:3,3]; V.append(co); F+=[[i+b for i in p.vertices] for p in me.polygons]; b+=len(co)
    V=np.vstack(V)*100; bv=BVHTree.FromPolygons(V.tolist(),F); lo,hi=V.min(0),V.max(0)
    # radius of the item in the plane across X at x, by rays coming in from outside
    def ext(x):
        res=[]
        for a in range(0,360,30):
            d=Vector((0,np.cos(np.radians(a)),np.sin(np.radians(a)))); h=bv.ray_cast(Vector((x,0,0))+d*200,-d); res.append(round(200-h[3],1) if h[0] is not None and h[3]<200 else None)
        return res
    out[n]=dict(lo=lo.round(1).tolist(),hi=hi.round(1).tolist(),x={x:ext(x) for x in (-8,-5,-2.5,0,2.5,5,8,12,20,30,45)})
    print(n,'x',lo[0].round(1),hi[0].round(1),'y',lo[1].round(1),hi[1].round(1),'z',lo[2].round(1),hi[2].round(1))
    for x in (-8,-4,0,4,8): 
        e=ext(x); print('    x=%3d  +y %s +z %s -y %s -z %s'%(x,e[0],e[3],e[6],e[9]))
