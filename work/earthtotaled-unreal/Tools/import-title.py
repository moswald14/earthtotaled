"""Import the approved native title art. Run inside the Unreal Editor.

The optional purchased soundtrack stays outside public source control. Set
EARTH_TITLE_MUSIC_WAV or provide ArtSource/Private/S_TitleOpening.wav locally.
An absent recording leaves an existing imported sound untouched.
"""
from pathlib import Path
import hashlib
import json
import os
import runpy
import wave

import unreal


ROOT = Path(unreal.Paths.project_dir()).resolve()
DESTINATION = '/Game/EARTHtotaled/Title'
ART = ROOT / 'ArtSource' / 'Title'
SHADER = ROOT / 'Tools' / 'title-globe.hlsl'
SCALARS = {
    'CenterLongitude': -35.0,
    'CenterLatitude': 10.0,
    'AnimationTime': 0.0,
    'AnimateConflict': 1.0,
}


def require_source(path):
    if not path.is_file() or path.stat().st_size == 0:
        raise RuntimeError('Required title source is missing or empty: ' + str(path))


def validate_wave(path):
    """Reject invalid/truncated present sources before touching imported assets."""
    try:
        with wave.open(str(path), 'rb') as recording:
            frames = recording.getnframes()
            channels = recording.getnchannels()
            rate = recording.getframerate()
            if recording.getcomptype() != 'NONE' or recording.getsampwidth() != 2:
                raise ValueError('expected uncompressed 16-bit PCM WAV')
            if channels not in (1, 2) or not 8000 <= rate <= 192000 or frames <= 0:
                raise ValueError('invalid channel count, rate or empty recording')
            remaining = frames
            while remaining:
                count = min(remaining, 65536)
                if len(recording.readframes(count)) != count * channels * 2:
                    raise ValueError('truncated PCM frame data')
                remaining -= count
            return {'channels': channels, 'sample_rate': rate, 'frames': frames,
                    'duration_seconds': frames / rate}
    except (OSError, EOFError, ValueError, wave.Error) as error:
        raise RuntimeError('Invalid title soundtrack ' + str(path) + ': ' + str(error)) from error


