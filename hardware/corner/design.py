"""FE-01 Corner, mm, assembled origin at tray centre on table. CadQuery 2.8.
Optional argument is the ES3C28P vendor STEP file. Print orientation is baked
into each STL. The STEP parts are in their closed assembly positions."""
import cadquery as cq
from pathlib import Path
import sys, math
root=Path(__file__).resolve().parent
cad=root/'cad'
stl=root/'print'
for d in (cad,stl): d.mkdir(exist_ok=True)
W,D,H=93,61.6,21.6
skin=1.6
seam=H-skin
pcb=seam-4.7
rear=pcb-1.6
floor=1.4
bay_x=-8
mounts=[(x,y) for x in (-39,39) for y in (-21,21)]
clips=[(x,s) for x in (-28,28) for s in (-1,1)]
# Independent radial engagement and wall clearance. Change bite in 0.1 mm
# steps after testing both coupons in the intended material and orientation.
bite=.48
gap=.30
thick=1.55
assert .20<=bite<=.60
assert 28-gap-thick-bite>25.4

def box(x,y,w,d,z,t,r=0):
    p=cq.Workplane('XY').box(w,d,t,centered=(True,True,False))
    if r:p=p.edges('|Z').fillet(r)
    return p.translate((x,y,z))
def pin(x,y,r,z,t):
    return cq.Workplane('XY').circle(r).extrude(t).translate((x,y,z))
def save(p,n,flip=False,bed=0):
    obj=p.val()
    assert obj.isValid() and len(obj.Solids())==1,n
    cq.exporters.export(obj,str(cad/(n+'.step')))
    if flip:obj=obj.rotate((0,0,0),(1,0,0),180).translate((0,0,H))
    if bed:obj=obj.translate((0,0,-bed))
    obj.exportStl(str(stl/(n+'.stl')),tolerance=.025,angularTolerance=.11)
    print(n,round(obj.Volume()/1000,2),'cm3',flush=True)
def section(x,sign,points,w):
    # Profiles are measured down from the parting line, towards the base.
    return cq.Workplane('YZ',origin=(x-w/2,0,0)).polyline([(sign*y,seam-z) for y,z in points]).close().extrude(w)
def clip(x,sign):
    outer=28-gap
    inner=outer-thick
    # Rounded root, shallow insertion ramp and beveled release flank.
    arc=[(inner-.65+.65*math.sin(i*math.pi/16),.65-.65*math.cos(i*math.pi/16)) for i in range(9)]
    profile=[(inner-.65,-.15)]+arc+[(inner,14.4),(outer-.18,14.4),
        (28+bite,12.6),(28+bite,12.15),(outer,11.25),(outer,-.15)]
    return section(x,sign,profile,8)
def pocket(x,sign):
    return section(x,sign,[(27.8,11.42),(28,11.42),(28.86,12.28),
                            (28.86,13.45),(28,15.15),(27.8,15.15)],9)
# The two-tone joint steps down at the front. The graphite ledge wraps
# around the corner and comes back up ahead of the USB opening.
deck=18.2
lower=16.3
def outline(z,h):
    # A small change in plan follows the change in level on the front.
    return (cq.Workplane('XY').polyline([(-44.45,-28.55),(-2,-28.55),(-.9,-29.65),
        (44.45,-29.65),(44.45,28.55),(-44.45,28.55)]).close().extrude(h)
        .translate((0,0,z)).edges('|Z and (not (<X or >X))').fillet(.55)
        .edges('|Z and (<X or >X)').fillet(2.45))
def step_tool(shift=0):
    # Sloped ends eliminate the unsupported horizontal corner of the step.
    x=cq.Workplane('XZ',origin=(0,0,0)).polyline([(-2.4+shift,deck),(-.5+shift,lower),
      (55,lower),(55,25),(-2.4+shift,25)]).close().extrude(40)
    y=cq.Workplane('YZ').polyline([(-40,lower),(-22-shift,lower),
      (-20.1-shift,deck),(-20.1-shift,25),(-40,25)]).close().extrude(110,both=True)
    return x.intersect(y)
