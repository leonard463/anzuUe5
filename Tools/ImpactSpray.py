"""Make a centimetre-scale ballistic ring using the engine's lightweight Niagara emitter."""
import unreal as u

lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
name='NS_BasinSpindrift'
dest='/Game/Anzu/Effects'
path=dest+'/'+name
system=lib.load_asset(path) if lib.does_asset_exist(path) else tools.duplicate_asset(name,dest,u.load_asset('/Niagara/DefaultAssets/Templates/Systems/FountainLightweight'))
if not system: raise RuntimeError('System creation failed')

def distribution(obj,key,lo,hi=None,vec=False):
    v=obj.get_editor_property(key)
    def value(x):return f'(X={x},Y={x})' if vec else str(x)
    mode='UniformRange' if hi is not None else 'UniformConstant'
    lut=f'({lo},{hi})' if hi is not None else f'({lo})'
    v.import_text(f'(Min={value(lo)},Max={value(hi if hi is not None else lo)},Mode={mode},ChannelConstantsAndRanges={lut})')
    obj.set_editor_property(key,v)
    u.log('Anzu spray '+key+' '+obj.get_editor_property(key).export_text()[:100])

modified=0
for obj in u.ObjectIterator(u.Object):
    if not u.SystemLibrary.get_path_name(obj).startswith(path+'.'+name+':'):continue
    kind=obj.get_class().get_name()
    if kind=='NiagaraStatelessModule_InitializeParticle':
        distribution(obj,'sprite_size_distribution',.28,1.07,True)
        distribution(obj,'lifetime_distribution',.115,.254)
    elif kind=='NiagaraStatelessModule_ShapeLocation':
        obj.set_editor_property('shape_primitive',u.NSM_ShapePrimitive.RING)
        distribution(obj,'ring_radius',148.)
        distribution(obj,'disc_coverage',.086)
    elif kind=='NiagaraStatelessModule_AddVelocity':
        distribution(obj,'cone_velocity_distribution',58.,158.)
        obj.set_editor_property('cone_angle',64.)
    elif kind=='NiagaraStatelessEmitter':
        entries=obj.get_editor_property('spawn_infos')
        for entry in entries:
            u.log('Anzu spray rate '+entry.export_text()[:360])
            distribution(entry,'rate',1350.)
        obj.set_editor_property('spawn_infos',entries)
    else:continue
    modified+=1
if modified!=4:raise RuntimeError('Unexpected Niagara template '+str(modified))
if not lib.save_loaded_asset(system,False):raise RuntimeError('Save failed')
u.log('Anzu impact spray ready')
