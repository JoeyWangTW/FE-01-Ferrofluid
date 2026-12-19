"""Compare an independent volume projection with the embedded triangle rasterizer.
Coordinates and camera match Relief.h. All lengths in simulation cells."""
from bake import frames,volume,out,dirs,A,B
import subprocess, numpy as np, json
from scipy.ndimage import affine_transform, binary_fill_holes, gaussian_filter
from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
subprocess.run(['c++','-O3','-std=c++17','-I','Ferrofluid','tools/physics/project.cpp','-o',str(out/'project')],check=True)
pix=np.frombuffer(subprocess.check_output([str(out/'project')]),'>u2').reshape(3,61,2,320,240).transpose(0,1,2,4,3)[:,:,:,::-1]
rgb=np.stack([pix>>11<<3,((pix>>5)&63)<<2,(pix&31)<<3],axis=-1).astype('uint8')
samples=np.load(out/'radii.npy')/12
fontpath='/System/Library/Fonts/Supplemental/Arial Bold.ttf'
font=ImageFont.truetype(fontpath,20)
small=ImageFont.truetype(fontpath,15)
movie=subprocess.Popen(['ffmpeg','-v','error','-y','-f','rawvideo','-pix_fmt','rgb24','-s','1296x560','-r','12.5','-i','-','-vcodec','libx264','-crf','16','-pix_fmt','yuv420p','-movflags','+faststart','FE01-physics.mp4'],stdin=subprocess.PIPE)
def project(g,top):
    a=.985 if top else .48
    b=np.sqrt(1-a*a)
    mat=np.array([[0,1/3,0],[a/3,0,-b*.75],[-b/3,0,-a*.75]])
    offset=np.array([46,46,0])-mat@np.array([122 if top else 149,160,30])
    # Screen-space maximum over camera rays cast into the particle density.
    v=affine_transform(g,mat,offset,output_shape=(240,320,62),order=1)
    mask=v>.205
    occ=mask.any(axis=2)
    j=mask.argmax(axis=2)
    depth=gaussian_filter(np.where(occ,30.-j,0.),1.12)
    dy,dx=np.gradient(depth*2.25)
    shade=(.47*dx+.51*dy+.72)/np.sqrt(1+dx*dx+dy*dy)
    intensity=np.clip(80+120*shade,28,228)
    ref=np.full((240,320,3),[248,246,239],np.uint8)
    ref[occ]=(intensity[occ,None]*np.array([.79,.88,.93])).astype('uint8')
    return ref,occ
metrics=[]
for run in range(3):
    raw=frames(out/f'particles{run}.bin')
    stats=[]
    for i,p in enumerate(raw):
        g=volume(p)
        x,y,z=np.nonzero(g>.205)
        radius=np.hypot(x-46,y-46).max()/2
        a=samples[run,i//2]
        if i%2:a=(a+samples[run,i//2+1])*.5
        xyz=dirs(A,B)*a
        r=np.hypot(xyz[0],xyz[1]).max()
        h=xyz[2].max()
        ref,occ=project(g,False)
        # The illuminated pixels can be white. Fill enclosed highlights.
        d=binary_fill_holes(rgb[run,i,0,:,:,0]<158)
        iou=(occ&d).sum()/(occ|d).sum()
        stats.append([z.max()/2,h,radius,r,iou])
        frame=Image.new('RGB',(1296,560),'#202324')
        draw=ImageDraw.Draw(frame)
        for k,(label,im) in enumerate([('3D PARTICLES',ref),('DEVICE  /  3D',rgb[run,i,0]),('DEVICE  /  TOP',rgb[run,i,1])]):
            x0=16+k*428
            frame.paste(Image.fromarray(im).resize((408,306),Image.Resampling.LANCZOS),(x0,64))
            draw.text((x0,23),label,font=font,fill='#FAF9F4')
        draw.text((18,397),'FIELD %02d     %04d ms     %s'%(run+1,i*20,'ON' if i<16 else 'RELEASE'),font=font,fill='#FF8544')
        draw.text((18,437),'PARTICLE VOLUME      /      DEVICE MESH',font=small,fill='#C7CFD2')
        draw.text((18,478),'Height %.1f  /  %.1f     Radius %.1f  /  %.1f    (cells)'%(stats[-1][0],h,radius,r),font=small,fill='white')
        for col,label in enumerate(['HEIGHT','HORIZONTAL RADIUS']):
            x0=496+col*403
            draw.text((x0,396),label,font=small,fill='white')
            draw.line((x0,527,x0+360,527),fill='#647070')
            for j,c in enumerate(['#E2E9ED','#FF8544']):
                pts=[(x0+6*k,525-6*(v[2*col+j]-6)) for k,v in enumerate(stats)]
                if len(pts)>1:draw.line(pts,fill=c,width=3-j)
        movie.stdin.write(frame.tobytes())
        if run==0 and i==14:frame.save(out/'compare.png')
    m=np.array(stats)
    peak=m[:,:4].max(axis=0);timing=m[:,:4].argmax(axis=0)*20
    result=dict(run=run,particles=raw.shape[1],peak=peak.tolist(),peak_ms=timing.tolist(),mae=np.abs(m[:,::2][:,:2]-m[:,1::2]).mean(axis=0).tolist(),mean_overlap=m[:,4].mean(),min_overlap=m[:,4].min())
    print(result,flush=True)
    metrics.append(result)
    np.savetxt(out/f'check{run}.csv',m,delimiter=',',header='height_reference,height_mesh,radius_reference,radius_mesh,side_iou')
movie.stdin.close()
assert movie.wait()==0
(out/'checks.json').write_text(json.dumps(metrics,indent=2))
