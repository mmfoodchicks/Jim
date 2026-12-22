"""Canvas jacket sleeve for the first-person forearm: +Z runs from the wrist to the elbow, origin at the wrist. Metres."""
import sys,os,time; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE); sys.path.insert(0,'/home/user/Jim/QuietRiftEnigma/Tools/BlenderScripts')
import bpy,bmesh,math,numpy as np, fpkit as K, qr_pbr_pipeline as P
RES=int(os.environ.get('RES','1024')); OUT=os.environ.get('TEX',HERE+'/tex'); os.makedirs(OUT,exist_ok=True); MM=1e-3; t0=time.time()
def say(*a): print('[%5.1fs]'%(time.time()-t0),*a,flush=True)
P.reset_scene(); sc=bpy.context.scene; sc.render.engine='CYCLES'; sc.cycles.device='CPU'; sc.render.threads_mode='FIXED'; sc.render.threads=int(os.environ.get('THR','2'))
Z0,Z1=.030,.430; CUFF=.052                       # the opening, the hidden end, height of the sewn cuff band
def radius(z,a):
    t=(z-Z0)/(Z1-Z0); r=.0445+.0165*t**.8; return r[...,None]*np.stack([1.06+0*a,.95+0*a],-1)      # a forearm is wider than deep
def fold(z,a):
    """slack cloth: rings pushed up behind the cuff, long diagonal pulls further up"""
    c,s=np.cos(a),np.sin(a); q=np.stack([c*1.2,s*1.2,z*14],-1).reshape(-1,3); w=K.perlin(q,5).reshape(z.shape); w2=K.perlin(q*2.1,9).reshape(z.shape)
    beh=K.sstep(CUFF+.012,CUFF+.030,z-Z0); near=np.exp(-((z-Z0-CUFF-.030)/.055)**2); u=(z+w*.016+w2*.005)/.0215
    ring=1-np.abs(np.cos(np.pi*u))**.55; h=beh*(ring-.45)*(2.0+6.2*near)*MM*(.55+.8*np.clip(w2+.45,0,1))
    v=(z*.8+a*.020+w*.02)/.042; pull=1-np.abs(np.cos(np.pi*v))**.7; h+=beh*(pull-.4)*4.0*MM*(1-near*.6)*np.clip(.5+w*1.2,0,1)
    bag=np.exp(-((z-Z0-CUFF-.022)/.026)**2)*3.4*MM; return h+bag
def shell(nu,nv,fine):
    z=np.linspace(Z0,Z1,nv); a=np.linspace(0,2*np.pi,nu,endpoint=False); Zg,A=np.meshgrid(z,a,indexing='ij'); R=radius(Zg,A); h=fold(Zg,A); d=Zg-Z0
    cuff=1-K.sstep(CUFF-.0008,CUFF+.0008,d) if fine else 1-K.sstep(CUFF-.004,CUFF+.004,d); h=h*(1-cuff)+cuff*1.3*MM
    if fine:
        h+=cuff*.35*MM*K.fbm(np.stack([np.cos(A)*3,np.sin(A)*3,Zg*60],-1).reshape(-1,3),4,13).reshape(Zg.shape)
        for zz in (.0045,.0480): h-=cuff*.45*MM*K.gauss(d-zz,.9*MM)
        L=A*R[...,0]; seam=np.abs((A-4.2+np.pi)%(2*np.pi)-np.pi)*R[...,0]; h+=.9*MM*(1-K.sstep(.0052,.0060,seam))      # one felled seam up the underside
        tab=(1-K.sstep(.0165,.0173,np.abs(d-.026)))*(1-K.sstep(.030,.0308,np.abs((A-5.6+np.pi)%(2*np.pi)-np.pi)*R[...,0])); h+=tab*1.5*MM; h+=.25*MM*K.fbm(np.stack([np.cos(A)*9,np.sin(A)*9,Zg*170],-1).reshape(-1,3),3,17).reshape(Zg.shape)
    else: seam=tab=np.zeros_like(Zg)
    n=np.stack([np.cos(A),np.sin(A)],-1); xy=n*R+n*h[...,None]; pts=np.concatenate([xy,Zg[...,None]],-1); return pts,dict(cuff=cuff,tab=tab,seam=1-K.sstep(.0052,.0060,seam) if fine else tab,d=d,A=A,h=h)
def mesh(name,pts,inner):
    nv,nu,_=pts.shape; bm=bmesh.new(); V=[[bm.verts.new(p) for p in r] for r in pts]; uv=bm.loops.layers.uv.new('UVMap'); hem=2 if inner else 0
    if inner:      # turn the cloth in at the opening so the edge has thickness
        for k,(dz,dr) in enumerate(((.0004,.0022),(.014,.0046))): V.insert(0,[bm.verts.new((p[0]*(1-dr/np.hypot(p[0],p[1])),p[1]*(1-dr/np.hypot(p[0],p[1])),p[2]+dz)) for p in pts[0]])
    for j in range(len(V)-1):
        for i in range(nu):
            f=bm.faces.new((V[j][i],V[j][(i+1)%nu],V[j+1][(i+1)%nu],V[j+1][i])); f.smooth=True
            for l,(ii,jj) in zip(f.loops,((i,j),(i+1,j),(i+1,j+1),(i,j+1))): l[uv].uv=(.004+.992*ii/nu,.004+.992*jj/(len(V)-1))
    me=bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); o=bpy.data.objects.new(name,me); sc.collection.objects.link(o); return o
