import unreal
editor = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
assets = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
# Sample after tonemapping so the native-resolution HUD stays legible.
folder = '/Game/EARTHtotaled/Materials'
name = 'M_FieldDisplay'
path = folder+'/'+name
m = editor.load_asset(path) if editor.does_asset_exist(path) else assets.create_asset(name,folder,unreal.Material,unreal.MaterialFactoryNew())
lib.delete_all_material_expressions(m)
m.set_editor_property('material_domain', unreal.MaterialDomain.MD_POST_PROCESS)
m.set_editor_property('blendable_location', unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
scene = lib.create_material_expression(m, unreal.MaterialExpressionSceneTexture)
scene.set_editor_property('scene_texture_id', unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
shader = lib.create_material_expression(m, unreal.MaterialExpressionCustom)
entry = unreal.CustomInput()
entry.set_editor_property('input_name', 'Scene')
grain = lib.create_material_expression(m, unreal.MaterialExpressionScalarParameter)
grain.set_editor_property('parameter_name', 'Dither')
grain.set_editor_property('default_value', 0.0)
factor = unreal.CustomInput()
factor.set_editor_property('input_name', 'Dither')
shader.set_editor_property('inputs', [entry, factor])
shader.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
shader.set_editor_property('code', """
float2 view = GetViewportUV(Parameters);
float2 grid = float2(round(min(480.0, View.ViewSizeAndInvSize.y) * View.ViewSizeAndInvSize.x / View.ViewSizeAndInvSize.y), min(480.0, View.ViewSizeAndInvSize.y));
float2 pixel = floor(view * grid);
float2 uv = ClampSceneTextureUV(ViewportUVToSceneTextureUV((pixel + 0.5) / grid, 14), 14);
float3 color = saturate(SceneTextureLookup(uv, 14, true).rgb);
int2 p = int2(pixel) & 3;
int d = ((p.x & 1) ^ (p.y & 1))*8 + (p.y & 1)*4 + (((p.x >> 1) ^ (p.y >> 1)) & 1)*2 + (p.y >> 1);
float3 levels = float3(63.0, 63.0, 63.0);
return saturate(floor(color * levels + lerp(0.5, (d + 0.5)/16.0, Dither)) / levels);
""")
if not lib.connect_material_expressions(scene, 'Color', shader, 'Scene'):
    raise RuntimeError('Postprocess scene input disconnected')
if not lib.connect_material_expressions(grain, '', shader, 'Dither'):
    raise RuntimeError('Field display dither control disconnected')
lib.connect_material_property(shader, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.recompile_material(m)
editor.save_loaded_asset(m)
