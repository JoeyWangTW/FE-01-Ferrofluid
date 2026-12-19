"""FE-01 Corner battery disconnect options. Units mm.
Uses the matching face and orange part from ../corner. Supply the bare
ES3C28P_3D.step as argument to repeat the board clearance checks."""
from pathlib import Path
import cadquery as cq
import sys
root=Path(__file__).resolve().parent
corner=root.parent/'corner'/'cad'
for d in ['cad','print','A1']:(root/d).mkdir(exist_ok=True)
def block(x,y,w,d,z,h,r=0):
    a=cq.Workplane('XY').box(w,d,h,centered=(True,True,False))
    if r:a=a.edges('|Z').fillet(r)
    return a.translate((x,y,z))
def load(name):
    return cq.importers.importStep(str(corner/(name+'.step')))
def clear(a,b,label):
    result=a.val().intersect(b.val()).Volume()
    print(label,'intersection',round(result,6),'mm3',flush=True)
    assert result<1e-4
def save(a,name,bed=0):
    s=a.val()
    assert s.isValid() and len(s.Solids())==1
    cq.exporters.export(s,str(root/'cad'/(name+'.step')))
    s=s.translate((0,0,-bed))
    assert abs(s.BoundingBox().zmin)<1e-5
    s.exportStl(str(root/'print'/(name+'.stl')),tolerance=.025,angularTolerance=.11)
    print(name,round(s.Volume()/1000,3),'cm3',flush=True)
def slot(z,y,w,h,x,length,r):
    return cq.Workplane('YZ',origin=(x,y,z)).rect(w,h).extrude(length).edges('|X').fillet(r)
# Preserve every locating feature on the original tray. Replace only the
# 3.5 mm-high battery guides, leaving the 1.4 mm floor untouched.
orig=load('01-graphite')
blank=orig.cut(block(-8,0,54.2,34,1.4,4)).cut(block(-8,0,50.2,40.2,1.4,4))
face=load('02-light-gray')
accent=load('03-orange')
def guides(x,wire_exit=False):
    a=blank
    for y in [-19,19]:
        a=a.union(block(x,y,50,2,1.30,3.60,.9).edges('>Z').fillet(.65))
    for xx,ys in [(x-26,[0]),(x+26,[-13,13])]:
        if wire_exit and xx<x:
            # Break this guide around the switch pins and provide a free turn
            # for the insulated harness without disturbing the two end stops.
            for y,length in [(5.75,14.5),(-15.15,4.0)]:
                a=a.union(block(xx,y,2,length,1.30,3.60,.9).edges('>Z').fillet(.65))
            continue
        for y in ys:
            a=a.union(block(xx,y,2,26 if xx<x else 7,1.30,3.6,.90).edges('>Z').fillet(.65))
    return a
def pack(x):return block(x,0,46,33,1.90,8.1)
# A. Short left side, below the pick recess. Nominal E-Switch
# 600SP1S2M1Q, drawing T611010. Pads bond the body down between rails.
sx=-43.45
sy=-7.8
sz=5.50
tray=guides(-3.5,wire_exit=True)
tray=tray.cut(slot(sz,sy,8.20,4.20,-48,5,.68))
# Fingertip recess leaves the actuator inside the original case outline.
tray=tray.cut(slot(sz,sy,13.8,6.4,-48,2.85,1.65))
for side in (-1,1):
    tray=tray.union(block(-38,sy+side*8.15,11.5,1.6,1.3,5.50,.38).edges('>Z').chamfer(.35))
# Two stops at the face set the switch setback.
for side in (-1,1):
    tray=tray.union(block(-43.97,sy+side*5.55,1.04,1.9,1.3,5.5,.16))
