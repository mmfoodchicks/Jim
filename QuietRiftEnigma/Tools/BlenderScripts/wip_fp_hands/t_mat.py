import bpy,os
TEX=os.path.dirname(os.path.abspath(__file__))+'/tex'
def mat(nm):
    m=bpy.data.materials.new('t'+nm); m.use_nodes=True; nt=m.node_tree; b=nt.nodes['Principled BSDF']; L=nt.links.new
    def im(n,nc):
        t=nt.nodes.new('ShaderNodeTexImage'); t.image=bpy.data.images.load(f'{TEX}/T_FPH_{nm}_{n}.png'); t.image.colorspace_settings.name='Non-Color' if nc else 'sRGB'; return t.outputs['Color']
    ao=nt.nodes.new('ShaderNodeSeparateColor'); L(im('ORM',True),ao.inputs[0]); mu=nt.nodes.new('ShaderNodeMix'); mu.data_type='RGBA'; mu.blend_type='MULTIPLY'; mu.inputs['Factor'].default_value=.8; L(im('BC',False),mu.inputs[6]); L(ao.outputs[0],mu.inputs[7]); L(mu.outputs[2],b.inputs['Base Color']); L(ao.outputs[1],b.inputs['Roughness'])
    s=nt.nodes.new('ShaderNodeSeparateColor'); L(im('N',True),s.inputs[0]); inv=nt.nodes.new('ShaderNodeMath'); inv.operation='SUBTRACT'; inv.inputs[0].default_value=1; L(s.outputs[1],inv.inputs[1]); c=nt.nodes.new('ShaderNodeCombineColor'); L(s.outputs[0],c.inputs[0]); L(inv.outputs[0],c.inputs[1]); L(s.outputs[2],c.inputs[2]); n=nt.nodes.new('ShaderNodeNormalMap'); L(c.outputs[0],n.inputs['Color']); L(n.outputs[0],b.inputs['Normal']); return m
