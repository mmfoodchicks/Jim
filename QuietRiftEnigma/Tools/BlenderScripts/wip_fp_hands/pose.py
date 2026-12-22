"""Grips: place the hand, close each finger until its leather touches the item. Item space: metres, X forward, Y left, Z up, origin = the item's Grip."""
import numpy as np, math, sys, os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import rig
def unit(v): v=np.asarray(v,float); return v/np.linalg.norm(v)
def frame(up,fwd):
    """columns = item axes of the hand's X (thumb side), Y (out of the palm), Z (towards the elbow)"""
    z=-unit(fwd); x=np.asarray(up,float); x=unit(x-z*(x@z)); y=np.cross(z,x); return np.stack([x,y,z],1)
def rot(axis,deg): return rig.rot(axis,deg)
# signed distance shapes
def box(c,R,half,r):
    c=np.asarray(c,float); R=np.asarray(R,float); half=np.asarray(half,float)
    def f(p):
        q=np.abs((p-c)@R)-(half-r); return np.linalg.norm(np.maximum(q,0),axis=1)+np.minimum(q.max(1),0)-r
    return f
def capsule(a,b,r,sy=1.):
    a=np.asarray(a,float); b=np.asarray(b,float)
    def f(p):
        ab=b-a; t=np.clip(((p-a)@ab)/(ab@ab),0,1); d=p-(a+t[:,None]*ab); return np.linalg.norm(d,axis=1)-r
    return f
def ellcyl(c,axis,u,ru,rv,hl):
    """elliptic bar: axis along the length, u the direction of ru"""
    c=np.asarray(c,float); a=unit(axis); u=np.asarray(u,float); u=unit(u-a*(u@a)); v=np.cross(a,u)
    def f(p):
        d=p-c; x=d@u; y=d@v; z=np.abs(d@a)-hl; k=np.sqrt((x/ru)**2+(y/rv)**2)+1e-9; r=np.sqrt(x*x+y*y); s=r*(1-1/k); return np.maximum(s,z)
    return f
def union(*fs): return lambda p: np.min([f(p) for f in fs],axis=0)
def mirror(f): return lambda p: f(p*np.array([1,-1,1]))
def bend(q,e,z0=-.016,z1=.026,most=48):
    """turn the cuff at the wrist so it points along e (hand space, towards the elbow)"""
    e=unit(e); a=math.degrees(math.acos(np.clip(e[2],-1,1))); ax=np.cross([0,0,1.],e); n=np.linalg.norm(ax)
    if n<1e-6 or a<.5: return q
    ax=ax/n; a=min(a,most); t=np.clip((q[:,2]-z0)/(z1-z0),0,1); w=t*t*(3-2*t); out=q.copy(); K_=np.array([[0,-ax[2],ax[1]],[ax[2],0,-ax[0]],[-ax[1],ax[0],0]]); th=np.radians(a)*w
    c1=np.cross(ax,q); c2=np.cross(ax,c1); return q+np.sin(th)[:,None]*c1+(1-np.cos(th))[:,None]*c2
