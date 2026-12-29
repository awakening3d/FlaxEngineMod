import bpy
import os
import math
from mathutils import Vector, Quaternion, Matrix

OUT_PATH = r"N:\GaeaBuild\metaball.metaball"
PRECISION = 2   # 小数位数，可改

_PI = 3.141592653589793

# Blender (x,y,z) -> 导出 (-x, z, y)
_AXIS_MAT = Matrix((
    (-1.0, 0.0, 0.0),
    (0.0, 0.0, 1.0),
    (0.0, 1.0, 0.0),
))
_AXIS_MAT_INV = _AXIS_MAT.inverted()


def _fmt(val):
    return f"{val:.{PRECISION}f}"


def _fmt_vec(v):
    return f"{_fmt(v.x)}, {_fmt(v.y)}, {_fmt(v.z)}"


def _fmt_quat(q):
    return f"{_fmt(q.w)}, {_fmt(q.x)}, {_fmt(q.y)}, {_fmt(q.z)}"


def _convert_pos(v):
    return Vector((-v.x, v.z, v.y))


def _convert_scale(v):
    return Vector((v.x, v.z, v.y))


def _convert_quat(q):
    # 1. H 共轭：h = (-x, z, -y) 对旋转的变换
    R = q.to_matrix()
    H = Matrix((
        (-1.0, 0.0, 0.0),
        (0.0, 0.0, 1.0),
        (0.0, -1.0, 0.0),
    ))
    R2 = H @ R @ H.inverted()

    # 2. 左乘导入 ConvertRotation 的逆 R^-1（绕 X +90°）
    # 导入 ConvertRotation: R_import = RotationAxis(X, -PI/2), q_flax = R_import * q_export
    # 预乘 R^-1 抵消：R_import * (R^-1 * R2) = R2
    R_inv = Matrix.Rotation(math.pi * 0.5, 3, 'X')   # 绕 X +90°
    R3 = R_inv @ R2

    return R3.to_quaternion()


def _elem_volume(elem):
    r = elem.radius
    if elem.type == 'BALL':
        return (4.0 / 3.0) * _PI * r * r * r
    elif elem.type == 'CAPSULE':
        h = elem.size_x * 2.0
        return _PI * r * r * h + (4.0 / 3.0) * _PI * r * r * r
    elif elem.type == 'ELLIPSOID':
        return (4.0 / 3.0) * _PI * elem.size_x * elem.size_y * elem.size_z
    elif elem.type == 'CUBE':
        return (2.0 * elem.size_x) * (2.0 * elem.size_y) * (2.0 * elem.size_z)
    elif elem.type == 'PLANE':
        return (2.0 * elem.size_x) * (2.0 * elem.size_y) * (2.0 * r)
    return 0.0


def _object_trs(ob):
    loc = ob.location.copy()
    scale = ob.scale.copy()
    mode = ob.rotation_mode
    if mode == 'QUATERNION':
        rot = ob.rotation_quaternion.copy()
    elif mode == 'AXIS_ANGLE':
        aa = ob.rotation_axis_angle
        rot = Quaternion((aa[1], aa[2], aa[3]), aa[0])
    else:
        rot = ob.rotation_euler.to_quaternion()
    return loc, rot, scale


def _world_trs_from_channels(ob):
    loc = Vector((0.0, 0.0, 0.0))
    rot = Quaternion((1.0, 0.0, 0.0, 0.0))
    scale = Vector((1.0, 1.0, 1.0))
    chain = []
    cur = ob
    while cur is not None:
        chain.append(cur)
        cur = cur.parent
    chain.reverse()
    for node in chain:
        n_loc, n_rot, n_scale = _object_trs(node)
        loc = loc + rot @ Vector((
            n_loc.x * scale.x,
            n_loc.y * scale.y,
            n_loc.z * scale.z,
        ))
        rot = rot @ n_rot
        scale = Vector((
            scale.x * n_scale.x,
            scale.y * n_scale.y,
            scale.z * n_scale.z,
        ))
    return loc, rot, scale


def _elem_world_pos(elem, world_loc, world_rot, world_scale):
    co = elem.co
    scaled = Vector((
        co.x * world_scale.x,
        co.y * world_scale.y,
        co.z * world_scale.z,
    ))
    return world_loc + world_rot @ scaled


def _get_family_prefix(obj):
    return obj.name.split(".")[0]


def _collect_family(active_obj):
    prefix = _get_family_prefix(active_obj)
    family = [
        ob for ob in bpy.data.objects
        if ob.type == 'META' and _get_family_prefix(ob) == prefix
    ]
    family.sort(key=lambda o: ("." in o.name, o.name))
    return prefix, family


