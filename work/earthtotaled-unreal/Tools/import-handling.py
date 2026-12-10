"""Import four first-person props and derive motion variants of the existing actor materials."""
from pathlib import Path
import unreal

root=Path(unreal.Paths.project_dir()).resolve()
editor=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.MaterialEditingLibrary
props=('SM_FieldLoadGlove','SM_FieldMagazine','SM_FieldShell','SM_FieldSpeedloader')
for name in (() if globals().get('pose_only') else props):
    task=unreal.AssetImportTask();task.filename=str(root/'ArtSource'/(name+'.obj'));task.destination_path='/Game/EARTHtotaled/Art'
    task.destination_name=name;task.automated=True;task.replace_existing=True;task.save=True
    task.factory=unreal.FbxFactory();options=unreal.FbxImportUI();options.automated_import_should_detect_type=False
    options.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
    options.import_as_skeletal=False;options.import_materials=False;options.import_textures=False
    data=options.static_mesh_import_data;data.combine_meshes=True;data.auto_generate_collision=False
    data.generate_lightmap_u_vs=False;data.convert_scene=False;data.build_nanite=False
    data.normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    task.options=options;tools.import_asset_tasks([task])
    if not task.imported_object_paths:raise RuntimeError(name)
code=(root/'Tools/combat-pose.hlsl').read_text()
materials='/Game/EARTHtotaled/Materials/'
for kind in globals().get('motion_kinds','AlloyHull Bark Canvas Carapace CircuitLight DarkMetal Glass Gold Hide Pallor Plaster ResinLight RotCloth Rubber Rust Steel'.split()):
    name=materials+'Motion/M_'+kind
    mat=editor.load_asset(name) if editor.does_asset_exist(name) else editor.duplicate_asset(materials+'M_'+kind,name)
    prop=unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET
    shader=lib.get_material_property_input_node(mat,prop)
    if not shader:
        shader=lib.create_material_expression(mat,unreal.MaterialExpressionCustom)
        shader.set_editor_property('description','Field encounter motion')
        shader.set_editor_property('output_type',unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        sources=[('Local',lib.create_material_expression(mat,unreal.MaterialExpressionPreSkinnedPosition))]
        for key,index,typ in [('Motion',0,unreal.MaterialExpressionVectorParameter),('Rig',3,unreal.MaterialExpressionScalarParameter),('Frame',4,unreal.MaterialExpressionVectorParameter)]:
            expr=lib.create_material_expression(mat,typ);expr.set_editor_property('parameter_name','ET'+key)
            expr.set_editor_property('use_custom_primitive_data',True);expr.set_editor_property('primitive_data_index',index)
            sources.append((key,expr))
        pins=[]
        for key,expr in sources:
            pin=unreal.CustomInput();pin.set_editor_property('input_name',key);pins.append(pin)
        shader.set_editor_property('inputs',pins)
        for key,expr in sources:
            if not lib.connect_material_expressions(expr,'',shader,key):raise RuntimeError(key)
        if not lib.connect_material_property(shader,'',prop):raise RuntimeError(name)
    # The default RGB output omits the fourth value, which controls the walker's fall.
    frame=next((node for node in lib.get_inputs_for_material_expression(mat,shader)
                if isinstance(node,unreal.MaterialExpressionVectorParameter)
                and str(node.get_editor_property('parameter_name'))=='ETFrame'),None)
    if not frame or not lib.connect_material_expressions(frame,'RGBA',shader,'Frame'):
        raise RuntimeError('Cannot connect the four pose values in '+name)
    shader.set_editor_property('code',code);mat.set_editor_property('max_world_position_offset_displacement',65)
    lib.recompile_material(mat)
    if not editor.save_loaded_asset(mat):raise RuntimeError(name)
unreal.log_warning('ET_HANDLING_READY')
