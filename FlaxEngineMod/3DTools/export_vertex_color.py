import bpy
import os
from mathutils import Vector

OUT_PATH = r"N:\GaeaBuild\cave.obj"
COLOR_ATTR_NAME = "Color"

def export_full_obj(obj, filepath, color_name):
    # 1. 复制并应用变换
    obj_copy = obj.copy()
    obj_copy.data = obj.data.copy()
    bpy.context.collection.objects.link(obj_copy)
    
    bpy.context.view_layer.objects.active = obj_copy
    obj_copy.select_set(True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    obj_copy.select_set(False)

    depsgraph = bpy.context.evaluated_depsgraph_get()
    obj_eval = obj_copy.evaluated_get(depsgraph)
    me = obj_eval.to_mesh()
    
    if color_name not in me.color_attributes:
        raise Exception(f"找不到颜色属性：{color_name}")
    col = me.color_attributes[color_name]
    
    # 开启 UV 支持（如果有的话）
    uv_layer = me.uv_layers.active
    has_uv = uv_layer is not None
    
    me.calc_loop_triangles()
    
    out_verts = []
    out_norms = []
    out_colors = []
    out_uvs = []
    out_faces = []
    
    for tri in me.loop_triangles:
        face_indices = []
        for loop_index in tri.loops:
            loop = me.loops[loop_index]
            v = me.vertices[loop.vertex_index]
            
            # --- 位置 ---
            co = v.co
            out_x = -co.x
            out_y = co.z
            out_z = co.y
            
            # --- 法线 ---
            try:
                no = me.corner_normals[loop_index].vector
            except Exception:
                no = tri.normal
            out_nx = -no.x
            out_ny = no.z
            out_nz = no.y
            n_vec = Vector((out_nx, out_ny, out_nz)).normalized()
            
            # === 唯一修改：纯线性取值 + 溢出钳制 ===
            if col.domain == 'CORNER':
                c = col.data[loop_index].color
            else:
                c = col.data[loop.vertex_index].color
                
            # 提取原始线性值
            cr, cg, cb = float(c[0]), float(c[1]), float(c[2])
            
            # 强制钳制在 0.0 ~ 1.0 之间。
            # Blender 里看着平滑但导出变黑，100% 是因为这些区域有负数值
            # 负数写入文本后再进引擎，就会直接变成死黑。
            cr = max(0.0, min(1.0, cr))
            cg = max(0.0, min(1.0, cg))
            cb = max(0.0, min(1.0, cb))
            # ========================================

            # --- UV (如果有) ---
            if has_uv:
                uv = uv_layer.data[loop_index].uv
                uv_u, uv_v = float(uv.x), -float(uv.y) 
            else:
                uv_u, uv_v = 0.0, 0.0

            # 写入数据（不合并，每次遍历直接追加）
            idx = len(out_verts) + 1
            out_verts.append((out_x, out_y, out_z))
            out_norms.append((n_vec.x, n_vec.y, n_vec.z))
            out_colors.append((cr, cg, cb))
            out_uvs.append((uv_u, uv_v))
            face_indices.append(idx)
            
        out_faces.append(face_indices)

    # --- 写入文件 ---
    with open(filepath, "w", encoding="utf-8") as f:
        f.write(f"o {obj.name}\n")
        
        # 顶点位置和颜色
        for i, v in enumerate(out_verts):
            c = out_colors[i]
            f.write(f"v {v[0]:.6f} {v[1]:.6f} {v[2]:.6f} {c[0]:.6f} {c[1]:.6f} {c[2]:.6f}\n")
            
        # 法线
        for n in out_norms:
            f.write(f"vn {n[0]:.6f} {n[1]:.6f} {n[2]:.6f}\n")
            
        # 贴图坐标
        for uv in out_uvs:
            f.write(f"vt {uv[0]:.6f} {uv[1]:.6f}\n")
            
        # 独立顶点色
        for i, c in enumerate(out_colors):
            f.write(f"vc {c[0]:.6f} {c[1]:.6f} {c[2]:.6f}\n")

        # 面数据 (v/vt/vn 格式)
        for face in out_faces:
            f.write(f"f {face[0]}/{face[0]}/{face[0]} {face[1]}/{face[1]}/{face[1]} {face[2]}/{face[2]}/{face[2]}\n")

    obj_eval.to_mesh_clear()
    bpy.data.objects.remove(obj_copy, do_unlink=True)
    print(f"=== 导出完成：{filepath} ===")
    print(f"顶点数：{len(out_verts)}（全展开顶点），面数：{len(out_faces)}")

# ==================== 弹窗逻辑 ====================
if bpy.context.active_object:
    try:
        export_full_obj(bpy.context.active_object, OUT_PATH, COLOR_ATTR_NAME)
        
        # 成功弹窗
        def draw_popup(self, context):
            self.layout.label(text="导出成功！", icon='CHECKMARK')
            self.layout.separator()
            self.layout.label(text=f"路径: {OUT_PATH}", icon='FILE')
        
        bpy.context.window_manager.popup_menu(draw_popup, title="完成", icon='INFO')
        
    except Exception as e:
        # 失败弹窗
        def draw_error(self, context):
            self.layout.label(text="导出失败！", icon='CANCEL')
            self.layout.separator()
            self.layout.label(text=str(e))
            
        bpy.context.window_manager.popup_menu(draw_error, title="错误", icon='ERROR')
        print(f"导出失败：{e}")
else:
    print("请先选中一个物体")