def main():
    sources = [('T_TitleWordmark', ART / 'T_TitleWordmark.png'),
               ('T_TitleEarthSurface', ART / 'T_TitleEarthSurface.jpg')]
    for _, path in sources:
        require_source(path)
    require_source(SHADER)
    shader_code = SHADER.read_text(encoding='utf-8')
    configured_music = os.environ.get('EARTH_TITLE_MUSIC_WAV', '').strip()
    music_source = (Path(configured_music).expanduser().resolve() if configured_music
                    else ROOT / 'ArtSource' / 'Private' / 'S_TitleOpening.wav')
    music_info = validate_wave(music_source) if music_source.is_file() else None

    editor = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    library = unreal.MaterialEditingLibrary
    if not editor.does_directory_exist(DESTINATION):
        if not editor.make_directory(DESTINATION):
            raise RuntimeError('Could not create title asset directory')

    tasks = []
    import_sources = sources + ([('S_TitleOpening', music_source)] if music_info else [])
    for name, source in import_sources:
        task = unreal.AssetImportTask()
        task.filename = str(source)
        task.destination_path = DESTINATION
        task.destination_name = name
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)
    tools.import_asset_tasks(tasks)
    for task in tasks:
        if not task.imported_object_paths:
            raise RuntimeError('Title asset import failed: ' + task.filename)

    def save(asset):
        if not editor.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError('Could not save title asset: ' + asset.get_path_name())

    imported = {}
    for name, _ in sources:
        texture = editor.load_asset(DESTINATION + '/' + name)
        if not isinstance(texture, unreal.Texture2D):
            raise RuntimeError('Title texture did not import as Texture2D: ' + name)
        texture.set_editor_property('srgb', True)
        texture.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
        texture.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        texture.set_editor_property('never_stream', True)
        texture.set_editor_property('filter', unreal.TextureFilter.TF_BILINEAR)
        texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        texture.set_editor_property('address_x', unreal.TextureAddress.TA_WRAP
                                    if name == 'T_TitleEarthSurface' else unreal.TextureAddress.TA_CLAMP)
        texture.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
        save(texture)
        imported[name] = texture

    material_path = DESTINATION + '/M_TitleGlobe'
    if editor.does_asset_exist(material_path):
        material = editor.load_asset(material_path)
        if not isinstance(material, unreal.Material):
            raise RuntimeError('M_TitleGlobe exists but is not a Material')
    else:
        material = tools.create_asset('M_TitleGlobe', DESTINATION, unreal.Material,
                                      unreal.MaterialFactoryNew())
        if not material:
            raise RuntimeError('Could not create title globe material')
    library.delete_all_material_expressions(material)
    material.set_editor_property('material_domain', unreal.MaterialDomain.MD_SURFACE)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property('two_sided', True)
    material.set_editor_property('disable_depth_test', True)

    def expression(kind, **properties):
        node = library.create_material_expression(material, kind)
        if not node:
            raise RuntimeError('Could not create title material expression: ' + str(kind))
        for key, value in properties.items():
            node.set_editor_property(key, value)
        return node

    uv = expression(unreal.MaterialExpressionTextureCoordinate)
    texture_object = expression(unreal.MaterialExpressionTextureObjectParameter,
                                parameter_name='EarthTexture',
                                texture=imported['T_TitleEarthSurface'],
                                sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    input_nodes = [('UV', uv), ('EarthTexture', texture_object)]
    for name, default in SCALARS.items():
        node = expression(unreal.MaterialExpressionScalarParameter,
                          parameter_name=name, default_value=default)
        input_nodes.append((name, node))
    shader = expression(unreal.MaterialExpressionCustom,
                        description='EARTHtotaled title globe',
                        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT4,
                        code=shader_code)
    pins = []
    for name, _ in input_nodes:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    shader.set_editor_property('inputs', pins)
    for name, node in input_nodes:
        if not library.connect_material_expressions(node, '', shader, name):
            raise RuntimeError('Cannot connect title shader input: ' + name)

    # Custom float4 output is split explicitly; Canvas reads emissive RGB and
    # translucent opacity. No scene lighting, WebBrowser module or post effect.
    for property_name, channels in (
            (unreal.MaterialProperty.MP_EMISSIVE_COLOR, (True, True, True, False)),
            (unreal.MaterialProperty.MP_OPACITY, (False, False, False, True))):
        mask = expression(unreal.MaterialExpressionComponentMask,
                          **dict(zip(('r', 'g', 'b', 'a'), channels)))
        inputs = list(library.get_material_expression_input_names(mask))
        input_name = 'Input' if 'Input' in inputs else (str(inputs[0]) if inputs else '')
        if not library.connect_material_expressions(shader, '', mask, input_name):
            raise RuntimeError('Cannot split title shader color/opacity')
        if not library.connect_material_property(mask, '', property_name):
            raise RuntimeError('Cannot connect title material output: ' + str(property_name))
    library.recompile_material(material)
    save(material)

    sound_path = DESTINATION + '/S_TitleOpening'
    music_status = 'missing'
    if music_info:
        sound = editor.load_asset(sound_path)
        if not isinstance(sound, unreal.SoundWave):
            raise RuntimeError('Title recording did not import as SoundWave')
        sound.set_editor_property('looping', True)
        sound.set_editor_property('virtualization_mode', unreal.VirtualizationMode.PLAY_WHEN_SILENT)
        save(sound)
        music_status = 'imported'
    else:
        if editor.does_asset_exist(sound_path):
            music_status = 'retained'
        unreal.log_warning('Title soundtrack source is absent; existing S_TitleOpening is untouched. '
                           'Supply ArtSource/Private/S_TitleOpening.wav or EARTH_TITLE_MUSIC_WAV. '
                           'No substitute music was generated.')

    # A fresh receipt certifies both graphics imports, including incremental builds.
    runpy.run_path(str(ROOT / 'Tools' / 'import-field-display.py'))
    report = {
        'material': material_path,
        'scalar_parameters': SCALARS,
        'textures': {name: DESTINATION + '/' + name for name, _ in sources},
        'source_sha256': {name: hashlib.sha256(source.read_bytes()).hexdigest()
                          for name, source in sources},
        'shader_sha256': hashlib.sha256(SHADER.read_bytes()).hexdigest(),
        'music_status': music_status,
        'music_asset': sound_path if music_status != 'missing' else None,
        'music_source_info': music_info,
        'verification': 'Imported/saved assets and connected material graph. '
                        'Review Unreal shader compilation and rendered Canvas output before shipping.',
    }
    (ROOT / 'Saved').mkdir(exist_ok=True)
    (ROOT / 'Saved' / 'title-import.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    unreal.log('ET_TITLE_ART_READY')


# The project's content bootstrap invokes this script through runpy.run_path.
main()
