"""Every hold: item, where it sits in front of the eye, and both hands on it.
Camera space is Unreal's: X forward, Y right, Z up, cm. Item space is Blender's: metres, Y left."""
import numpy as np, math
from pose import *
import grips as GR, rig
SH={'R':np.array([-9.,18,-25]),'L':np.array([-9.,-18,-25])}; UP,FO=30.,27.; MAXB=36.
def elbow(w,side):
    """two-bone arm, elbow down and out; w and the result in camera space"""
    s=SH[side]; d=w-s; n=np.linalg.norm(d); m=min(n,UP+FO-.6); u=d/n; a=(UP*UP-FO*FO+m*m)/(2*m); h=math.sqrt(max(UP*UP-a*a,0)); p=np.array([-.45,.55 if side=='R' else -.55,-1.]); p=unit(p-u*(p@u)); return s+u*a+p*h
def clamp(hs,lim=None):
    """elbow direction in hand space, never more than lim degrees off the straight wrist"""
    hs=unit(hs); a=math.degrees(math.acos(np.clip(hs[2],-1,1))); lim=lim or MAXB
    if a<=lim: return hs,a
    ax=np.cross([0,0,1.],hs); ax=ax/np.linalg.norm(ax); return rig.rot(ax,lim)@np.array([0,0,1.]),a
def b2u(v): return np.array([v[0]*100,-v[1]*100,v[2]*100])
def u2b(v): return np.array([v[0]/100,-v[1]/100,v[2]/100])
F_=np.diag([1.,-1,1])
def rotator(fwd,up):
    """(pitch,yaw,roll) of an item whose +X points along fwd and whose +Z leans to up, both in camera space"""
    x=unit(fwd); z=np.asarray(up,float); z=unit(z-x*(z@x)); y=np.cross(z,x)          # UE: X x Y = Z in its left-handed axes: Y = Z x X
    p=math.asin(np.clip(x[2],-1,1)); yaw=math.atan2(x[1],x[0]); cy,sy=math.cos(yaw),math.sin(yaw)
    # roll: compare with the unrolled frame
    y0=np.array([-sy,cy,0]); z0=np.cross(x,y0); r=math.atan2(-(z@y0),z@z0); return tuple(round(math.degrees(a),2) for a in (p,yaw,r))
def ue_R(rot):
    p,y,r=[math.radians(a) for a in rot]; cp,sp,cy,sy,cr,sr=math.cos(p),math.sin(p),math.cos(y),math.sin(y),math.cos(r),math.sin(r)
    X=np.array([cp*cy,cp*sy,sp]); Y=np.array([sr*sp*cy-cr*sy,sr*sp*sy+cr*cy,-sr*cp]); Z=np.array([-(cr*sp*cy+sr*sy),cy*sr-cr*sp*sy,cr*cp]); return np.stack([X,Y,Z],1)
def item_R(rot): return F_@ue_R(rot)@F_           # item axes -> camera axes, both in Blender handedness
def bar(canon,origin,thumb,palm):
    """put a canonical bar grip (bar on +X, palm towards +Y) on an item's bar"""
    t=unit(thumb); n=np.asarray(palm,float); n=unit(n-t*(n@t)); F=np.eye(4); F[:3,:3]=np.stack([t,n,np.cross(t,n)],1); F[:3,3]=origin; return F@canon
MIR=np.diag([1.,-1,1,1])
def autobar(C,T,origin,thumb,side,keep=None,step=5,want=None):
    """turn the hand round a bar until the wrist is as straight as it gets. T = item pose in camera space, keep(palm normal in camera space) = allowed"""
    f=np.array([1,-1 if side=='L' else 1,1.]); o=np.asarray(origin,float)*f; t=unit(np.asarray(thumb,float)*f); a=unit(np.cross(t,[0,0,1.] if abs(t[2])<.9 else [0,1.,0])); b=np.cross(t,a); best=None
    for k in range(0,360,step):
        n=a*math.cos(math.radians(k))+b*math.sin(math.radians(k)); M=bar(C,o,t,n); A=T@(MIR@M if side=='L' else M); w=b2u(A[:3,3]); pn=b2u(A[:3,1])
        if keep is not None and not keep(unit(pn)): continue
        hs=unit(np.linalg.inv(A[:3,:3])@u2b(elbow(w,side)-w)); c=-hs[2]
        if best is None or c<best[0]: best=(c,M,k)
    return best[1]
class Poses:
    """solves each hand shape once; .get(name) -> (pose, M) with M in the shape's own item space"""
    def __init__(s,H): s.H=H; s.c={}
    def get(s,n):
        if n not in s.c: s.c[n]=getattr(s,'p_'+n)()
        return s.c[n]
    def p_haft(s): return GR.haft(s.H,.0155,.0200,tilt=-12)[:2]
    def p_slim(s): return GR.haft(s.H,.0125,.0168,tilt=-12)[:2]
    def p_trig(s):
        g=GR.ar_grip(); recv=box((.0,0,.066),np.eye(3),(.085,.014,.043),.002); return GR.trigger_right(s.H,g,recv,(.0135,-.004,.019),tilt=16)[:2]
    def p_pistol(s):
        g=dict(d=unit([-.26,0,-1]),f=unit([1,0,-.26]),t=np.array([.0165,0,.056]),w=.033); g['sdf']=box(g['t']+g['d']*.045,np.stack([g['f'],[0,1,0],-g['d']],1),(.0255,.0160,.050),.011); s.pg=g
        recv=box((.055,0,.083),np.eye(3),(.095,.013,.020),.004); return GR.trigger_right(s.H,g,recv,(.074,-.004,.046),down=.050,tilt=10)[:2]
    def p_stock(s): return GR.stock_wrist(s.H)[:2]
    def p_cradle(s):
        sd=box((0,0,0),np.eye(3),(.30,.0215,.0215),.009); return GR.cradle(s.H,sd,(0,0,0),.0215)[:2]
    def p_can(s): return GR.haft(s.H,.036,.036,tilt=-4)[:2]
    def p_flat(s): return rig.flex(index=(14,10,6),middle=(12,10,6),ring=(12,10,6),pinky=(14,10,6),thumb=(-4,4,6),spread={'index':4,'pinky':-6}),np.eye(4)
    def p_reach(s): return rig.flex(index=(16,20,12),middle=(24,24,14),ring=(30,28,16),pinky=(34,30,18),thumb=(4,8,10),spread={'index':5,'pinky':-5}),np.eye(4)
