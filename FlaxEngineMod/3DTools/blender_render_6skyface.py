#
#
# 在blender里输出天空盒的 6 个方向，用于生成cubemap
#
# dx生成cubemap命令:
# texassemble cube -o skylight.dds px.png nx.png py.png ny.png pz.png nz.png -y
#
# 调试查看交叉图: texassemble h-cross -o debug_cross.png skylight.dds -y
#
#

import bpy
import os
import math
from mathutils import Vector, Matrix

output_dir = r"D:\tmp"
res = 128
os.makedirs(output_dir, exist_ok=True)

for obj in list(bpy.data.objects):
    if obj.name.startswith("CubeCam"):
        bpy.data.objects.remove(obj, do_unlink=True)

bpy.ops.object.camera_add(location=(0, 0, 0))
cam = bpy.context.active_object
cam.name = "CubeCam"
cam.data.lens_unit = 'FOV'
cam.data.angle = math.pi / 2.0
cam.data.sensor_fit = 'HORIZONTAL'

scene = bpy.context.scene
scene.render.resolution_x = res
scene.render.resolution_y = res
scene.render.image_settings.file_format = 'PNG'
scene.camera = cam

def make_cam_matrix(forward, up):
    """构造相机世界矩阵: 本地 -Z 看向 forward, 本地 +Y 对齐 up"""
    f = Vector(forward).normalized()
    u = Vector(up).normalized()
    # 本地 Z = -forward
    z = -f
    x = u.cross(z).normalized()
    y = z.cross(x).normalized()
    return Matrix((
        (x.x, y.x, z.x, 0.0),
        (x.y, y.y, z.y, 0.0),
        (x.z, y.z, z.z, 0.0),
        (0.0, 0.0, 0.0, 1.0),
    ))

# Blender 世界: +X 右, +Y 前, +Z 上
# D3D cubemap 六面 (forward, up):  up 是图像在世界中的"上"方向
# 按 DirectX 约定:
faces = [
    # name, forward(看的方向), image-up(图像上方向对应的世界轴)
    ("px", ( 1, 0, 0), (0, 0, 1)),   # +X面: 看右, 图像上=+Z
    ("nx", (-1, 0, 0), (0, 0, 1)),   # -X面: 看左, 图像上=+Z
    ("py", ( 0, 0, 1), (0,-1, 0)),   # +Y面: 看天顶(+Z), 图像上=-Y
    ("ny", ( 0, 0,-1), (0, 1, 0)),   # -Y面: 看地面(-Z), 图像上=+Y
    ("pz", ( 0, 1, 0), (0, 0, 1)),   # +Z面: 看前(+Y), 图像上=+Z
    ("nz", ( 0,-1, 0), (0, 0, 1)),   # -Z面: 看后(-Y), 图像上=+Z
]

for name, fwd, up in faces:
    cam.matrix_world = make_cam_matrix(fwd, up)
    filepath = os.path.join(output_dir, f"{name}.png")
    scene.render.filepath = filepath
    bpy.ops.render.render(write_still=True)
    print(f"渲染完成: {filepath}")

print("done ->", output_dir)