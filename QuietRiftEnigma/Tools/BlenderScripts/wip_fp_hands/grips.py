"""Every grip: shape the hand closes on, and where the hand goes."""
import numpy as np, math
from pose import *
def d2(a): return (math.cos(math.radians(a)),math.sin(math.radians(a)))
PALM=(.002,.0215,-.083)            # the hollow of the palm, on the leather (hand space)
def ar_grip(top=(-.012,.030),ang=20,ln=.105,w=.030):
    c,s=d2(ang); d=np.array([-s,0,-c]); f=np.array([c,0,-s]); t=np.array([top[0],0,top[1]])
    return dict(d=d,f=f,t=t,sdf=box(t+d*ln/2-f*.001,np.stack([f,[0,1,0],-d],1),(.0205,w/2,ln/2+.004),.008),w=w)
def trigger_right(H,g,recv,trig,back=.0,down=.056,thumb=None,yaw=.16,tilt=0.):
    """palm on the right and rear of a pistol grip, index on the trigger, thumb round the left side"""
    up=-g['d']; a=math.radians(tilt); fwd=unit((g['f']*math.cos(a)+up*math.sin(a))*1.0+np.array([0,yaw,0])); R=frame(up,fwd)
    at=g['t']+g['d']*down-g['f']*(.004+back)+np.array([0,-(g['w']/2+.0008),0]); M=hand_at(R,PALM,at)
    s=union(g['sdf'],recv); pose=rig.flex(index=(6,8,4),middle=(28,30,12),ring=(30,32,12),pinky=(32,34,12),spread={'index':3,'ring':-1,'pinky':-3})
    pose=H.close(s,M,pose,('middle','ring','pinky'))
    pose,ei,_=reach(H,M,pose,'index',trig,None,start=(20,5,0,40,22),rest=(18,6,0,42,24),free=((-10,-4,-6,5,5),(70,16,6,90,55)))
    th=thumb if thumb is not None else g['t']+g['d']*.020+np.array([0,g['w']/2+.001,0])+g['f']*.004
    pose,et,x=reach(H,M,pose,'thumb',th,s,start=(20,10,10,10,10),rest=(18,6,8,14,14),free=((-20,-30,-30,-5,-5),(60,45,45,55,65)),aim=g['f']*.9+np.array([0,.1,.25]))
    print('  index %.1f mm  thumb %.1f mm'%(ei,et),x.round(0)); return pose,M,s
def haft(H,r,rz=None,tilt=18,roll=0.,at=(0,0,0),lim=(88,105,62)):
    """fist round a bar along +X; hand space puts the bar across the palm, a little diagonal"""
    ax=np.array([1.,0,0]); s=ellcyl(at,ax,(0,1,0),r,rz or r,.6)
    # palm faces left (+Y), thumb side forward (+X), elbow up: then roll about the bar so the elbow hangs down
    R0=np.stack([[1,0,0],[0,1,0],[0,0,1]],1).astype(float); R=rot((1,0,0),roll)@R0@rot((0,1,0),tilt)
    n=R@np.array([0,1,0]); M=hand_at(R,PALM,np.asarray(at,float)-n*((rz or r)+.0006))
    pose=rig.flex(index=(30,30,12),middle=(32,30,12),ring=(34,30,12),pinky=(36,30,12),spread={'index':2,'pinky':-3})
    pose=H.close(s,M,pose,lim=lim); pose=H.thumb(s,M,pose,{'thumb_01':(6,-16,22),'thumb_02':(6,0,0),'thumb_03':(6,0,0)}); return pose,M,s
def cradle(H,s,center,half,fwd=(.55,.83,.10),lift=.0,spread=None):
    """support hand under a handguard, solved as a right hand in mirrored space: palm up, fingers up the far side, thumb up the near side"""
    f=unit(fwd); R=frame(np.cross([0,0,1],f)*-1,f)      # thumb side
    n=R[:,1]; 
    if n[2]<0: R=frame(np.cross([0,0,1],f),f); n=R[:,1]
    M=hand_at(R,(.004,.0205,-.088),np.asarray(center,float)-np.array([0,0,1])*(half+.0006+lift))
    pose=rig.flex(index=(18,14,8),middle=(18,14,8),ring=(18,14,8),pinky=(20,14,8),spread=spread or {'index':4,'ring':-2,'pinky':-6})
    pose=H.close(s,M,pose,lim=(80,95,55)); pose=H.thumb(s,M,pose,{'thumb_01':(-6,-6,0),'thumb_02':(2,0,0),'thumb_03':(4,0,0)},lim=(40,50,45)); return pose,M,s
def stock_wrist(H,c=(-.045,0,.018),ax=(1,0,.22),rz=.0215,ry=.0165,trig=(.047,-.004,.012),recv=None):
    """rifle stock: palm on the right rear of the wrist, fingers under it, thumb over the top"""
    ax=unit(ax); s=ellcyl(c,ax,(0,1,0),ry,rz,.10); s=union(s,recv) if recv is not None else s
    fwd=unit(np.array([.93,.24,-.24])); up=np.array([.30,0,.95]); R=frame(up,fwd); n=R[:,1]
    M=hand_at(R,PALM,np.asarray(c,float)+np.array([-.004,-(ry+.0008),-.004])); pose=rig.flex(index=(6,8,4),middle=(28,30,12),ring=(30,32,12),pinky=(32,34,12),spread={'index':3,'ring':-1,'pinky':-3})
    pose=H.close(s,M,pose,('middle','ring','pinky')); pose,ei,_=reach(H,M,pose,'index',trig,None,start=(20,5,0,40,22),rest=(18,6,0,42,24),free=((-10,-4,-6,5,5),(70,16,6,90,55)))
    pose,et,x=reach(H,M,pose,'thumb',np.asarray(c)+np.array([.012,ry*.80,rz*.75]),s,start=(10,0,0,10,10),rest=(12,0,0,12,12),free=((-20,-35,-35,-5,-5),(60,45,45,55,65)),aim=(.75,.45,-.2))
    print('  wrist index %.1f thumb %.1f'%(ei,et)); return pose,M,s
