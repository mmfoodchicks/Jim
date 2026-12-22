import sys,os; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE); sys.path.insert(0,HERE+'/../atlas')
import bpy, look, t_mat
bpy.ops.wm.open_mainfile(filepath=HERE+'/tex/sleeve_low.blend'); o=[x for x in bpy.data.objects if x.type=='MESH'][0]
o.data.materials.clear(); o.data.materials.append(t_mat.mat('Sleeve'))
look.studio((.25,-.75,.05),(0,0,.17),lens=62,res=(640,820),samples=16,path=HERE+'/out/s_a.png'); look.studio((-.25,.45,-.10),(0,0,.10),lens=70,res=(640,820),samples=16,path=HERE+'/out/s_b.png')
