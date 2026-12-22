import sys; from PIL import Image, ImageDraw
out=sys.argv[1]; cols=int(sys.argv[2]); f=sys.argv[3:]; ims=[Image.open(p).convert('RGB') for p in f]; W,H=ims[0].size
s=Image.new('RGB',(W*cols,H*((len(f)+cols-1)//cols)))
for i,im in enumerate(ims): ImageDraw.Draw(im).text((6,6),f[i].split('/')[-1][:-4],fill=(255,0,0)); s.paste(im,((i%cols)*W,(i//cols)*H))
s.save(out); print(s.size)
