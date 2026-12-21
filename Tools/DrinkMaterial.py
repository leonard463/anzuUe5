import unreal as u
from pathlib import Path
base=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
task=u.AssetImportTask()
for prop,val in dict(automated=True,async_=False,save=False,replace_existing=True,replace_existing_settings=True,
                     filename=str(base/'Art/Surfaces/YamateDrinks.png'),destination_path='/Game/Anzu/Textures',destination_name='T_YamateDrinks').items():
    task.set_editor_property(prop,val)
tools.import_asset_tasks([task])
tex=next(t for t in task.get_objects() if isinstance(t,u.Texture2D))
tex.set_editor_property('srgb',True)
tex.set_editor_property('virtual_texture_streaming',False)
assert lib.save_loaded_asset(tex,False)
folder='/Game/Anzu/Materials'
name='M_YamateDrinks'
path=folder+'/'+name
mat=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
edit.delete_all_material_expressions(mat)
edit.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,True)
edit.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE,True)
sample=edit.create_material_expression(mat,u.MaterialExpressionTextureSample,-590,20)
sample.set_editor_property('texture',tex)
assert edit.connect_material_property(sample,'RGB',u.MaterialProperty.MP_BASE_COLOR)
for prop,value,y in [(u.MaterialProperty.MP_ROUGHNESS,.29,290),(u.MaterialProperty.MP_METALLIC,.19,410)]:
    scalar=edit.create_material_expression(mat,u.MaterialExpressionConstant,-280,y)
    scalar.set_editor_property('r',value)
    assert edit.connect_material_property(scalar,'',prop)
errors=edit.recompile_material(mat)
if errors: raise RuntimeError(str(errors))
assert lib.save_loaded_asset(mat,False)
u.log('Yamate drink artwork ready')
