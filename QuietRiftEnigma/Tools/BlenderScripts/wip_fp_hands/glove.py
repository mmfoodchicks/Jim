"""Work glove built on the CC0 hand: base shape, UV pattern, fine relief, stitches."""
import bpy, bmesh, math, os, sys, numpy as np
from mathutils import Vector, Matrix
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import fpkit as K, rig
MM=1e-3; SRC=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','hbm_work','hands_src.blend')
CUFF=.058                      # glove ends here, up the forearm
def select(o):
    for x in bpy.context.selected_objects: x.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active=o
def apply(o,m): select(o); bpy.ops.object.modifier_apply(modifier=m.name)
def source(sub,name='glove'):
    before=set(bpy.data.objects)
    with bpy.data.libraries.load(SRC,link=False) as (a,b): b.objects=['Hand  - Realistic']
    o=[x for x in bpy.data.objects if x not in before][0]; bpy.context.scene.collection.objects.link(o); o.name=name; o.matrix_world=Matrix.Identity(4)
    m=o.modifiers['Multires']; m.levels=1; apply(o,m)
    if sub: s=o.modifiers.new('s','SUBSURF'); s.levels=sub; apply(o,s)
    for k in list(o.data.uv_layers): o.data.uv_layers.remove(k)
    return o
FN=list(rig.FING)
def coords(q,mem):
    """finger coordinates for every vertex: id, s along the finger, angle (0 = back), side offset, radius"""
    n=len(q); fid=np.full(n,-1); S=np.full(n,-1.); TH=np.zeros(n); H=np.zeros(n); RAD=np.full(n,.01); L=np.zeros(n)
    for k,f in enumerate(FN):
        sel=mem[f]>.01; r=rig.finger_param(f,q[sel]); fid[sel]=k; S[sel]=r['s']; TH[sel]=r['th']; H[sel]=r['h']; RAD[sel]=r['rad']; L[sel]=r['rad']*np.sin(r['th'])
    return fid,S,TH,H,RAD,L
CUM={f:np.concatenate([[0],np.cumsum(np.linalg.norm(np.diff(np.array(rig.FING[f]['j']),axis=0),axis=1))]) for f in FN}
def base():
    """13k-vertex glove body in the rest pose, with skin weights and the back/palm field."""
    o=source(1); me=o.data; p=K.co(me); e=K.edges(me); n=len(p)
    W,mem,palm,par=rig.weights(me,p,e)
    q=K.smooth(p,e,n,22,.5); q=q+(p-q)*.30; K.set_co(me,q); N=K.nor(me)
    fid,s,th,h,rad,lat=coords(q,mem)
    D=np.full(n,2.3*MM)
    for k,f in enumerate(FN):
        sel=fid==k; w=mem[f][sel]; c=CUM[f]; ss=s[sel]
        D[sel]+=w*(.9*MM*K.sstep(c[3]-.013,c[3]-.003,ss)+.5*MM*K.gauss(ss-c[1],.008)+.35*MM*K.gauss(ss-c[2],.007))
    D+=palm*K.sstep(.0,.045,q[:,2])*1.8*MM                        # the cuff stands off the wrist
    out=q+N*D[:,None]
    # back (+1) .. palm (-1)
    g=np.where(fid>=0,np.cos(th),-N[:,1]); g=K.smooth(g,e,n,6,.5)
    return o,out,W,mem,palm,g
def cut(o,z):
    """open the glove at the cuff"""
    bm=bmesh.new(); bm.from_mesh(o.data); bmesh.ops.bisect_plane(bm,geom=bm.verts[:]+bm.edges[:]+bm.faces[:],plane_co=(0,0,z),plane_no=(0,0,1),clear_outer=True); bm.to_mesh(o.data); bm.free(); o.data.update()