low,_=shell(48,54,False); lo=mesh('low',low,True); hp,mk=shell(900,1100,True); hi=mesh('hi',hp,False); hm=hi.data
flat=lambda a: a.reshape(-1)
x=K.co(hm); nz=K.fbm(x*40,4,31); nz2=K.fbm(x*150,3,33); h=flat(mk['h']); from_=K.edges(hm); sm=K.smooth(h,from_,len(x),30,.5); conv=(h-sm)/(.5*MM)
wear=np.clip(K.sstep(.2,1.4,conv+nz*.9+nz2*.6),0,1); dirt=np.clip(K.sstep(-.05,.6,nz+.45*K.sstep(.10,.0,flat(mk['d']))),0,1); cav=np.clip(K.sstep(.1,1.3,-conv),0,1)
for k,v in dict(wear=wear,dirt=dirt,cav=cav,cuffm=flat(mk['cuff']),tab=flat(mk['tab'])).items(): K.attr(hm,k,v)
# stitches round the cuff, the tab and along the seam
bm=bmesh.new(); r=.42*MM
def stitch(c,d,up,hl=1.35*MM):
    s_=np.cross(up,d); ring=[]
    for u,rr in ((-1,.45),(-.7,1),(0,1.1),(.7,1),(1,.45)): ring.append([bm.verts.new(c+d*u*hl+(math.cos(a)*s_+math.sin(a)*up)*r*rr+up*(r*.4-abs(u)**3*r)) for a in np.linspace(0,2*math.pi,7)[:-1]])
    for a,b in zip(ring[:-1],ring[1:]):
        for i in range(6): bm.faces.new((a[i],a[(i+1)%6],b[(i+1)%6],b[i]))
nv,nu,_=hp.shape; zs=np.linspace(Z0,Z1,nv); az=np.linspace(0,2*np.pi,nu,endpoint=False)
def at(d,a): j=int(np.clip(round((d)/(Z1-Z0)*(nv-1)),0,nv-1)); i=int(round((a%(2*np.pi))/(2*np.pi)*nu))%nu; return hp[j,i]
def line(pts):
    p=np.array(pts); L=np.concatenate([[0],np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]); s=np.arange(0,L[-1],4.0*MM); q=np.stack([np.interp(s,L,p[:,k]) for k in range(3)],1)
    for a,b in zip(q[:-1],q[1:]):
        c=(a+b)/2; d=(b-a)/np.linalg.norm(b-a); up=np.array([c[0],c[1],0]); up/=np.linalg.norm(up); up-=d*(up@d); up/=np.linalg.norm(up); stitch(c,d,up)
for d in (.0045,.0480): line([at(d,a) for a in np.linspace(0,2*np.pi,400)])
for off in (-.0036,.0036): line([at(d,4.2+off/.05) for d in np.linspace(CUFF+.004,Z1-Z0-.004,300)])
ta=.0275/.047; line([at(.026+.0145*sz,5.6+ta*sa) for sa,sz in [(-1+2*t,-1) for t in np.linspace(0,1,60)]+[(1,-1+2*t) for t in np.linspace(0,1,40)]+[(1-2*t,1) for t in np.linspace(0,1,60)]+[(-1,1-2*t) for t in np.linspace(0,1,40)]])
sm_=bpy.data.meshes.new('th'); bm.to_mesh(sm_); bm.free(); st=bpy.data.objects.new('th',sm_); sc.collection.objects.link(st)
def canvas():
    F=P.ambientcg('Fabric030','1K'); m=bpy.data.materials.new('canvas'); m.use_nodes=True; nt=m.node_tree; b=nt.nodes['Principled BSDF']; L=nt.links.new
    def att(n_): a=nt.nodes.new('ShaderNodeAttribute'); a.attribute_name=n_; return a.outputs['Fac']
    uvn=nt.nodes.new('ShaderNodeTexCoord')
    def tex(path,nc):
        mp=nt.nodes.new('ShaderNodeMapping'); mp.inputs['Scale'].default_value=(5,7,1); L(uvn.outputs['UV'],mp.inputs['Vector']); t=nt.nodes.new('ShaderNodeTexImage'); t.image=P._img(path,nc); L(mp.outputs[0],t.inputs['Vector']); return t.outputs['Color']
    def mix(f,a,c,bl='MIX'):
        x_=nt.nodes.new('ShaderNodeMix'); x_.data_type='RGBA'; x_.blend_type=bl
        for sock,v in ((x_.inputs['Factor'],f),(x_.inputs[6],a),(x_.inputs[7],c)):
            if isinstance(v,(int,float)): sock.default_value=v
            elif isinstance(v,tuple): sock.default_value=(*v,1)
            else: L(v,sock)
        return x_.outputs[2]
    def mul(a,k): x_=nt.nodes.new('ShaderNodeMath'); x_.operation='MULTIPLY'; L(a,x_.inputs[0]); x_.inputs[1].default_value=k; return x_.outputs[0]
    bw=nt.nodes.new('ShaderNodeRGBToBW'); L(tex(F['diff'],False),bw.inputs[0]); mr=nt.nodes.new('ShaderNodeMapRange'); L(bw.outputs[0],mr.inputs['Value']); mr.inputs['From Min'].default_value=LMIN; mr.inputs['From Max'].default_value=LMAX
    col=mix(mr.outputs['Result'],(.088,.088,.080),(.215,.213,.195)); col=mix(mul(att('wear'),.40),col,(.30,.295,.27)); col=mix(mul(att('cav'),.55),col,(.055,.053,.046)); col=mix(mul(att('dirt'),.42),col,(.112,.096,.074)); col=mix(mul(att('tab'),.85),col,(.040,.040,.038)); L(col,b.inputs['Base Color']); b.inputs['Roughness'].default_value=.86
    nm=nt.nodes.new('ShaderNodeNormalMap'); nm.inputs['Strength'].default_value=.9; L(tex(F['nor_gl'],True),nm.inputs['Color']); L(nm.outputs[0],b.inputs['Normal']); return m
