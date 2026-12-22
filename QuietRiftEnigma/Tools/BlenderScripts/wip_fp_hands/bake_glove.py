"""High detail -> game glove: UVs, stitches, leather, textures. Saves glove_low.npz (rest pose, weights, UV mesh) + PNGs."""
import sys,os,time; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE); sys.path.insert(0,'/home/user/Jim/QuietRiftEnigma/Tools/BlenderScripts')
import bpy,bmesh,math,numpy as np, fpkit as K, rig, glove as G, qr_pbr_pipeline as P
from mathutils import Vector
RES=int(os.environ.get('RES','2048')); OUT=os.environ.get('TEX',HERE+'/tex'); os.makedirs(OUT,exist_ok=True); MM=1e-3; t0=time.time()
def say(*a): print('[%5.1fs]'%(time.time()-t0),*a,flush=True)
P.reset_scene()
sc=bpy.context.scene; sc.render.engine='CYCLES'; sc.cycles.device='CPU'; sc.render.threads_mode='FIXED'; sc.render.threads=int(os.environ.get('THR','3'))
o,q,W,mem,palm,g=G.base(); lowme=o.data; K.set_co(lowme,q)
for f,m in mem.items(): K.attr(lowme,'m_'+f,m)
K.attr(lowme,'palm',palm); K.attr(lowme,'g',g)
for i,b in enumerate(rig.NAMES): K.attr(lowme,'w_'+b,W[:,i])
# ── dense copy ──
hi=o.copy(); hi.data=lowme.copy(); hi.name='hi'; sc.collection.objects.link(hi); s=hi.modifiers.new('s','SUBSURF'); s.levels=2; G.apply(hi,s); hm=hi.data
def fields(me):
    x=K.co(me); N=K.nor(me); mm={f:K.get_attr(me,'m_'+f).astype(float) for f in mem}; pm=K.get_attr(me,'palm').astype(float)
    fid,ss,th,h,rad,lat=G.coords(x,mm); return x,N,mm,pm,fid,ss,th,h,rad
x,N,mm,pm,fid,ss,th,h,rad=fields(hm); R=G.relief(x,N,fid,ss,th,h,rad,mm,pm); e=K.edges(hm); n=len(x)
top=x+N*R['H'][:,None]; sm=K.smooth(R['H'],e,n,14,.5); conv=(R['H']-sm)/(.35*MM)
wide=K.smooth(R['H'],e,n,60,.5); conv2=(sm-wide)/(.45*MM)
say('relief',n)
# ── stitches: small thread capsules along seam lines ──
def runs(field,level,keep): return K.contours(hm,top,field,level,keep)
threads=[]
def sew(lines,step=3.6*MM,ln=2.5*MM,r=.40*MM,sink=.12*MM,minlen=.012):
    from mathutils.kdtree import KDTree
    for l in lines:
        pts,L=K.resample(l,step)
        if L<minlen: continue
        for a,b in zip(pts[:-1],pts[1:]):
            c=(a+b)/2; d=b-a; m=np.linalg.norm(d)
            if m<step*.5: continue
            threads.append((c,d/m,ln/2,r,sink))
z=x[:,2]; pw=pm>.6
sew(runs(R['stitchP'],0.,(R['front']>.5)&(np.abs(R['stitchP'])<.004)))
wrist=pw&(z>-.03)
for zz in (-.0140,.0040): sew(runs(z,zz,wrist&(R['lap']<.05)),r=.36*MM)
for zz in (G.CUFF-.0052,G.CUFF-.0023): sew(runs(z,zz,wrist),r=.36*MM)
hh=np.where(fid==0,h,1.); sew(runs(hh,2.0*MM,(fid==0)&(ss>.002)&(ss<G.CUM['thumb'][3]-.004)&(mm['thumb']>.6)))
for k,f in enumerate(G.FN):
    if f=='thumb': continue
    hh=np.where(fid==k,h,1.); keep=(fid==k)&(ss>.006)&(ss<G.CUM[f][3]-.004)&(mm[f]>.6)
    sew(runs(hh,5.9*MM,keep),r=.33*MM,step=3.3*MM,ln=2.3*MM)