def unwrap(o,g,thumb):
    """cut the shell like a glove pattern: back, palm, thumb back, thumb front"""
    me=o.data; bm=bmesh.new(); bm.from_mesh(me); bm.verts.ensure_lookup_table()
    lab={f:(1 if np.mean([g[v.index] for v in f.verts])>0 else 0)+(2 if np.mean([thumb[v.index] for v in f.verts])>.5 else 0) for f in bm.faces}
    # drop specks: a face whose neighbours mostly disagree joins them
    for _ in range(6):
        for f in bm.faces:
            nb=[lab[x] for e in f.edges for x in e.link_faces if x is not f]
            if nb and nb.count(lab[f])<=1: lab[f]=max(set(nb),key=nb.count)
    for e in bm.edges: e.seam=len(e.link_faces)==2 and lab[e.link_faces[0]]!=lab[e.link_faces[1]]; e.smooth=True
    for f in bm.faces: f.smooth=True
    bm.to_mesh(me); bm.free(); me.uv_layers.new(name='UVMap'); select(o)
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.unwrap(method='MINIMUM_STRETCH',fill_holes=False,iterations=60,margin=.004)
    bpy.ops.uv.select_all(action='SELECT'); bpy.ops.uv.average_islands_scale(); bpy.ops.uv.pack_islands(rotate=True,scale=True,margin=.006,shape_method='CONCAVE')
    bpy.ops.object.mode_set(mode='OBJECT')
