"""Render the assembled enclosure in Blender 5 from the manufacturing STLs."""
import bpy, math, sys
inside='--inside' in sys.argv
from mathutils import Vector
from pathlib import Path
from math import pi
root=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.samples=28
scene.cycles.use_denoising=True
scene.render.resolution_x=1536
scene.render.resolution_y=1152
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.world=bpy.data.worlds.new('Soft studio')
scene.world.use_nodes=True
scene.world.node_tree.nodes.get('Background').inputs[0].default_value=(.59,.56,.54,1)
scene.world.node_tree.nodes.get('Background').inputs[1].default_value= .45
scene.view_settings.view_transform='AgX'
scene.view_settings.look='AgX - Medium High Contrast'
def mat(name,c,rough=.46,metallic=0):
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*c,1)
    m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(*c,1)
    p.inputs['Metallic'].default_value=metallic
    p.inputs['Roughness'].default_value=rough
    return m
bone=mat('Pale grey',(.597,.604,.584))
ash=mat('Graphite',(.078,.085,.093))
ink=mat('Carbon',(.012,.014,.014),.35)
iron=mat('Oxide',(.054,.06,.06),.28,.62)
alloy=mat('Alloy',(.68,.66,.61),.24,.94)
black=mat('Black',(.003,.003,.003))
orange=mat('Vermilion',(1,.117,.004))
ground=mat('Backdrop',(.72,.645,.577))
# Subtle, unpainted PEI grain. No raised labels or decorative geometry.
for m in (bone,ash,orange):
    t=m.node_tree
    p=t.nodes.get('Principled BSDF')
    tc=t.nodes.new('ShaderNodeTexCoord')
    noise=t.nodes.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value=4
    noise.inputs['Detail'].default_value=2.5
    bump=t.nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value=.19
    bump.inputs['Distance'].default_value=.058
    t.links.new(tc.outputs['Object'],noise.inputs['Vector'])
    t.links.new(noise.outputs['Fac'],bump.inputs['Height'])
    t.links.new(bump.outputs['Normal'],p.inputs['Normal'])
def seat(o,m,r=0):
    o.data.materials.append(m)
    if r:
        f=o.modifiers.new('Edge','BEVEL'); f.width=r; f.segments=3
        o.modifiers.new('Normals','WEIGHTED_NORMAL')
    return o
def cyl(x,y,z,r,h,m,b=.08,n=64):
    bpy.ops.mesh.primitive_cylinder_add(vertices=n,radius=r,depth=h,location=(x,y,z+h/2))
    return seat(bpy.context.object,m,b)
def box(x,y,z,w,d,h,m,b=.08):
    bpy.ops.mesh.primitive_cube_add(size=1,location=(x,y,z+h/2))
    o=bpy.context.object
    o.dimensions=(w,d,h)
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    return seat(o,m,b)

H=21.6
dz=0
def part(name,m,face=False,z=0):
    bpy.ops.wm.stl_import(filepath=str((other if name[0]=='0' else root)/'print'/(name+'.stl')))
    o=bpy.context.object
    if face:o.rotation_euler.x=pi
    o.location.z=z
    return seat(o,m,.065)
other=root.parent/'corner'
access='--access' in sys.argv
part('B-access-tray' if access else 'A-switch-tray',ash)
if inside:
    foil=mat('Pouch foil',(.55,.58,.61),.42,.72)
    tape=mat('Pack tape',(.77,.37,.014),.39,.15)
    box(-5.25,0,1.9,42.5,33,8.1,foil,1.25)
    box(17.5,0,1.91,4,32.98,8.08,tape,.85)
    for off in [-2.54,0,2.54]:
        box(-33.02,-7.8+off,5.25,3.94,.6,.5,alloy,.035)
else:
    part('02-light-gray',bone,True,H)
    part('03-orange',orange,True,H-.46)
    box(0,0,15.8+dz,69.2,50,3.8,ink,.34)
    box(0,0,13.7+dz,85.98,49.96,1.60,ink,1.0)
    cyl(-39,15,15.34+dz,1.8,.68,black)
    box(41.7,0,10.45+dz,3.32,8.95,4.35,alloy,.72)
    box(43.35,0,11.05+dz,.12,8.26,3.06,black)
    box(43.46,0,12.38+dz,.10,6.0,.44,iron)
def screen(image):
    bpy.ops.mesh.primitive_plane_add(size=2,location=(-3.08,.1,19.605+dz))
    o=bpy.context.object; o.scale=(28.8,21.6,1)
    m=bpy.data.materials.new('IPS'); m.use_nodes=True
    t=m.node_tree; tex=t.nodes.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(str(other/image))
    e=t.nodes.new('ShaderNodeEmission'); e.inputs[1].default_value=1.18
    t.links.new(tex.outputs[0],e.inputs[0]);t.links.new(e.outputs[0],t.nodes.get('Material Output').inputs[0])
    seat(o,m)
    return tex
if not inside:screen('fluid.png')

if access:
    # Connector illustration from the mechanical envelope. No lead routing implied.
    ceramic=mat('BAT',(.84,.79,.68))
    box(19.8,-19.84,10.3,4.25,4.2,3.4,ceramic,.17)
    box(19.8,-21.92,10.83,3.5,.15,2.3,ink,.04)
    for x in [19.18,20.43]:
        box(x,-21.15,11.7,.23,2.1,.23,alloy,.04)
    for obj in list(scene.objects):
        from mathutils import Matrix
        obj.matrix_world=Matrix.Translation((0,0,H)) @ Matrix.Rotation(pi,4,'Y') @ obj.matrix_world
    cover=part('B-cover',ash)
    cover.location=Vector((-86,8,0))
else:
    box(-39.22,-7.8,1.6,8.46,14,7.8,ink,.25)
    box(-44.85,-9.8,4,2.8,3,3,black,.14)
    for i in [-.9,-.3,.3,.9]:
        box(-46.24,-9.8+i,4.18,.08,.18,2.64,ink,.035)
bpy.ops.mesh.primitive_plane_add(size=2000,location=(0,0,-.04))
seat(bpy.context.object,ground)
def aim(o,target):
    o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
def light(x,y,z,p,w):
    bpy.ops.object.light_add(type='AREA',location=(x,y,z));o=bpy.context.object
    o.data.energy=p; o.data.shape='DISK';o.data.size=w;aim(o,(0,0,0))
light(-133,-66,190,570000,105)
light(55,104,165,307000,112)

light(-160,28,59,130000,80)
bpy.ops.object.camera_add(location=(-92,-172,306) if access else (-204,-199,143))
scene.camera=o=bpy.context.object
o.data.type='ORTHO'
o.data.ortho_scale=155 if access else 125
o.data.clip_end=1200
aim(o,(-12,0,10) if access else (0,0,10))
name='access' if access else 'switch'
if inside:
    name='inside'
    o.location=(-64,-110,379)
    o.data.ortho_scale=133
    aim(o,(0,0,8))
scene.render.filepath=str(root/(name+'.png'))
bpy.ops.render.render(write_still=True)
