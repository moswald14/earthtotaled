from pathlib import Path
import runpy

cityscapes = True
source = Path(__file__).with_name('import-outposts.py')
runpy.run_path(str(source.with_name('civic-stone.py')))
exec(compile(source.read_text(), str(source), 'exec'))
