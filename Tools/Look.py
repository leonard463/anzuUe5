from pathlib import Path
import json
import runpy
import unreal as u

base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
models=json.loads((base/'Content/AnzuData/scene.json').read_text(encoding='utf-8-sig'))['materials']
create_water=runpy.run_path(str(base/'Tools/WaterSurface.py'))['create_water']
dest='/Game/Anzu/Materials'
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary

def save(m):
    if not lib.save_loaded_asset(m,False):
        raise RuntimeError('Could not save '+m.get_name())

def master(label,fn):
    path=dest+'/'+label
    m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(label,dest,u.Material,u.MaterialFactoryNew())
    edit.delete_all_material_expressions(m)
    fn(m)
    errors=edit.recompile_material(m)
    if errors:
        raise RuntimeError(label+' '+str(errors))
    save(m)
    return m

def attach(index,parent):
    inst=lib.load_asset(dest+'/MI_%04d'%index)
    edit.set_material_instance_parent(inst,parent)
    edit.clear_all_material_instance_parameters(inst)
    edit.update_material_instance(inst)
    save(inst)

courtyard=runpy.run_path(str(base/'Tools/Courtyard.py'))
courtyard['textures'](lib,tools)
runpy.run_path(str(base/'Tools/YamateSurfaces.py'))['import_scans'](lib,tools)
for i,info in enumerate(models):
    shader=info['shader']
    if shader in ('Yamate/Basin Water','Yamate/Pacific'):
        name='M_Pacific' if shader=='Yamate/Pacific' else 'M_FountainPool'
        parent=master(name,lambda m: create_water(u,edit,m,shader))
        attach(i,parent)
        u.log('Anzu water ready '+name)
runpy.run_path(str(base/'Tools/Finishes.py'))['build'](edit,lib,master,attach,dest)
courtyard['build'](edit,lib,master,attach)
runpy.run_path(str(base/'Tools/CapeSky.py'))['build'](edit,lib,tools,master)
u.log('Anzu look complete')
