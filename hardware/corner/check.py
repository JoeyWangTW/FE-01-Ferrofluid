import trimesh as tm
import numpy as np
from pathlib import Path
root=Path(__file__).resolve().parent
files=sorted((root/'print').glob('*.stl'))
assert len(files)==5
for f in files:
    m=tm.load(f)
    print(f.name,m.extents.round(3),'watertight',m.is_watertight,'bodies',m.body_count,flush=True)
    assert m.body_count==1 and m.is_volume and m.is_watertight
    assert abs(m.bounds[0,2])<1e-4
    if f.name.startswith('01'):assert np.allclose(m.extents,[93,61.6,18.2])
    if f.name.startswith('02'):assert np.allclose(m.extents,[88.9,58.2,16])
    if f.name.startswith('03'):assert np.allclose(m.extents,[7.98,10,5.7],atol=.01)
