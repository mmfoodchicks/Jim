import sys,os,time; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE); sys.path.insert(0,HERE+'/../atlas')
import bpy,numpy as np, look
OUT=HERE+'/out'; TEX=HERE+'/tex'
bpy.ops.wm.open_mainfile(filepath=TEX+'/glove_low.blend')
o=[x for x in bpy.data.objects if x.type=='MESH'][0]
for x in list(bpy.data.objects):
    if x is not o: bpy.data.objects.remove(x)
def tex_mat():
    m=bpy.data.materials.new('t'); m.use_nodes=True; nt=m.node_tree; b=nt.nodes['Principled BSDF']; L=nt.links.new
    def im(n,nc):
        t=nt.nodes.new('ShaderNodeTexImage'); t.image=bpy.data.images.load(f'{TEX}/T_FPH_Glove_{n}.png'); t.image.colorspace_settings.name='Non-Color' if nc else 'sRGB'; return t.outputs['Color']
    ao=nt.nodes.new('ShaderNodeSeparateColor'); L(im('ORM',True),ao.inputs[0]); mu=nt.nodes.new('ShaderNodeMix'); mu.data_type='RGBA'; mu.blend_type='MULTIPLY'; mu.inputs['Factor'].default_value=.8; L(im('BC',False),mu.inputs[6]); L(ao.outputs[0],mu.inputs[7]); L(mu.outputs[2],b.inputs['Base Color']); L(ao.outputs[1],b.inputs['Roughness'])
    s=nt.nodes.new('ShaderNodeSeparateColor'); L(im('N',True),s.inputs[0]); inv=nt.nodes.new('ShaderNodeMath'); inv.operation='SUBTRACT'; inv.inputs[0].default_value=1; L(s.outputs[1],inv.inputs[1]); c=nt.nodes.new('ShaderNodeCombineColor'); L(s.outputs[0],c.inputs[0]); L(inv.outputs[0],c.inputs[1]); L(s.outputs[2],c.inputs[2]); n=nt.nodes.new('ShaderNodeNormalMap'); L(c.outputs[0],n.inputs['Color']); L(n.outputs[0],b.inputs['Normal']); return m
o.data.materials.clear(); o.data.materials.append(tex_mat())
T=(0.015,0.005,-0.07)
for v,c in dict(back=(0.05,-0.8,0.02),palm=(-0.05,0.8,-0.02)).items(): look.studio(c,T,lens=90,res=(620,820),samples=16,path=f'{OUT}/t_{v}.png')
look.studio((0.05,-0.8,0.02),(0.0,0.0,-0.075),lens=200,res=(820,820),samples=16,path=f'{OUT}/t_close.png')
