import unreal

def bake_landscape_z_scale_to_height():
    # --------------------------手动填写你的地形Z缩放值--------------------------
    MANUAL_Z_SCALE = 50.0
    # --------------------------------------------------------------------------
    editor_sub = unreal.EditorActorSubsystem()
    selected_list = editor_sub.get_selected_level_actors()
    land_target = None

    # 筛选地形Actor
    for act in selected_list:
        class_name = act.get_class().get_name()
        if class_name == "Landscape":
            land_target = act
            break
    if not land_target:
        unreal.log_error("请先选中场景里的Landscape地形Actor！")
        return

    # 手动遍历所有组件，筛选LandscapeComponent
    target_components = []
    # 遍历世界所有Actor
    world = unreal.EditorLevelLibrary.get_editor_world()
    all_scene_actors = world.get_all_actors()
    for each_actor in all_scene_actors:
        # 获取该Actor全部组件
        all_comp = each_actor.get_all_components()
        for comp in all_comp:
            # 判断是否是地形分片组件
            if comp.get_class().get_name() == "LandscapeComponent":
                owner_actor = comp.get_owner()
                if owner_actor == land_target:
                    target_components.append(comp)
    
    if len(target_components) == 0:
        unreal.log_error("未找到地形分片组件，脚本退出")
        return
    unreal.log(f"找到 {len(target_components)} 个地形分片，开始烘焙，缩放系数：{MANUAL_Z_SCALE}")

    # 事务，支持撤销
    with unreal.ScopedEditorTransaction("Bake Landscape Z Scale Into Height Data"):
        for comp in target_components:
            comp_info = comp.get_component_info()
            section_size = comp_info.section_size
            vert_size = section_size + 1
            # 遍历所有顶点高度
            for y in range(vert_size):
                for x in range(vert_size):
                    old_h = comp.get_height(x, y)
                    new_h = old_h * MANUAL_Z_SCALE
                    comp.set_height(x, y, new_h)
            comp.mark_heightmap_edited()
            comp.apply_heightmap_changes()
        
        # 重置地形Actor缩放为(1,1,1)
        old_tf = land_target.get_actor_transform()
        vec_identity = unreal.Vector(1.0, 1.0, 1.0)
        new_tf = unreal.Transform(old_tf.translation, old_tf.rotation, vec_identity)
        land_target.set_actor_transform(new_tf, False, False)

    unreal.log_success("烘焙完成！缩放已塌陷至地形高程数据，Actor缩放已重置为1,1,1")

bake_landscape_z_scale_to_height()