def _format_element(ob, elem, elem_index, world_loc, world_rot, world_scale, local_rot, local_scale):
    pos_world = _elem_world_pos(elem, world_loc, world_rot, world_scale)
    pos_out = _convert_pos(pos_world)
    rot_out = _convert_quat(local_rot)


    # 导出+导入组合后的净轴向对应：Flax local (X,Y,Z) = Blender local (X, Z, -Y)
    # 胶囊轴是 local X，置换下不变，所以看不出；plane 的薄向是 Blender local Z，
    # 会被搬到 local Y，于是在引擎里立起来。
    # 只在 plane 上补一个绕自身 local X 的 +90°，把薄向搬回 local Z。
    if elem.type == 'PLANE':
        rot_out = (rot_out @ Quaternion((1.0, 0.0, 0.0), math.pi * 0.5)).normalized()
        
        
        
    # 其它类型的局部轴是 H 置换过的，所以 scale 跟着 (x, z, y) 置换；
    # plane 的局部轴已经被上面那个 +90° 补回 Blender 原样，scale 就要写原值。
    if elem.type == 'PLANE':
        scale_out = local_scale
    else:
        scale_out = _convert_scale(local_scale)        
        

    stiffness = elem.stiffness
    if elem.use_negative:
        stiffness = -stiffness

    volume = _elem_volume(elem)

    prefix = (
        f"name: {elem.type.lower()}_{elem_index}, "
        f"type: {elem.type}, "
        f"position: {_fmt_vec(pos_out)}, "
        f"rotation: {_fmt_quat(rot_out)}, "
        f"scale: {_fmt_vec(scale_out)}, "
    )

    if elem.type == 'BALL':
        return prefix + (
            f"stiffness: {_fmt(stiffness)}, "    
            f"radius: {_fmt(elem.radius)}, "
            f"volume: {_fmt(volume)}"
        )
    elif elem.type == 'CAPSULE':
        return prefix + (
            f"stiffness: {_fmt(stiffness)}, "    
            f"radius: {_fmt(elem.radius)}, "
            f"size_x: {_fmt(elem.size_x)}, "
            f"volume: {_fmt(volume)}"
        )
    elif elem.type == 'ELLIPSOID':
        return prefix + (
            f"stiffness: {_fmt(stiffness)}, "    
            f"radius: {_fmt(elem.radius)}, "
            f"size_x: {_fmt(elem.size_x)}, "
            f"size_y: {_fmt(elem.size_y)}, "
            f"size_z: {_fmt(elem.size_z)}, "
            f"volume: {_fmt(volume)}"
        )
    elif elem.type == 'CUBE':
        return prefix + (
            f"stiffness: {_fmt(stiffness)}, "    
            f"radius: {_fmt(elem.radius)}, "
            f"size_x: {_fmt(elem.size_x)}, "
            f"size_y: {_fmt(elem.size_y)}, "
            f"size_z: {_fmt(elem.size_z)}, "
            f"volume: {_fmt(volume)}"
        )        
    elif elem.type == 'PLANE':
        return prefix + (
            f"stiffness: {_fmt(stiffness)}, "
            f"radius: {_fmt(elem.radius)}, "    
            f"size_x: {_fmt(elem.size_x)}, "
            f"size_y: {_fmt(elem.size_y)}, "
            f"volume: {_fmt(volume)}"
        )
    return None


def export_metaball_family(active_obj, filepath, precision=PRECISION):
    if active_obj.type != 'META':
        raise Exception(f"选中对象不是 Metaball：{active_obj.name}（类型 {active_obj.type}）")

    prefix, family = _collect_family(active_obj)
    base_obj = family[0]

    lines = []
    lines.append(f"family: {prefix}")
    lines.append(f"object_count: {len(family)}")
    lines.append(f"threshold: {_fmt(base_obj.data.threshold)}")
    lines.append("")

    elem_index = 0
    for ob in family:
        world_loc, world_rot, world_scale = _world_trs_from_channels(ob)
        local_loc, local_rot, local_scale = _object_trs(ob)
        for elem in ob.data.elements:
            line = _format_element(ob, elem, elem_index, world_loc, world_rot, world_scale, local_rot, local_scale)
            if line is None:
                lines.append(f"# skip {ob.name} element {elem_index}: type={elem.type}")
            else:
                lines.append(line)
            elem_index += 1

    os.makedirs(os.path.dirname(filepath), exist_ok=True)
    with open(filepath, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")

    print(f"=== Metaball 家族导出完成：{filepath} ===")
    print(f"家族：{prefix}，对象数：{len(family)}，元素总数：{elem_index}")
    return len(family), elem_index


# ==================== 弹窗逻辑 ====================
def run():
    obj = bpy.context.active_object
    if obj is None:
        bpy.context.window_manager.popup_menu(
            lambda s, c: s.layout.label(text="请先选中一个 Metaball 对象", icon='ERROR'),
            title="错误", icon='ERROR')
        return

    try:
        obj_count, elem_count = export_metaball_family(obj, OUT_PATH, PRECISION)

        def draw_popup(self, context):
            self.layout.label(text="导出成功！", icon='CHECKMARK')
            self.layout.separator()
            self.layout.label(text=f"路径: {OUT_PATH}", icon='FILE')
            self.layout.label(text=f"家族前缀: {obj.name.split('.')[0]}", icon='OBJECT_DATA')
            self.layout.label(text=f"对象数: {obj_count}, 元素总数: {elem_count}", icon='INFO')

        bpy.context.window_manager.popup_menu(draw_popup, title="完成", icon='INFO')

    except Exception as e:
        def draw_error(self, context):
            self.layout.label(text="导出失败！", icon='CANCEL')
            self.layout.separator()
            self.layout.label(text=str(e))

        bpy.context.window_manager.popup_menu(draw_error, title="错误", icon='ERROR')
        print(f"导出失败：{e}")


run()