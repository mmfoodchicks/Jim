"""Joint table, skin weights and posing for the right hand. The left is a mirror."""
import bpy, math, numpy as np
from mathutils import Vector, Matrix, Quaternion
import fpkit as K
FING={ # joints then tip; face sets for proximal, middle, distal
 'thumb': dict(j=[(.030,.012,-.025),(.0629,.0187,-.0683),(.0754,.0234,-.0909),(.0905,.0260,-.1115)],fs=(23,22,21)),
 'index': dict(j=[(.0330,-.0042,-.0995),(.0450,-.0008,-.1416),(.0511,.0071,-.1671),(.0545,.0135,-.1893)],fs=(19,16,3)),
 'middle':dict(j=[(.0104,-.0051,-.1025),(.0141,-.0015,-.1492),(.0173,.0078,-.1800),(.0185,.0155,-.2047)],fs=(18,15,4)),
 'ring':  dict(j=[(-.0105,-.0013,-.1016),(-.0136,.0024,-.1463),(-.0129,.0132,-.1701),(-.0125,.0215,-.1938)],fs=(17,14,5)),
 'pinky': dict(j=[(-.0312,.0066,-.0941),(-.0438,.0109,-.1287),(-.0484,.0159,-.1458),(-.0525,.0195,-.1657)],fs=(13,12,11)),
}
WRIST=np.array([.004,.002,0.0]); ELBOW=np.array([.004,.002,.250])
def unit(v): v=np.asarray(v,float); return v/np.linalg.norm(v,axis=-1,keepdims=True)
# per-finger bending axis: right-hand rule flexes toward the palm (+Y)
def finger_axes(f):
    J=np.array(FING[f]['j']); ax=unit(J[2]-J[0])
    ref=np.array([0,-1,0.]) if f!='thumb' else unit(np.array([-.42,-.86,-.28]))
    dors=unit(ref-ax*(ref@ax)); lat=unit(np.cross(dors,ax)); return ax,dors,lat
BONES=[('hand',None,WRIST,np.array([.006,0,-.09]))]
for f in FING:
    J=np.array(FING[f]['j'])
    for i in range(3): BONES.append((f'{f}_0{i+1}','hand' if i==0 else f'{f}_0{i}',J[i],J[i+1]))
NAMES=[b[0] for b in BONES]
def labels(me,p):
    lab=K.vert_labels(me,'.sculpt_face_set'); n=len(p)
    tips=np.array([FING[f]['j'][3] for f in FING]); near=np.argmin(((p[:,None]-tips[None])**2).sum(2),1); cap=lab.get(10,np.zeros(n)); mem={}
    for k,f in enumerate(FING): mem[f]=np.clip(sum(lab[x] for x in FING[f]['fs'])+cap*(near==k),0,1)
    return mem,np.clip(1-sum(mem.values()),0,1)
def finger_param(f,x):
    J=np.array(FING[f]['j']); seg=np.diff(J,axis=0); L=np.linalg.norm(seg,axis=1); cum=np.concatenate([[0],np.cumsum(L)])
    best=np.full(len(x),1e9); s=np.zeros(len(x)); c=np.zeros((len(x),3)); t=np.zeros((len(x),3))
    for i in range(3):
        d=unit(seg[i]); u=(x-J[i])@d; uu=np.clip(u,-.05 if i==0 else 0,L[i]+(.02 if i==2 else 0)); cc=J[i]+uu[:,None]*d
        dist=np.linalg.norm(x-cc,axis=1); b=dist<best; best[b]=dist[b]; s[b]=cum[i]+uu[b]; c[b]=cc[b]; t[b]=d
    _,dors,_=finger_axes(f); r=x-c; r=r-(r*t).sum(1,keepdims=True)*t; dd=unit(dors-(t@dors)[:,None]*t); ll=np.cross(t,dd)
    return dict(s=s,rad=best,c=c,t=t,dors=dd,th=np.arctan2((r*ll).sum(1),(r*dd).sum(1)),h=((x-c)*dd).sum(1),cum=cum)
def weights(me,p,e):
    mem,palm=labels(me,p); n=len(p); W={b:np.zeros(n) for b in NAMES}
    four=['index','middle','ring','pinky']; par={f:finger_param(f,p) for f in FING}
    g={f:np.exp(-(par[f]['rad']/.0105)**2)+1e-9 for f in four}; tot=sum(g.values())
    for f in four:
        q=par[f]; own=mem[f]+palm*g[f]/tot; cum=q['cum']; s=q['s']
        a=K.sstep(-.010,.013,s); b=K.sstep(cum[1]-.0065,cum[1]+.0065,s); c=K.sstep(cum[2]-.0055,cum[2]+.0055,s)
        W[f+'_01']+=own*a*(1-b); W[f+'_02']+=own*b*(1-c); W[f+'_03']+=own*c
    q=par['thumb']; cum=q['cum']; s=q['s']; near=np.exp(-(np.maximum(q['rad']-.012,0)/.011)**2)
    own=mem['thumb']+palm*near*K.sstep(-.004,.034,s); a=np.ones(n); b=K.sstep(cum[1]-.009,cum[1]+.009,s); c=K.sstep(cum[2]-.0065,cum[2]+.0065,s)
    T=np.clip(own,0,1); rest=1-T
    for k in W: W[k]*=rest
    W['thumb_01']+=T*(1-b); W['thumb_02']+=T*b*(1-c); W['thumb_03']+=T*b*c
    M=np.stack([W[b] for b in NAMES],1); M[:,0]=np.clip(1-M[:,1:].sum(1),0,1)
    M=K.smooth(M,e,n,10,.5); M[M<.004]=0; return M/M.sum(1,keepdims=True),mem,palm,par
def rot(axis,deg):
    q=Quaternion(Vector(axis),math.radians(deg)); return np.array(q.to_matrix())
def pose_mats(pose):
    """pose[bone]=(flex, spread, twist) in degrees; 'hand' may also be a 3x3. Returns bone -> 4x4 rest-to-posed."""
    out={}
    for name,par,head,tail in BONES:
        base=out[par] if par else np.eye(4); v=pose.get(name,(0,0,0)); R=np.eye(3)
        if name=='hand': R=np.array(v) if np.ndim(v)==2 else rot((1,0,0),v[0])@rot((0,1,0),v[1])@rot((0,0,1),v[2])
        else:
            f=name[:-3]; ax,dors,lat=finger_axes(f); i=int(name[-1])-1; J=np.array(FING[f]['j']); t=unit(J[i+1]-J[i])
            la=unit(np.cross(unit(dors-t*(dors@t)),t)); R=rot(la,v[0])@rot(dors,v[1])@rot(t,v[2])
        M=np.eye(4); M[:3,:3]=R; M[:3,3]=head-R@head; out[name]=base@M
    return out
def skin(p,W,mats):
    out=np.zeros_like(p)
    for i,b in enumerate(NAMES):
        w=W[:,i]
        if w.max()<=0: continue
        out+=w[:,None]*(p@mats[b][:3,:3].T+mats[b][:3,3])
    return out
def flex(thumb=(0,0,0),index=(0,0,0),middle=(0,0,0),ring=(0,0,0),pinky=(0,0,0),spread=None,**kw):
    d={}
    for f,v in dict(thumb=thumb,index=index,middle=middle,ring=ring,pinky=pinky).items():
        for i in range(3): d[f'{f}_0{i+1}']=(v[i],0,0)
    for f,v in (spread or {}).items(): a=d[f'{f}_01']; d[f'{f}_01']=(a[0],v,0)
    d.update(kw); return d
