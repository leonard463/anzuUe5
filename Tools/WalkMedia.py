from pathlib import Path
import re
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
dest='/Game/Anzu/Sound'
if not lib.does_directory_exist(dest):
    lib.make_directory(dest)

jobs=[]
command=u.SystemLibrary.get_command_line()
voices_only='-AnriVoices' in command
cue=re.search(r'(?:^|\s)-AnriVoices=(\w+)\b',command)
pattern='anri_'+cue.group(1)+'.wav' if cue else 'anri_*.wav' if voices_only else '*.wav'
if '-StepsOnly' in command:
    pattern='step_*.wav'
    voices_only=True
if '-WadeOnly' in command:
    pattern='wade_*.wav'
    voices_only=True
if '-SlidesOnly' in command:
    pattern='slide_*.wav'
    voices_only=True
if '-VendingOnly' in command:
    pattern='vend_*.wav'
    voices_only=True
if '-GearBell' in command:
    pattern='gearbell.wav'
    voices_only=True
for sound in sorted((root/'Art/Sound').glob(pattern)):
    task=u.AssetImportTask()
    for k,v in dict(filename=str(sound),destination_path=dest,destination_name='S_'+sound.stem,
                    automated=True,async_=False,save=False,replace_existing=True).items():
        task.set_editor_property(k,v)
    jobs.append((sound.stem,task))
if cue and not jobs:
    raise FileNotFoundError(pattern)
tools.import_asset_tasks([t for _,t in jobs])
for name,t in jobs:
    wave=next(obj for obj in t.get_objects() if isinstance(obj,u.SoundWave))
    wave.set_editor_property('looping',name in ['cape','park'])
    if not lib.save_loaded_asset(wave,False):
        raise RuntimeError(name)
    u.log('Anzu audio '+name+' '+wave.get_name())

edit=u.MaterialEditingLibrary
def make(name,kind):
    folder='/Game/Anzu/Materials'
    asset=folder+'/'+name
    m=lib.load_asset(asset) if lib.does_asset_exist(asset) else tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    edit.delete_all_material_expressions(m)
    for k,v in dict(blend_mode=u.BlendMode.BLEND_TRANSLUCENT,shading_model=u.MaterialShadingModel.MSM_UNLIT,two_sided=True).items():
        m.set_editor_property(k,v)
    def node(cls,x,y,**props):
        exp=edit.create_material_expression(m,getattr(u,'MaterialExpression'+cls),x,y)
        for k,v in props.items():
            exp.set_editor_property(k,v)
        return exp
    def link(src,tgt,pin,out=''):
        if not edit.connect_material_expressions(src,out,tgt,pin):
            raise RuntimeError(pin)
    if kind=='card':
        col=node('TextureSampleParameter2D',-1400,-330,texture=lib.load_asset('/Game/Anzu/Textures/T_0051'),parameter_name='Picture',
            sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    else:
        col=node('VertexColor',-1450,-300)
    bright=node('ScalarParameter',-1280,30,parameter_name='Light',default_value=1.)
    offset=node('EyeAdaptationInverse',-560,-280)
    rgb=node('Multiply',-850,-320)
    link(col,rgb,'A')
    link(bright,rgb,'B')
    link(rgb,offset,edit.get_material_expression_input_names(offset)[0])
    amount=node('Constant',-840,-110,r=1.)
    link(amount,offset,edit.get_material_expression_input_names(offset)[1])
    if not edit.connect_material_property(offset,'',u.MaterialProperty.MP_EMISSIVE_COLOR): raise RuntimeError('emission')
    fade=node('ScalarParameter',-1160,300,parameter_name='Opacity',default_value=1.)
    alpha=node('Multiply',-630,170)
    link(fade,alpha,'A')
    link(col,alpha,'B','A')
    if not edit.connect_material_property(alpha,'',u.MaterialProperty.MP_OPACITY): raise RuntimeError('alpha')
    errors=edit.recompile_material(m)
    if errors: raise RuntimeError(str(errors))
    if not lib.save_loaded_asset(m,False): raise RuntimeError(name)
if not voices_only:
    make('M_Souvenir','card')
    make('M_Petals','color')
u.log('Anzu media complete')
