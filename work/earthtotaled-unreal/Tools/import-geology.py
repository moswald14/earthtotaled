"""Selective Unreal import for the Faultline update."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
base = '/Game/EARTHtotaled'
assets = unreal.AssetToolsHelpers.get_asset_tools()
editor = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
lib = unreal.MaterialEditingLibrary
minerals = ['FaultShale', 'FaultIron', 'FaultGold']
tasks = []
for file in ['SM_SurveyBorer.obj', 'S_BorerPulse.wav', 'S_OreChime.wav', *['T_'+m+'.png' for m in minerals]]:
    task = unreal.AssetImportTask()
    task.filename = str(root/'ArtSource'/file)
    task.destination_path = base+'/Art'
    task.destination_name = Path(file).stem
    task.automated = task.save = task.replace_existing = True
    if file.endswith('.obj'):
        opts = unreal.FbxImportUI()
        opts.automated_import_should_detect_type = False
        opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        opts.import_materials = opts.import_textures = False
        data = opts.static_mesh_import_data
        data.combine_meshes = True
        data.auto_generate_collision = data.generate_lightmap_u_vs = data.convert_scene = data.build_nanite = False
        data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
        task.factory = unreal.FbxFactory()
        task.options = opts
    tasks.append(task)
assets.import_asset_tasks(tasks)
if any(not t.imported_object_paths for t in tasks):
    raise RuntimeError('Faultline source import failed')

def material(name):
    folder = base+'/Materials'
    path = folder+'/M_'+name
    m = editor.load_asset(path) if editor.does_asset_exist(path) else assets.create_asset('M_'+name, folder, unreal.Material, unreal.MaterialFactoryNew())
    lib.delete_all_material_expressions(m)
    return m

for name in minerals:
    tex = editor.load_asset(base+'/Art/T_'+name)
    tex.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
    editor.save_loaded_asset(tex)
    m = material(name)
    sample = lib.create_material_expression(m, unreal.MaterialExpressionTextureSample)
    sample.texture = tex
    lib.connect_material_property(sample, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR)
    roughness = lib.create_material_expression(m, unreal.MaterialExpressionConstant)
    roughness.r = .92 if name=='FaultShale' else .6
    lib.connect_material_property(roughness, '', unreal.MaterialProperty.MP_ROUGHNESS)
    glow = lib.create_material_expression(m, unreal.MaterialExpressionMultiply)
    glow.set_editor_property('const_b', .025 if name=='FaultShale' else .19)
    lib.connect_material_expressions(sample, 'RGB', glow, 'A')
    lib.connect_material_property(glow, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.recompile_material(m)
    editor.save_loaded_asset(m)

import runpy
runpy.run_path(str(root/'Tools/import-field-display.py'))
(root/'Saved/geology-ready.txt').write_text('Faultline assets imported.\n')
