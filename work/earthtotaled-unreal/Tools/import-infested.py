from pathlib import Path
import runpy
import unreal
root=Path(unreal.Paths.project_dir()).resolve()
runpy.run_path(str(root/'Tools/import-outposts.py'),init_globals={'field_models':['InfestedRabbit','ReclamationBell','FieldBicycle']})
for key in ('RailHorn','CrossingBell','ShieldPing','SuitImpact','AlertWorker','AlertStag','AlertHare'):
    task=unreal.AssetImportTask()
    task.filename=str(root/'ArtSource'/('S_'+key+'.wav'))
    task.destination_path='/Game/EARTHtotaled/Art'
    task.automated=task.save=task.replace_existing=True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    if not task.imported_object_paths:raise RuntimeError('Missing '+key)
unreal.log('INFESTED_ASSETS_READY')
