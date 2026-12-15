import bpy,numpy as np,os
D="C:/Users/zacpl/Desktop/Daylight Not Included/Saved/"
O="C:/Users/zacpl/AppData/Local/Temp/claude/s/575876036419/scratchpad/farmer/"
def sheet(files,cols,w,out):
    ims=[]
    for f in files:
        i=bpy.data.images.load(f);i.scale(w,int(w*i.size[1]/i.size[0]));ims.append(np.array(i.pixels[:]).reshape(i.size[1],i.size[0],4))
    h=ims[0].shape[0];rows=(len(ims)+cols-1)//cols
    o=np.ones((h*rows,w*cols,4),'f')
    for k,a in enumerate(ims):
        r=rows-1-k//cols;c=k%cols;o[r*h:(r+1)*h,c*w:(c+1)*w]=a[:h,:w]
    im=bpy.data.images.new('o',w*cols,h*rows);im.pixels.foreach_set(o.ravel());im.filepath_raw=O+out;im.file_format='PNG';im.save()
F=sorted(os.listdir(D+"Shots_farmer"))
sheet([D+"Shots_farmer/"+f for f in F[:9]],3,640,"fa.png")
sheet([D+"Shots_farmer/"+f for f in F[9:]],3,640,"fb.png")
P=['play_pouring','play_hand_mirror_at_bed','play_seeds_in_hand','sun_from_the_pool_looking_up','glare_eye_in_the_shaft','play_bed_wet_and_dry']
sheet([D+"Shots_play/"+p+".png" for p in P],2,800,"pa.png")