class Hand:
    def __init__(s,p,W):
        s.p=p; s.W=W; s.idx={}
        for f in rig.FING:
            for k in (1,2,3):
                w=W[:,rig.NAMES.index(f'{f}_0{k}')]; i=np.nonzero(w>.55)[0]; s.idx[f'{f}_0{k}']=i[::max(1,len(i)//160)]
    def posed(s,pose,H,idx=None):
        p=s.p if idx is None else s.p[idx]; W=s.W if idx is None else s.W[idx]
        q=rig.skin(p,W,rig.pose_mats(pose)); b=pose.get('bend')
        if b is not None: q=bend(q,b)
        return q@H[:3,:3].T+H[:3,3]
    def close(s,sdf,H,pose,fingers=('index','middle','ring','pinky'),rate=(2.,2.6,1.5),lim=(88,105,62),tol=-.0006,steps=80):
        pose=dict(pose)
        for f in fingers:
            fr=[False]*3
            for _ in range(steps):
                mv=False
                for k in range(3):
                    if fr[k]: continue
                    b=f'{f}_0{k+1}'; a=pose.get(b,(0,0,0)); t=(a[0]+rate[k],a[1],a[2])
                    if t[0]>lim[k]: fr[k]=True; continue
                    trial=dict(pose); trial[b]=t; bad=None
                    for j in range(k,3):
                        if sdf(s.posed(trial,H,s.idx[f'{f}_0{j+1}'])).min()<tol: bad=j; break
                    if bad is None: pose=trial; mv=True
                    else:
                        for m in range(0,bad+1): fr[m]=True     # everything up to the touching bone stops; the rest curls on
                if not mv: break
        return pose
    def thumb(s,sdf,H,pose,start,rate=(.8,1.6,2.2),lim=(45,60,70),tol=-.0006,steps=60):
        pose=dict(pose); pose.update(start); return s.close(sdf,H,pose,('thumb',),rate,lim,tol,steps)
def hand_at(R,palm_point,at):
    """H so that the hand-space point palm_point lands on the item-space point at"""
    H=np.eye(4); H[:3,:3]=R; H[:3,3]=np.asarray(at,float)-R@np.asarray(palm_point,float); return H
def _pad(f):
    J=np.array(rig.FING[f]['j']); ax,dors,lat=rig.finger_axes(f); t=rig.unit(J[3]-J[2]); d=rig.unit(dors-t*(dors@t)); return J[2]+(J[3]-J[2])*.62-d*.0085
def reach(H,M,pose,f,target,sdf=None,start=None,free=None,rest=None,w_rest=2e-7,it=6,aim=None):
    """bring the pad of finger f to a point in item space without passing through sdf; rest = the posture it is pulled towards"""
    pose=dict(pose); b=[f'{f}_0{k}' for k in (1,2,3)]; x0=np.array(start if start is not None else [pose[b[0]][0],pose[b[0]][1],pose[b[0]][2],pose[b[1]][0],pose[b[2]][0]],float)
    rest=x0.copy() if rest is None else np.array(rest,float); lo,hi=free or ((-15,-14,-10,0,0),(88,14,10,105,65)); lo=np.array(lo,float); hi=np.array(hi,float); tgt=np.asarray(target,float)
    pd=np.append(_pad(f),1); idx=np.concatenate([H.idx[k][::3] for k in b])
    def setp(x): q=dict(pose); q[b[0]]=(x[0],x[1],x[2]); q[b[1]]=(x[3],0,0); q[b[2]]=(x[4],0,0); return q
    def cost(x):
        q=setp(x); mt=rig.pose_mats(q); p=(M@(mt[b[2]]@pd))[:3]; c=((p-tgt)**2).sum()+w_rest*((x-rest)**2).sum()
        if aim is not None:
            J=np.array(rig.FING[f]['j']); v=(M@mt[b[2]])[:3,:3]@rig.unit(J[3]-J[2]); c+=6e-5*(1-v@unit(aim))
        if sdf is not None:
            d=sdf(H.posed(q,M,idx)); c+=4*(np.minimum(d+.0004,0)**2).max()+.02*np.mean(np.minimum(d+.0004,0)**2)*len(d)**.5
        return c
    x=np.clip(x0,lo,hi); best=cost(x); step=np.array([14,8,10,16,10.])
    for _ in range(it*6):
        any_=False
        for k in range(5):
            for sg in (1,-1):
                y=x.copy(); y[k]=np.clip(y[k]+sg*step[k],lo[k],hi[k]); c=cost(y)
                if c<best-1e-12: x,best,any_=y,c,True; break
        if not any_: step*=.55
        if step.max()<.3: break
    q=setp(x); mt=rig.pose_mats(q); p=(M@(mt[b[2]]@pd))[:3]
    return q,float(np.linalg.norm(p-tgt)*1000),x