# The shallow V line around the graphite body is a printable 45-degree
# reveal. The body itself prints as one continuous structural tray.
def course(z,h,bottom,top):
    a=box(0,0,W,D,z,h,4.6)
    if bottom:a=a.edges('<Z').chamfer(bottom)
    if top:a=a.edges('>Z').chamfer(top)
    return a
base=course(0,11.4,.70,.32).union(course(11.4,deck-11.4,.32,.32))
base=base.cut(box(0,0,88,56,floor,22,2.4))
base=base.cut(step_tool())
base=base.cut(box(-46.5,0,3.1,11,deck-1.2,2,.48))
def socket(y,z,width,height,r,x,length):
    return (cq.Workplane('YZ',origin=(x,y,z)).rect(width,height).extrude(length)
            .edges('|X').fillet(r))
# 12.625 mm centerline is from the rotated USB connector STEP.
base=base.cut(socket(0,12.625,16.0,8.6,2.35,42.9,6))
# The outside seam crosses the USB opening. The inner contour stays smooth.
# Form a shallow external lead-in using successively smaller cross sections.
for i in range(4):
    v=.15*(i+1)
    base=base.cut(socket(0,12.625,16+2*v,8.6+2*v,2.35+v,45.75+v,2))
# The face prints flat on the cosmetic surface. Remove the interior to keep
# screen clearance independent of the exposed bezel height.
hull=outline(lower,H-lower)
mask=box(0,0,105,74,deck,8).union(step_tool(.24))
lid=hull.intersect(mask).edges('>Z').chamfer(.46)
lid=lid.cut(box(0,0,84.2,51.3,14,seam-14,1.4))
lid=lid.cut(box(-3.08,.1,60,45.6,seam-1,5,1.5))
window_edges=cq.selectors.BoxSelector((-34,-24,H-.01),(28,24,H+.01))
lid=lid.edges(window_edges).chamfer(.58)
# Leave the roots and both flexing faces of the four cantilevers free.
for x,s in clips:
    lid=lid.cut(box(x,s*26.5,9.25,3.0,14,6))
for x,y in mounts:
    base=base.union(pin(x,y,4.15,floor-.1,rear-floor-3.9))
    base=base.union(pin(x,y,2.75,rear-4.1,4.1))
    base=base.union(pin(x,y,1.32,rear-.1,1.47).edges('>Z').chamfer(.25))
    if (x,y)!=(39,21):lid=lid.union(pin(x,y,2.75,pcb+.14,4.72))
# Microphone tunnel sits above the inlet, clear of PCB and glass.
lid=lid.union(pin(-39,15,2.60,pcb+.35,4.50)).cut(pin(-39,15,1.45,pcb,8))
for x,s in clips:
    base=base.cut(pocket(x,s))
    lid=lid.union(clip(x,s))
# Short end keys centre the cover without bearing on the LCD.
for s in [-1,1]:
    for y in [-13,13]:
        key=box(s*42.85,y,1.6,6,seam-2.9,3.05,.4).edges('<Z').chamfer(.28)
        lid=lid.union(key)
# Solid floor and low, radiused guides leave the lead exit open on the right.
for y in [-19,19]:
    base=base.union(box(bay_x,y,50,2,floor-.1,3.6,.9).edges('>Z').fillet(.65))
for x,ys in [(bay_x-26,[0]),(bay_x+26,[-13,13])]:
    for y in ys:
        base=base.union(box(x,y,2,26 if x<0 else 7,floor-.1,3.6,.9).edges('>Z').fillet(.65))
# Rear-loaded square. The inset is mechanically captured by its flared
# shoulders and carries the fourth PCB standoff. It prints color face down.
cx,cy=38.9,22.15
top=H-.46
ledge=20.05
lid=lid.cut(box(cx,cy,8.3,10.6,14,ledge-14,.68))
lid=lid.cut(box(cx,cy,8,8,19.95,3,.62))
lid=lid.edges(cq.selectors.BoxSelector((34.8,18,H-.01),(43,26.3,H+.01))).chamfer(.28)
accent=box(cx,cy,7.62,7.62,ledge-.1,top-ledge+.1,.49).edges('>Z').chamfer(.15)
# The flanges ease out from 8.2 to 10.0 over .9 mm, one layer at a time.
foot=box(cx,cy,7.62,10,18.45,1.60,.25)
# Plane cuts trim only the long sides, preserving full width along X.
for s in (-1,1):
    cutter=(cq.Workplane('YZ').polyline([(cy+s*4.10,ledge),(cy+s*5.2,ledge-1.10),
       (cy+s*6,ledge-1.10),(cy+s*6,ledge+.2),(cy+s*4.10,ledge+.2)]).close().extrude(50))
    foot=foot.cut(cutter)
