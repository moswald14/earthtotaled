"""Cut limestone for public buildings, using the game's 4K mineral texture set."""
import unreal

editor=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
folder='/Game/EARTHtotaled/Materials'
path=folder+'/M_CivicStone'
m=editor.load_asset(path) if editor.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    'M_CivicStone',folder,unreal.Material,unreal.MaterialFactoryNew())
lib=unreal.MaterialEditingLibrary
lib.delete_all_material_expressions(m)
for suffix,prop,output in [('BaseColor',unreal.MaterialProperty.MP_BASE_COLOR,'RGB'),
                           ('Normal',unreal.MaterialProperty.MP_NORMAL,'RGB'),
                           ('Roughness',unreal.MaterialProperty.MP_ROUGHNESS,'R')]:
    sample=lib.create_material_expression(m,unreal.MaterialExpressionTextureSample)
    sample.texture=editor.load_asset('/Game/EARTHtotaled/Art/T_ReliefConcrete_'+suffix)
    if not sample.texture: raise RuntimeError('Missing concrete '+suffix)
    sample.sampler_type={'BaseColor':unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                         'Normal':unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
                         'Roughness':unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR}[suffix]
    if suffix=='BaseColor':
        warm=lib.create_material_expression(m,unreal.MaterialExpressionConstant3Vector)
        warm.constant=unreal.LinearColor(.62,.51,.36,1)
        mix=lib.create_material_expression(m,unreal.MaterialExpressionLinearInterpolate)
        mix.set_editor_property('const_alpha',.45)
        lib.connect_material_expressions(sample,'RGB',mix,'A')
        lib.connect_material_expressions(warm,'RGB',mix,'B')
        lib.connect_material_property(mix,'',prop)
    else: lib.connect_material_property(sample,output,prop)
lib.set_material_usage(m,unreal.MaterialUsage.MATUSAGE_NANITE)
lib.recompile_material(m)
editor.save_loaded_asset(m)