switch=block(sx+4.23,sy,8.46,14,1.6,7.8)
# Sweep of 3 x 3 mm thumb stem over 4 mm of travel.
sweep=block(sx-1.40,sy,2.8,7,sz-1.5,3)
pins=block(sx+10.43,sy,3.94,6,sz-.50,1)
# Allow 2.9 mm beyond pin tips and a 3 mm vertical envelope for insulation.
joints=block(-31.55,sy,6.8,8,sz-1.5,3)
clear(tray,joints,'switch joint allowance')
clear(pack(-3.5),joints,'pack and joint allowance')
clear(tray,switch,'switch body')
clear(tray,sweep,'thumb travel')
clear(tray,pins,'terminal group')
clear(pack(-3.5),pins,'pack and terminals')
clear(tray,pack(-3.5),'switch tray and battery')
clear(tray,face,'switch tray and lid')
clear(tray,accent,'switch tray and index')
save(tray,'A-switch-tray')
# B. Open a window at the rear, including space to reach the BAT plug
# facing the long edge of the case. The floor has a lip on three sides.
hx,hy=22.5,-17.7
access=guides(-11.7)
# Preserve the cell stop at the lead exit but remove its portion in the opening.
access=access.cut(block(14.3,-13,2.25,7.5,1.4,4))
access=access.union(block(13.6,-13,1.8,6.7,1.3,3.6,.75).edges('>Z').fillet(.55))
access=access.union(block(hx,hy,22,21.9,1.30,1.6,2.5))
access=access.cut(block(hx,hy,19.6,20.6,-1,2.56,1.8))
# Open the edge-facing end for the plug travel. Landing ledges at sides.
access=access.cut(block(hx,hy-.62,17.2,19.44,-1,6.4,1.1))
access=access.cut(block(hx,-7.6,7,4.4,-1,2.18,.8))
lid=block(hx,hy,19.18,20.18,.16,1.40,1.6).edges('<Z').chamfer(.22)
# Long shallow rails grip the lip. Pad contact is local to allow tuning.
for side in [-1,1]:
    x=hx+side*7.55
    lid=lid.union(block(x,hy,1.78,13.6,1.46,2.28,.56).edges('>Z').chamfer(.35))
    for dy in (-4,4):
        lid=lid.union(cq.Workplane('XY').circle(.90).extrude(1.68).translate((hx+side*7.70,hy+dy,1.44)))
clear(access,lid,'rear door')
clear(access,pack(-11.7),'access tray and battery')
clear(lid,pack(-11.7),'door and pack')
clear(access,face,'access tray and lid')
clear(access,accent,'access tray and index')
save(access,'B-access-tray')
save(lid,'B-cover',.16)
for name,a,b in [('A',tray,None),('B',access,lid)]:
    ass=cq.Assembly(name='FE01-'+name)
    for label,part,col in [('Tray',a,(.337,.345,.357)),('Bezel',face,(.796,.80,.788)),
                            ('Index',accent,(1,.333,0)),('Door',b,(.337,.345,.357))]:
        if part is not None:ass.add(part,name=label,color=cq.Color(*col))
    ass.export(str(root/'cad'/('FE01-'+name+'.step')))
if len(sys.argv)>1:
    board=cq.importers.importStep(sys.argv[1]).val().rotate((0,0,0),(0,0,1),90).translate((49,27.75,15.3))
    solids=[(s,s.BoundingBox()) for s in board.Solids()]
    for name,a in [('A tray',tray),('switch',switch),('terminals',pins),('joints',joints),('A pack',pack(-3.5)),
                   ('B tray',access),('cover',lid),('B pack',pack(-11.7))]:
        bb=a.val().BoundingBox()
        near=[s for s,t in solids if t.xmin<bb.xmax+3 and t.xmax>bb.xmin-3 and t.ymin<bb.ymax+3 and t.ymax>bb.ymin-3 and t.zmin<bb.zmax+3]
        if not near:print(name,'clear by >3 mm');continue
        obj=cq.Compound.makeCompound(near)
        volume=a.val().intersect(obj).Volume()
        print(name,'vs PCB',round(volume,6),'mm3',flush=True)
        assert volume<.0001
        if 'tray' not in name:
            dist=a.val().distance(obj)
            print(name,'gap',round(dist,3),'mm',flush=True)
            assert dist>.8