im=P._img(P.ambientcg('Fabric030','1K')['diff'],False); a=np.empty(im.size[0]*im.size[1]*im.channels,np.float32); im.pixels.foreach_get(a); a=a.reshape(-1,im.channels)[::37,:3]; y=a@np.array([.2126,.7152,.0722]); y=np.where(y<=.04045,y/12.92,((y+.055)/1.055)**2.4); LMIN,LMAX=float(np.percentile(y,3)),float(np.percentile(y,97))
hm.materials.append(canvas()); tm=bpy.data.materials.new('thread'); tm.use_nodes=True; b=tm.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value=(.20,.18,.145,1); b.inputs['Roughness'].default_value=.85; sm_.materials.append(tm)
P.join([hi,st],'hi'); hi=bpy.data.objects['hi']; say('built',len(hi.data.polygons),'low',len(lo.data.polygons))
bk=sc.render.bake; bk.use_selected_to_active=True; bk.cage_extrusion=.004; bk.max_ray_distance=.010; bk.margin=8; bk.use_clear=True; bk.target='IMAGE_TEXTURES'
lm=bpy.data.materials.new('low'); lm.use_nodes=True; lo.data.materials.append(lm); node=lm.node_tree.nodes.new('ShaderNodeTexImage'); lm.node_tree.nodes.active=node
def bake(name,kind,nc,samples=1):
    i_=P._new_image(name,RES,nc); node.image=i_; sc.cycles.samples=samples
    for ob in bpy.context.selected_objects: ob.select_set(False)
    hi.select_set(True); lo.select_set(True); bpy.context.view_layer.objects.active=lo; bpy.ops.object.bake(type=kind,use_selected_to_active=True); say('baked',name); return i_
def emit(name,ch,nc):
    sv=[]
    for sl in hi.material_slots:
        nt=sl.material.node_tree; b=P._principled(sl.material); ou=P._output(sl.material); em=nt.nodes.new('ShaderNodeEmission'); s_=b.inputs[ch]
        if s_.is_linked: nt.links.new(s_.links[0].from_socket,em.inputs['Color'])
        else: v=s_.default_value; em.inputs['Color'].default_value=(*v[:3],1) if hasattr(v,'__len__') else (v,v,v,1)
        old=ou.inputs['Surface'].links[0].from_socket; nt.links.new(em.outputs[0],ou.inputs['Surface']); sv.append((nt,ou,old,em))
    i_=bake(name,'EMIT',nc)
    for nt,ou,old,em in sv: nt.nodes.remove(em); nt.links.new(old,ou.inputs['Surface'])
    return i_
bc=emit('BC','Base Color',False); ro=emit('RO','Roughness',True); bk.normal_space='TANGENT'; bk.normal_r='POS_X'; bk.normal_g='NEG_Y'; bk.normal_b='POS_Z'; nr=bake('N','NORMAL',True); ao=bake('AO','AO',True,int(os.environ.get('AO','32')))
orm=P._new_image('ORM',RES,True); r_,a_=P._px(ro),P._px(ao); px=np.ones_like(r_); px[0::4]=a_[0::4]; px[1::4]=r_[0::4]; px[2::4]=0; orm.pixels.foreach_set(px)
for i_,s_ in ((bc,'BC'),(nr,'N'),(orm,'ORM')): P._save_png(i_,f'{OUT}/T_FPH_Sleeve_{s_}.png')
bpy.data.objects.remove(hi); bpy.ops.wm.save_as_mainfile(filepath=OUT+'/sleeve_low.blend'); say('done')