accent=accent.union(foot).union(pin(39,21,2.75,pcb+.14,3.24))
for s in (-1,1):
    for delta in (-2.1,2.1):
        accent=accent.union(pin(cx+s*3.21,cy+delta,.78,ledge-.15,.95))
save(base,'01-graphite')
save(lid,'02-light-gray',True)
save(accent,'03-orange',True,bed=H-top)
# Assembly geometry is in mm, including the recessed index and snap joint.
asm=cq.Assembly(name='FE-01 Corner')
for part,name,color in [(base,'Tray',(.337,.345,.357)),(lid,'Face',(.796,.800,.788)),
                        (accent,'Corner',(1,.333,0))]:
    asm.add(part,name=name,color=cq.Color(*color))
asm.export(str(cad/'FE01-Corner.step'))
# A narrow, full-span pair of tabs tests the closure in the same
# orientation, including both opposing spring forces and wall spacing.
wall=box(0,0,15,60,seam-17,1.8)
sample=box(0,0,15,60,seam,skin)
for s in (-1,1):
    wall=wall.union(box(0,29*s,15,2,seam-16,16)).cut(pocket(0,s))
    sample=sample.union(clip(0,s))
save(wall,'04-test-wall',bed=seam-17)
save(sample,'05-test-tab',True)
def clear(p,q):
    assert p.val().intersect(q.val()).Volume()<1e-5
clear(sample,wall)
clear(lid,base)
clear(accent,lid)
clear(accent,base)
pack=box(bay_x,0,46,33,floor+.5,8.1)
clear(base,pack)
clear(lid,pack)
clear(accent,pack)
plug=socket(0,12.625,15,7.6,2,43.4,22)
clear(base,plug)
clear(lid,plug)
clear(accent,plug)
print('Closed case, clips, test pair, 46 x 33 x 8.1 pack and 15 x 7.6 mm USB shell clear',flush=True)
if len(sys.argv)>1:
    board=cq.importers.importStep(sys.argv[1]).val().rotate((0,0,0),(0,0,1),90).translate((49,27.75,pcb))
    bb=board.BoundingBox()
    # Check the entire region over the pack, including the sides of the pouch.
    footprints=[s.BoundingBox() for s in board.Solids()]
    above=[b.zmin for b in footprints if b.xmin<=bay_x+23 and b.xmax>=bay_x-23 and b.ymin<=16.5 and b.ymax>=-16.5]
    z_gap=min(above)-pack.val().BoundingBox().zmax
    proximity=pack.val().distance(board)
    print('Shortest pack to board distance',round(proximity,3),'mm')
    print('Glass clearance',round(seam-bb.zmax,3),'mm. Pack clearance',round(z_gap,3),'mm',flush=True)
    assert seam-bb.zmax>.39 and z_gap>1.69 and proximity>1.49
    assert bb.ymax<28-gap-thick-bite and -bb.ymin<28-gap-thick-bite
    for name,part in [('tray',base),('lid',lid),('insert',accent)]:
        # Test against all overlapping solids, including the board's holes.
        bb1=part.val().BoundingBox()
        if name=='insert':
            print('Minimum insert to board distance',round(part.val().distance(board),3),'mm',flush=True)
        candidates=[s for s in board.Solids() if s.BoundingBox().zmin<bb1.zmax and s.BoundingBox().zmax>bb1.zmin]
        common=part.val().intersect(cq.Compound.makeCompound(candidates)).Volume()
        print(name,len(candidates),'vendor solids checked, overlap',common,'mm3',flush=True)
        assert common<.0001
