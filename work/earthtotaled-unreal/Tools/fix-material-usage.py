import unreal
import os
from pathlib import Path
assets=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
editing=unreal.MaterialEditingLibrary
required=(unreal.MaterialUsage.MATUSAGE_NANITE,unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
folder='/Game/EARTHtotaled/Materials'
selected=os.environ.get('ET_MATERIAL_NAMES','').split()
paths=[folder+'/M_'+name for name in selected] if selected else assets.list_assets(folder,recursive=True)
for path in paths:
    material=assets.load_asset(path)
    if not isinstance(material,unreal.Material):
        continue
    missing=[usage for usage in required if not editing.has_material_usage(material,usage)]
    if missing:
        for usage in missing:
            editing.set_base_material_usage(material,usage,True)
        editing.recompile_material(material)
        if not assets.save_loaded_asset(material,False):
            raise RuntimeError(path)
        unreal.log_warning('ET_MATERIAL_FIXED '+str(path))
(Path(unreal.Paths.project_saved_dir())/'material-usage-ready.txt').write_text('Nanite and instanced mesh material permutations saved.\n')
unreal.log('ET_MATERIAL_USAGE_READY')