def seg2(a,b,off):
    a=np.array(a); b=np.array(b); d=(b-a)/np.linalg.norm(b-a); nn=np.array([-d[1],d[0]]); v=x[:,[0,2]]-a; u=v@d; return np.where((u>.002)&(u<np.linalg.norm(b-a)-.002),v@nn-off,1.)
for a,b in (((.0225,-.098),(.013,-.040)),((.0005,-.099),(.001,-.036)),((-.0200,-.095),(-.011,-.040))):
    fl=seg2(a,b,1.9*MM); sew(runs(fl,0.,(R['back']>.5)&(np.abs(fl)<.004)),r=.33*MM,step=3.3*MM,ln=2.3*MM)
say('stitches',len(threads))
from mathutils.bvhtree import BVHTree
hm_co=top; K.set_co(hm,top); hm.calc_loop_triangles(); tri=np.empty(len(hm.loop_triangles)*3,np.int32); hm.loop_triangles.foreach_get('vertices',tri)
bvh=BVHTree.FromPolygons(top.tolist(),tri.reshape(-1,3).tolist())
bm=bmesh.new()
for c,d,hl,r,sink in threads:
    hit,nn,_,_=bvh.find_nearest(Vector(c)); 
    if hit is None: continue
    up=np.array(nn); d=d-up*(d@up); d/=np.linalg.norm(d); s_=np.cross(up,d); c=np.array(hit)+up*(r*.35)
    ring=[]
    for k,(u,rr) in enumerate(((-1,.45),(-.75,1),(0,1.12),(.75,1),(1,.45))):
        ring.append([bm.verts.new(c+d*u*hl+(math.cos(a)*s_+math.sin(a)*up)*r*rr-up*abs(u)**3*r*.9) for a in np.linspace(0,2*math.pi,7)[:-1]])
    for a,b in zip(ring[:-1],ring[1:]):
        for i in range(6): bm.faces.new((a[i],a[(i+1)%6],b[(i+1)%6],b[i]))
    bm.faces.new(ring[0][::-1]); bm.faces.new(ring[-1])
sm_=bpy.data.meshes.new('thread'); bm.to_mesh(sm_); bm.free(); st=bpy.data.objects.new('thread',sm_); sc.collection.objects.link(st)
for p in sm_.polygons: p.use_smooth=True
# ── shader masks ──
nz=K.fbm(x*55,4,201); nz2=K.fbm(x*160,3,211); nz3=K.fbm(x*22,3,221)
knuck=np.zeros(n)
for k,f in enumerate(G.FN):
    sel=fid==k; c=G.CUM[f]; knuck[sel]=np.maximum.reduce([K.gauss(ss[sel]-c[1],.010),K.gauss(ss[sel]-c[2],.008)*.8])*(.5+.5*np.cos(th[sel])); knuck[sel]=np.maximum(knuck[sel],K.sstep(c[3]-.012,c[3],ss[sel])*.9)
for f in ('index','middle','ring','pinky'):
    J=np.array(rig.FING[f]['j'][0]); knuck=np.maximum(knuck,R['back']*K.gauss(np.linalg.norm((x-J)[:,[0,2]],axis=1),.012))
wear=np.clip(K.sstep(.25,1.3,conv+conv2*.55+nz*.9+nz2*.55+knuck*.55-.12),0,1)*(1-R['band']*.7)
cav=np.clip(K.sstep(.15,1.2,-(conv*.8+conv2*.5)+nz*.25),0,1)
seamd=np.clip(R['seam'],0,1); dirt=np.clip(K.sstep(-.1,.55,nz3+nz*.4)*.55+cav*.5,0,1); shine=np.clip(R['pal']*K.sstep(-.05,.5,nz3+.25),0,1)
for k,v in dict(wear=wear,cav=cav,dirt=dirt,band=np.clip(R['band'],0,1),lap=np.clip(R['lap'],0,1),patch=R['patch'],shine=shine,seamd=seamd).items(): K.attr(hm,k,v)
G.cut(hi,G.CUFF); say('masks')
# ── materials ──
def lum_range():
    im=P._img(P.ambientcg('Leather014','1K')['diff'],False); a=np.empty(im.size[0]*im.size[1]*im.channels,np.float32); im.pixels.foreach_get(a); a=a.reshape(-1,im.channels)[::37,:3]; y=a@np.array([.2126,.7152,.0722]); y=np.where(y<=.04045,y/12.92,((y+.055)/1.055)**2.4); return float(np.percentile(y,3)),float(np.percentile(y,97))