# ── fine relief, evaluated on the dense mesh ─────────────────────────
def relief(x,N,fid,s,th,h,rad,mem,palm):
    """height in metres above the base shell, plus masks for the shader"""
    n=len(x); fold=np.zeros(n); seam=np.zeros(n); palmar=np.where(fid>=0,.5-.5*np.cos(th),K.sstep(-.2,.4,N[:,1]))
    for k,f in enumerate(FN):
        sel=fid==k; c=CUM[f]; S_=s[sel]; T=th[sel]; pal=palmar[sel]; w=np.clip(mem[f][sel],0,1); r=np.maximum(rad[sel],.006)
        cir=np.stack([np.cos(T)*1.5+k*3,np.sin(T)*1.5,S_*52],1); wr=K.perlin(cir,11+k); wr2=K.perlin(cir*2.3,41+k)
        for sj,amp in ((c[1],1.),(c[2],.8)):
            u=S_-sj; uu=(u+wr*1.9*MM+wr2*.7*MM)/(1+.40*np.cos(T))
            lam=5.4*MM; roll=1-np.abs(np.cos(np.pi*(uu/lam+.5+.16*wr)))**.5; roll=.55-np.clip(1-roll,0,1)
            fold[sel]+=w*pal**1.2*amp*K.gauss(uu,8*MM)*roll*1.6*MM
            v=K.ridged(np.stack([uu/(2.6*MM)*.5+k*9,np.cos(T)*1.2,np.sin(T)*1.2],1),3,31+k*5)
            fold[sel]-=w*(1-pal)*amp*K.gauss(u,8.5*MM)*np.clip(v-.2,0,1)*.75*MM
            fold[sel]+=w*(1-pal)*amp*.45*MM*(K.gauss(u-9*MM,5*MM)+K.gauss(u+9*MM,5*MM)-.8*K.gauss(u,6*MM))
        fold[sel]+=w*(.42+.25*pal)*MM*K.fbm(np.stack([S_/(8*MM),np.cos(T)*1.1+k*5,np.sin(T)*1.1],1),4,51+k)
        # side-panel seams: two raised lines along each side of the finger
        ends=K.sstep(-.012,.004,S_)*(1-K.sstep(c[3]-.006,c[3]+.002,S_))
        off=np.abs(np.abs(h[sel])-(4.1*MM if f!='thumb' else 0))
        seam[sel]=np.maximum(seam[sel],w*ends*K.gauss(off,.75*MM))
    pw=palm; back=pw*K.sstep(.05,-.45,N[:,1]); front=pw*K.sstep(-.05,.45,N[:,1])
    wv=K.perlin(np.stack([x[:,0]*30,x[:,2]*30,x[:,1]*12],1),81); w3=K.perlin(x*70,83)
    fold+=back*.95*MM*K.fbm(np.stack([x[:,0]/.026,x[:,1]/.03,x[:,2]/.010],1),5,71)*K.sstep(-.118,-.055,x[:,2])
    for f in ('index','middle','ring','pinky'):
        J=np.array(rig.FING[f]['j'][0]); d=np.linalg.norm((x-J)[:,[0,2]],axis=1); fold+=back*1.0*MM*K.gauss(d,9*MM)
    c0=np.array([.045,-.045]); ra=np.linalg.norm(np.stack([x[:,0]-c0[0],(x[:,2]-c0[1])*.8],1),axis=1)
    keepc=1-K.sstep(-.034,-.020,x[:,2])
    for r0,a in ((.036,1.2),(.046,.8),(.058,.55)):
        u=ra-r0-wv*3*MM; fold+=keepc*front*a*MM*(-K.gauss(u,1.2*MM)+.42*K.gauss(np.abs(u)-3.4*MM,2.6*MM))
    for z0,a in ((-.078,.9),(-.089,.8)):
        u=x[:,2]-z0-wv*4*MM+x[:,0]*.12; fold+=front*a*MM*(-K.gauss(u,1.2*MM)+.4*K.gauss(np.abs(u)-3.2*MM,2.4*MM))
    fold+=front*.7*MM*K.fbm(x/np.array([.02,.02,.013]),4,91)
    ang=np.arctan2(x[:,1]-.002,x[:,0]-.004); wn=K.perlin(np.stack([np.cos(ang)*1.5,np.sin(ang)*1.5,x[:,2]*40],1),95)
    z=x[:,2]; zr=K.gauss(z+.030,.016)                                  # slack gathered below the strap
    u=(z+wn*5*MM)/(8*MM); roll=1-np.abs(np.cos(np.pi*u))**.55
    fold+=pw*zr*(roll-.45)*2.1*MM*(.55+.55*K.perlin(np.stack([np.cos(ang)*2.2,np.sin(ang)*2.2,z*20],1),97))
    J=np.array([.046,.008,-.072]); d=np.linalg.norm(x-J,axis=1); dr=np.array([.5,0,-.85]); dr/=np.linalg.norm(dr); tc=(x-J)@np.cross(dr,[0,1,0])
    u=(tc+wv*2.5*MM)/(6.2*MM); roll=1-np.abs(np.cos(np.pi*u))**.6; fold+=pw*K.gauss(d,.022)*(roll-.45)*1.7*MM
    # back of the hand: three raised tucks running up from between the knuckles
    def segd(a,b):
        a=np.array(a); b=np.array(b); t=np.clip(((x[:,[0,2]]-a)@(b-a))/((b-a)@(b-a)),0,1); return np.linalg.norm(x[:,[0,2]]-(a+t[:,None]*(b-a)),axis=1)
    for a,b in (((.0225,-.098),(.013,-.040)),((.0005,-.099),(.001,-.036)),((-.0200,-.095),(-.011,-.040))):
        seam=np.maximum(seam,back*K.gauss(segd(a,b)+wv*.4*MM,.85*MM))
    # palm patch: a second layer of leather, stitched round its edge
    ctr=np.array([.004,-.062]); e_=np.stack([(x[:,0]-ctr[0])/.034,(x[:,2]-ctr[1])/.034],1); rr=(np.abs(e_)**3.2).sum(1)**(1/3.2)
    pd=(1-rr)*.034; patch=front*K.sstep(-.5*MM,.5*MM,pd); fold+=patch*.95*MM; stitchP=np.where(front>.4,pd-2.6*MM,1.)
    # strap over the wrist: a band with a square end on the back
    sb=K.sstep(-.0165,-.0157,z)*(1-K.sstep(.0057,.0065,z)); band=pw*sb
    lap=pw*K.sstep(.0,.25,-N[:,1])*K.sstep(-.0145,-.0137,z)*(1-K.sstep(.0037,.0045,z))*K.sstep(-.026,-.0252,-x[:,0])*(x[:,0]<.0262)*(x[:,0]>-.020)
    fold=fold*(1-.85*band); strap=band*2.0*MM+lap*1.7*MM
    hem=pw*K.sstep(CUFF-.0075,CUFF-.0068,z)*.8*MM
    # leather gathers a little where it is sewn
    puck=.35*MM*np.clip(K.gauss(seam-1,.9),0,1)*0
    H=fold+strap+hem+seam*.55*MM+puck
    return dict(H=H,fold=fold,seam=seam,patch=patch,band=np.maximum(band,lap*1.4),hem=hem/(.8*MM),pal=palmar,stitchP=stitchP,back=back,front=front,lap=lap)
