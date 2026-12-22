"""Vectorised helpers for the first-person hands: noise, mesh arrays, finger fields, contour lines."""
import bpy, math, numpy as np
from mathutils import Vector, Matrix

# ── noise ────────────────────────────────────────────────────────────
_G=np.array([[1,1,0],[-1,1,0],[1,-1,0],[-1,-1,0],[1,0,1],[-1,0,1],[1,0,-1],[-1,0,-1],[0,1,1],[0,-1,1],[0,1,-1],[0,-1,-1],[1,1,0],[-1,1,0],[0,-1,1],[0,-1,-1]],float)
_P={}
def _perm(seed):
    if seed not in _P:
        r=np.random.RandomState(seed); p=r.permutation(256); _P[seed]=np.concatenate([p,p,p])
    return _P[seed]
def perlin(p,seed=0):
    p=np.asarray(p,float); P=_perm(seed); i=np.floor(p).astype(int); f=p-i; i&=255
    u=f*f*f*(f*(f*6-15)+10); out=0
    for dx in (0,1):
        wx=u[:,0] if dx else 1-u[:,0]; a=P[i[:,0]+dx]
        for dy in (0,1):
            wy=u[:,1] if dy else 1-u[:,1]; b=P[a+i[:,1]+dy]
            for dz in (0,1):
                wz=u[:,2] if dz else 1-u[:,2]; g=_G[P[b+i[:,2]+dz]&15]
                d=f-np.array([dx,dy,dz]); out=out+wx*wy*wz*(g*d).sum(1)
    return out
def fbm(p,oct=4,seed=0,gain=.5,lac=2.03):
    a,s,o=1.0,0.0,0
    n=0
    for k in range(oct): o=o+a*perlin(p*(lac**k),seed+k); n+=a; a*=gain
    return o/n
def ridged(p,oct=4,seed=0,gain=.5,lac=2.1):
    a,o,n=1.0,0,0
    for k in range(oct):
        v=1-np.abs(perlin(p*(lac**k),seed+k))*1.9; o=o+a*v*np.abs(v); n+=a; a*=gain
    return o/n
def sstep(a,b,x):
    t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
def gauss(x,w): return np.exp(-(x/w)**2)

# ── mesh arrays ──────────────────────────────────────────────────────
def co(me):
    a=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('co',a); return a.reshape(-1,3).astype(float)
def set_co(me,a): me.vertices.foreach_set('co',np.asarray(a,np.float32).ravel()); me.update()
def nor(me):
    a=np.empty(len(me.vertices)*3,np.float32); me.vertices.foreach_get('normal',a); return a.reshape(-1,3).astype(float)
def edges(me):
    a=np.empty(len(me.edges)*2,np.int32); me.edges.foreach_get('vertices',a); return a.reshape(-1,2)
def smooth(p,e,n,it,lam=.5,mask=None):
    cnt=np.zeros(n); np.add.at(cnt,e[:,0],1); np.add.at(cnt,e[:,1],1); cnt=np.maximum(cnt,1)
    q=p.copy()
    for _ in range(it):
        s=np.zeros_like(q)
        for k in range(q.shape[1]) if q.ndim>1 else [None]:
            if k is None:
                s=np.bincount(e[:,0],q[e[:,1]],n)+np.bincount(e[:,1],q[e[:,0]],n)
            else:
                s[:,k]=np.bincount(e[:,0],q[e[:,1],k],n)+np.bincount(e[:,1],q[e[:,0],k],n)
        d=(s/(cnt[:,None] if q.ndim>1 else cnt)-q)*lam
        q=q+(d if mask is None else d*(mask[:,None] if q.ndim>1 else mask))
    return q
def attr(me,name,v,typ='FLOAT',dom='POINT'):
    a=me.attributes.get(name) or me.attributes.new(name,typ,dom)
    a.data.foreach_set('value',np.asarray(v,np.float32 if typ=='FLOAT' else np.int32)); return a
def get_attr(me,name,typ=float):
    a=me.attributes[name]; v=np.empty(len(a.data),np.float32 if typ is float else np.int32); a.data.foreach_get('value',v); return v
def vert_labels(me,name):
    """Face int attribute -> per-vertex set membership {label: float weight}."""
    fs=get_attr(me,name,int); lt=np.empty(len(me.polygons),np.int32); me.polygons.foreach_get('loop_total',lt)
    lv=np.empty(len(me.loops),np.int32); me.loops.foreach_get('vertex_index',lv)
    lf=np.repeat(np.arange(len(lt)),lt); n=len(me.vertices); tot=np.bincount(lv,minlength=n).astype(float); out={}
    for f in np.unique(fs): out[int(f)]=np.bincount(lv,(fs[lf]==f).astype(float),n)/np.maximum(tot,1)
    return out

# ── contour lines of a vertex field on a quad/tri mesh ───────────────
def contours(me,p,f,level,keep=None):
    lt=np.empty(len(me.polygons),np.int32); me.polygons.foreach_get('loop_total',lt)
    ls=np.empty(len(me.polygons),np.int32); me.polygons.foreach_get('loop_start',ls)
    lv=np.empty(len(me.loops),np.int32); me.loops.foreach_get('vertex_index',lv)
    g=f-level; seg={}; pts={}
    ok=np.ones(len(p),bool) if keep is None else keep
    s=g>0
    cand=[]
    for fi in range(len(lt)):
        v=lv[ls[fi]:ls[fi]+lt[fi]]
        sv=s[v]
        if sv.all() or not sv.any() or not ok[v].all(): continue
        cr=[]
        for k in range(len(v)):
            a,b=int(v[k]),int(v[(k+1)%len(v)])
            if s[a]!=s[b]:
                key=(a,b) if a<b else (b,a)
                if key not in pts:
                    t=g[key[0]]/(g[key[0]]-g[key[1]]); pts[key]=p[key[0]]*(1-t)+p[key[1]]*t
                cr.append(key)
        for k in range(0,len(cr)-1,2):
            seg.setdefault(cr[k],[]).append(cr[k+1]); seg.setdefault(cr[k+1],[]).append(cr[k])
    lines=[]; seen=set()
    starts=[k for k in seg if len(seg[k])==1]+list(seg)
    for st in starts:
        if st in seen: continue
        line=[st]; seen.add(st); cur=st
        while True:
            nx=[k for k in seg[cur] if k not in seen]
            if not nx: break
            cur=nx[0]; seen.add(cur); line.append(cur)
        closed=len(line)>2 and line[0] in seg[line[-1]]
        a=np.array([pts[k] for k in line])
        if closed: a=np.vstack([a,a[:1]])
        if len(a)>3: lines.append(a)
    return lines
def resample(line,step):
    d=np.linalg.norm(np.diff(line,axis=0),axis=1); s=np.concatenate([[0],np.cumsum(d)]); n=max(int(s[-1]/step),1)
    t=np.linspace(0,s[-1],n+1); return np.stack([np.interp(t,s,line[:,k]) for k in range(3)],1),s[-1]