LMIN,LMAX=lum_range(); say('leather luminance',round(LMIN,3),round(LMAX,3))
def leather():
    A=P.ambientcg('Leather014','1K'); F=P.ambientcg('Fabric030','1K')
    m=bpy.data.materials.new('leather'); m.use_nodes=True; nt=m.node_tree; b=nt.nodes['Principled BSDF']; L=nt.links.new
    def at(n_): a=nt.nodes.new('ShaderNodeAttribute'); a.attribute_name=n_; return a.outputs['Fac']
    tc=nt.nodes.new('ShaderNodeTexCoord')
    def tex(path,sc_,nc):
        mp=nt.nodes.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value=(sc_,)*3; L(tc.outputs['Object'],mp.inputs['Vector']); t=nt.nodes.new('ShaderNodeTexImage'); t.image=P._img(path,nc); t.projection='BOX'; t.projection_blend=.3; L(mp.outputs[0],t.inputs['Vector']); return t.outputs['Color']
    def mix(fac,a,c,blend='MIX'):
        x_=nt.nodes.new('ShaderNodeMix'); x_.data_type='RGBA'; x_.blend_type=blend
        for sock,v in ((x_.inputs['Factor'],fac),(x_.inputs[6],a),(x_.inputs[7],c)):
            if isinstance(v,(int,float)): sock.default_value=v
            elif isinstance(v,tuple): sock.default_value=(*v,1)
            else: L(v,sock)
        return x_.outputs[2]
    def mth(op,a,c,clamp=True):
        x_=nt.nodes.new('ShaderNodeMath'); x_.operation=op; x_.use_clamp=clamp
        for i,v in enumerate((a,c)):
            if isinstance(v,(int,float)): x_.inputs[i].default_value=v
            else: L(v,x_.inputs[i])
        return x_.outputs[0]
    bw=nt.nodes.new('ShaderNodeRGBToBW'); L(tex(A['diff'],7.,False),bw.inputs[0]); rg=nt.nodes.new('ShaderNodeMapRange'); L(bw.outputs[0],rg.inputs['Value']); rg.inputs['From Min'].default_value=LMIN; rg.inputs['From Max'].default_value=LMAX
    col=mix(rg.outputs['Result'],(.026,.0195,.0155),(.094,.0715,.0560))
    col=mix(at('patch'),col,mix(.8,col,(.60,.55,.52),'MULTIPLY'))
    col=mix(mth('MULTIPLY',at('wear'),.46),col,(.168,.136,.110))
    col=mix(mth('MULTIPLY',at('cav'),.80),col,(.016,.011,.008))
    col=mix(mth('MULTIPLY',at('dirt'),.20),col,(.135,.117,.096))
    web=mix(.88,tex(F['diff'],15.,False),(.105,.098,.088),'MULTIPLY'); web=mix(mth('MULTIPLY',at('wear'),.25),web,(.16,.15,.13)); web=mix(mth('MULTIPLY',at('dirt'),.35),web,(.13,.11,.09))
    lp=mix(mth('MULTIPLY',at('dirt'),.35),(.030,.029,.028),(.12,.10,.085))
    col=mix(at('band'),col,mix(at('lap'),web,lp)); L(col,b.inputs['Base Color'])
    r=mth('ADD',mth('MULTIPLY',tex(A['rough'],7.,True),.62),.20); r=mth('ADD',r,mth('MULTIPLY',at('wear'),.12)); r=mth('ADD',r,mth('MULTIPLY',at('cav'),.15)); r=mth('SUBTRACT',r,mth('MULTIPLY',at('shine'),.12)); r=mth('ADD',r,mth('MULTIPLY',at('band'),.22)); L(r,b.inputs['Roughness'])
    nm=nt.nodes.new('ShaderNodeNormalMap'); nm.inputs['Strength'].default_value=1.0; n1=tex(A['nor_gl'],11.,True); n2=tex(F['nor_gl'],15.,True); L(mix(at('band'),n1,n2),nm.inputs['Color']); L(nm.outputs[0],b.inputs['Normal']); return m
def thread():
    m=bpy.data.materials.new('threadm'); m.use_nodes=True; b=m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value=(.235,.190,.135,1); b.inputs['Roughness'].default_value=.8; return m
