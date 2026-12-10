from pathlib import Path
import unreal
import runpy

root = Path(unreal.Paths.project_dir()).resolve()
field_models = ['WardenShell', 'WardenHead', 'WardenFan']
exec(compile((root/'Tools/import-outposts.py').read_text(), 'import-outposts.py', 'exec'))
runpy.run_path(str(root/'Tools/import-handling.py'),init_globals={'pose_only': True})
unreal.log_warning('ET_WARDEN_READY')
