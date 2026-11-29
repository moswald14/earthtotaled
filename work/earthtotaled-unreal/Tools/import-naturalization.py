"""Apply the woodland silhouettes and world-space weathering to the existing game materials."""
from pathlib import Path
import runpy
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
if '-ETMaterialsOnly' not in unreal.SystemLibrary.get_command_line():
    runpy.run_path(str(root/'Tools/import-outposts.py'), init_globals={
        'field_models': ['Pine', 'PineB', 'Birch', 'Tree', 'Fern', 'Shrub', 'Stump', 'BladePatch', 'RoadWeed'],
        'ringline': True})
editor = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
lib = unreal.MaterialEditingLibrary
base = unreal.MaterialProperty.MP_BASE_COLOR
wpo = unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET
tag = 'EARTHtotaled landscape variation'
art='/Game/EARTHtotaled/Art'

# DryGround is a distinct material retained by older cooked worlds. Normalize its
# soil samples after reimport. Keep the clay and salt shoreline masks on the terrain.
soil_tasks=[]
for name in ('T_ReliefGround_BaseColor','T_ReliefGround_Normal','T_ReliefGround_Roughness','T_CrackedSilt'):
    task=unreal.AssetImportTask()
    task.filename=str(root/'ArtSource'/(name+'.png'))
    task.destination_path=art
    task.destination_name=name
    task.automated=task.save=task.replace_existing=True
    soil_tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(soil_tasks)
if any(not task.imported_object_paths for task in soil_tasks): raise RuntimeError('Incomplete soil texture import')
soil={}
for suffix in ('BaseColor','Normal','Roughness'):
    tex=editor.load_asset(art+'/T_ReliefGround_'+suffix)
    tex.set_editor_property('srgb',suffix=='BaseColor')
    tex.set_editor_property('filter',unreal.TextureFilter.TF_DEFAULT)
    if suffix=='Normal':tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP)
    editor.save_loaded_asset(tex)
    soil[suffix]=tex
dry=editor.load_asset('/Game/EARTHtotaled/Materials/M_DryGround')
visited=set()
bound=set()
def bind_soil(node):
    if not node or node.get_path_name() in visited: return
    visited.add(node.get_path_name())
    if isinstance(node,unreal.MaterialExpressionTextureSample):
        tex=node.get_editor_property('texture')
        if tex:
            for suffix,replacement in soil.items():
                if tex.get_name() in ('T_Ground_'+suffix,'T_ReliefGround_'+suffix):
                    node.set_editor_property('texture',replacement)
                    if node.get_editor_property('texture')==replacement:bound.add(suffix)
                    return
    for source in lib.get_inputs_for_material_expression(dry,node):bind_soil(source)
for prop in (base,unreal.MaterialProperty.MP_ROUGHNESS,unreal.MaterialProperty.MP_NORMAL):
    bind_soil(lib.get_material_property_input_node(dry,prop))
lib.recompile_material(dry)
editor.save_loaded_asset(dry)
if bound!=set(soil): raise RuntimeError('Terrain is missing its matched soil texture connections: '+str(bound))

def world_position(mat):
    n = lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition)
    n.set_editor_property('world_position_shader_offset', unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    return n

def variation(name, prop, inputs, code):
    mat = editor.load_asset('/Game/EARTHtotaled/Materials/M_'+name)
    if not mat: raise RuntimeError('Missing material '+name)
    old = lib.get_material_property_input_node(mat, prop)
    label=tag if prop==base else 'EARTHtotaled weather-driven breeze'
    if old and old.get_editor_property('desc') == label: return
    if prop==wpo and old and old.get_editor_property('desc')==tag:
        for source in lib.get_inputs_for_material_expression(mat,old):
            lib.delete_material_expression(mat,source)
        lib.delete_material_expression(mat,old)
        old=None
    node = lib.create_material_expression(mat, unreal.MaterialExpressionCustom)
    node.set_editor_property('desc', label)
    node.set_editor_property('description', 'Landscape variation' if prop == base else 'Canopy breeze')
    node.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    sources = inputs(mat,old)
    names = []
    for key, _, _ in sources:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name',key)
        names.append(pin)
    node.set_editor_property('inputs',names)
    node.set_editor_property('code',code)
    for key, expr, output in sources:
        if not lib.connect_material_expressions(expr,output,node,key): raise RuntimeError(name+' input '+key)
    if not lib.connect_material_property(node,'',prop): raise RuntimeError(name+' output')
    if prop == wpo: mat.set_editor_property('max_world_position_offset_displacement', 6.0)
    lib.recompile_material(mat)
    if not editor.save_loaded_asset(mat): raise RuntimeError('Could not save '+name)

variation('DryGround',base,lambda m,old: [
    ('Albedo',old,''), ('Tone',lib.create_material_expression(m,unreal.MaterialExpressionVertexColor),'B')],
    'return Albedo * lerp(float3(0.79,0.84,0.80),float3(1.16,1.08,0.98),saturate(Tone));')
for name in ['Concrete','Asphalt']:
    variation(name,base,lambda m,old: [('Albedo',old,''),('Site',world_position(m),'')],'''
        float a=sin(Site.x*.00063+sin(Site.y*.00047)*2.7+Site.z*.0018);
        float b=sin(Site.y*.00115+Site.x*.00029+sin(Site.x*.0013)*1.8);
        return Albedo * lerp(float3(.85,.86,.80),float3(1.07,1.04,1.01),saturate(.54+.32*a+.19*b));
    ''')
folder='/Game/EARTHtotaled/Materials'
wind_path=folder+'/MPC_WoodlandWind'
if editor.does_asset_exist(wind_path): wind=editor.load_asset(wind_path)
else:
    wind=unreal.AssetToolsHelpers.get_asset_tools().create_asset('MPC_WoodlandWind',folder,unreal.MaterialParameterCollection,unreal.MaterialParameterCollectionFactoryNew())
    strength=unreal.CollectionScalarParameter()
    strength.set_editor_property('parameter_name','Strength')
    strength.set_editor_property('default_value',.26)
    wind.set_editor_property('scalar_parameters',[strength])
    if not editor.save_loaded_asset(wind): raise RuntimeError('Could not save woodland wind')
def weather_wind(mat):
    n=lib.create_material_expression(mat,unreal.MaterialExpressionCollectionParameter)
    n.set_editor_property('collection',wind)
    n.set_editor_property('parameter_name','Strength')
    return n

for name in ['GreenBlade','DryBlade','Pine','Leaf']:
    grass = name in ('GreenBlade','DryBlade')
    variation(name,wpo,lambda m,_: [
        ('Site',world_position(m),''),
        ('Local',lib.create_material_expression(m,unreal.MaterialExpressionPreSkinnedPosition),''),
        ('Seconds',lib.create_material_expression(m,unreal.MaterialExpressionTime),''),
        ('Strength',weather_wind(m),'')],'''
        float crest=dot(Site.xy,float2(.87,.38));
        float wave=sin(crest*.0017-Seconds*1.35)+.33*sin(crest*.0041-Seconds*2.4+Site.z*.002);
        float weight=saturate(Local.z/SWAY_HEIGHT);
        float breeze=saturate(Strength);
        float2 downwind=normalize(float2(125.+210.*breeze,65.));
        return float3(downwind,.05)*wave*weight*SWAY_DISTANCE*(.38+.70*breeze);
    '''.replace('SWAY_HEIGHT','55.' if grass else '240.').replace('SWAY_DISTANCE','2.0' if grass else '3.5'))
unreal.log('ET_NATURALIZATION_ART_READY')