hm.materials.clear(); hm.materials.append(leather()); sm_.materials.append(thread())
for p in hm.polygons: p.use_smooth=True
P.join([hi,st],'hi'); hi=bpy.data.objects['hi']; say('high ready',len(hi.data.polygons))
# ── game mesh ──
x,N,mm,pm,fid,ss,th,h,rad=fields(lowme); Rl=G.relief(x,N,fid,ss,th,h,rad,mm,pm); el=K.edges(lowme); Hl=K.smooth(Rl['fold'],el,len(x),2,.5)*.9+(Rl['H']-Rl['fold'])*0+K.smooth(np.where(Rl['band']>.3,2.0*MM,0)+Rl['lap']*1.4*MM,el,len(x),1,.5)
K.set_co(lowme,x+N*Hl[:,None]); G.cut(o,G.CUFF); gg=K.get_attr(lowme,'g').astype(float); tm=K.get_attr(lowme,'m_thumb').astype(float)
G.unwrap(o,gg,tm); say('uv',len(lowme.vertices),'verts',len(lowme.polygons),'faces')
W2=np.stack([K.get_attr(lowme,'w_'+b).astype(float) for b in rig.NAMES],1); W2/=W2.sum(1,keepdims=True)
for a in [a.name for a in lowme.attributes if a.name[:2] in ('m_','w_') or a.name in ('palm','g')]: lowme.attributes.remove(lowme.attributes[a])
np.savez_compressed(OUT+'/glove_low.npz',W=W2,p=K.co(lowme)); 
# ── bake ──
bk=sc.render.bake; bk.use_selected_to_active=True; bk.cage_extrusion=.0035; bk.max_ray_distance=.008; bk.margin=10; bk.use_clear=True; bk.target='IMAGE_TEXTURES'
lm=bpy.data.materials.new('low'); lm.use_nodes=True; lowme.materials.clear(); lowme.materials.append(lm); node=lm.node_tree.nodes.new('ShaderNodeTexImage'); lm.node_tree.nodes.active=node
def bake(name,kind,nc,samples=1):
    im=P._new_image(name,RES,nc); node.image=im; sc.cycles.samples=samples
    for ob in bpy.context.selected_objects: ob.select_set(False)
    hi.select_set(True); o.select_set(True); bpy.context.view_layer.objects.active=o; bpy.ops.object.bake(type=kind,use_selected_to_active=True); say('baked',name); return im
def channel(name,ch,nc):
    saved=[]
    for sl in hi.material_slots:
        nt=sl.material.node_tree; b=P._principled(sl.material); ou=P._output(sl.material); em=nt.nodes.new('ShaderNodeEmission'); s_=b.inputs[ch]
        if s_.is_linked: nt.links.new(s_.links[0].from_socket,em.inputs['Color'])
        else: v=s_.default_value; em.inputs['Color'].default_value=(*v[:3],1) if hasattr(v,'__len__') else (v,v,v,1)
        old=ou.inputs['Surface'].links[0].from_socket; nt.links.new(em.outputs[0],ou.inputs['Surface']); saved.append((nt,ou,old,em))
    im=bake(name,'EMIT',nc)
    for nt,ou,old,em in saved: nt.nodes.remove(em); nt.links.new(old,ou.inputs['Surface'])
    return im
bc=channel('BC','Base Color',False); ro=channel('RO','Roughness',True)
bk.normal_space='TANGENT'; bk.normal_r='POS_X'; bk.normal_g='NEG_Y'; bk.normal_b='POS_Z'; nr=bake('N','NORMAL',True); ao=bake('AO','AO',True,int(os.environ.get('AO','32')))
orm=P._new_image('ORM',RES,True); r_,a_=P._px(ro),P._px(ao); px=np.ones_like(r_); px[0::4]=a_[0::4]; px[1::4]=r_[0::4]; px[2::4]=0; orm.pixels.foreach_set(px)
for im,s_ in ((bc,'BC'),(nr,'N'),(orm,'ORM')): P._save_png(im,f'{OUT}/T_FPH_Glove_{s_}.png')
bpy.data.objects.remove(hi); bpy.ops.wm.save_as_mainfile(filepath=OUT+'/glove_low.blend'); say('done')
