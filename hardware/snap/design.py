"""FE-01 C. Easy-open tray, unchanged Corner bezel and insert. Units mm."""
from pathlib import Path
import cadquery as cq
import trimesh as tm
import numpy as np
import sys
root=Path(__file__).resolve().parent
base=cq.importers.importStep(str(root.parent/'corner/cad/01-graphite.step'))
face=cq.importers.importStep(str(root/'cad/02-light-gray.step'))
index=cq.importers.importStep(str(root/'cad/03-orange.step'))
def rect(x,y,z,w,d,h):
    return cq.Workplane('XY').box(w,d,h,centered=(True,True,False)).translate((x,y,z))
# A shallow radiused scallop in the short edge, between the locating keys.
# The lip of the bezel overhangs the new recess by 0.45 mm. The bottom
# of the recess is above the board, with no thin residual exterior wall.
cut=(cq.Workplane('YZ',origin=(-47.2,0,0)).moveTo(-9,22).lineTo(-9,18.2)
     .threePointArc((-8.3556,16.6444),(-6.8,16)).lineTo(6.8,16)
     .threePointArc((8.3556,16.6444),(9,18.2)).lineTo(9,22).close().extrude(3.7))
tray=base.cut(cut)
# Shift the bearing surface locally from 28.00 to 28.16 on the left.
# The right-hand clips retain their original 0.48 mm engagement.
for side in (-1,1):
    tray=tray.cut(rect(-28,side*27.66,6.4,10,1,14))
T=tray.val()
assert T.isValid() and len(T.Solids())==1
assert 0 < base.val().Volume()-T.Volume() < 160
assert T.cut(base.val()).Volume()<1e-5
print('Removed mm3',base.val().Volume()-T.Volume(),'from original tray. No added material.',flush=True)
# Probe both inner walls above the latch sockets and at the finger relief.
for side in (-1,1):
    for x,y in [(-28,28.16),(28,28)]:
        assert T.isInside((x,side*(y+.02),12)) and not T.isInside((x,side*(y-.02),12))
for y in (-6,0,6):
    assert not T.isInside((-44.15,y,16.02)) and T.isInside((-44.15,y,15.98))
for name,shape in [('bezel',face),('insert',index),('pack',rect(-8,0,1.9,46,33,8.1))]:
    overlap=T.intersect(shape.val()).Volume()
    print(name,'tray overlap mm3',overlap,flush=True)
    assert overlap<.0001
cq.exporters.export(T,str(root/'cad/01-snap.step'))
T.exportStl(str(root/'print/01-snap.stl'),tolerance=.025,angularTolerance=.11)
assembly=cq.Assembly(name='FE01-C')
for name,part,col in [('Graphite',tray,(.337,.345,.357)),('Light grey',face,(.796,.8,.788)),('Orange',index,(1,.333,0))]:
    assembly.add(part,name=name,color=cq.Color(*col))
assembly.export(str(root/'cad/FE01-C.step'))
for file in sorted((root/'print').glob('*.stl')):
    m=tm.load(file)
    assert m.is_volume and m.body_count==1 and m.is_watertight and abs(m.bounds[0,2])<.0001
    if file.name.startswith('01'):assert np.allclose(m.extents,[93,61.6,18.2])
    print(file.name,'mm',m.extents.round(3),'one watertight body on bed',flush=True)
if len(sys.argv)>1:
    board=cq.importers.importStep(sys.argv[1]).val().rotate((0,0,0),(0,0,1),90).translate((49,27.75,15.3))
    near=[]
    for s in board.Solids():
        bb=s.BoundingBox()
        if bb.zmin<18.21 and (bb.xmin<-34 or bb.xmax>34 or bb.ymin<-17 or bb.ymax>17 or bb.zmin<5):near.append(s)
    overlap=T.intersect(cq.Compound.makeCompound(near)).Volume()
    print(len(near),'nearby vendor solids, overlap mm3',overlap,flush=True)
    assert overlap<.0001
