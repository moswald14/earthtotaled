"""Import the four human silhouettes, both allies and the two walker uniforms."""
from pathlib import Path
import runpy
import unreal

scripts=Path(unreal.Paths.project_dir()).resolve()/'Tools'
surfaces='WatchTwill IndigoWool YardDuck BootLeather FieldSkin'.split()
runpy.run_path(str(scripts/'import-outposts.py'),init_globals={'city_characters':True})
runpy.run_path(str(scripts/'import-handling.py'),init_globals={'pose_only':True,'motion_kinds':surfaces})
unreal.log('ET_CITY_CHARACTERS_READY')
