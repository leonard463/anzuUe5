"""Build a linear, unlit mirror receiver. The world camera handles exposure once."""
import unreal as u

lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
folder='/Game/Anzu/Materials'
name='M_HouseReflection'
path=folder+'/'+name
mat=lib.load_asset(path) if lib.does_asset_exist(path) else u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())
edit.delete_all_material_expressions(mat)
mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('two_sided',True)
sample=edit.create_material_expression(mat,u.MaterialExpressionTextureSampleParameter2D,-640,80)
sample.set_editor_property('parameter_name','ReflectedRoom')
sample.set_editor_property('texture',lib.load_asset('/Game/Anzu/Textures/T_Galaxy'))
sample.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
tint=edit.create_material_expression(mat,u.MaterialExpressionConstant3Vector,-640,310)
tint.set_editor_property('constant',u.LinearColor(.927,.946,.952,1))
scale=edit.create_material_expression(mat,u.MaterialExpressionMultiply,-300,80)
assert edit.connect_material_expressions(sample,'RGB',scale,'A')
assert edit.connect_material_expressions(tint,'',scale,'B')
gain=edit.create_material_expression(mat,u.MaterialExpressionScalarParameter,-340,345)
gain.set_editor_property('parameter_name','GlassGain')
gain.set_editor_property('default_value',1.0)
lit=edit.create_material_expression(mat,u.MaterialExpressionMultiply,-120,120)
assert edit.connect_material_expressions(scale,'',lit,'A')
assert edit.connect_material_expressions(gain,'',lit,'B')
assert edit.connect_material_property(lit,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
errors=edit.recompile_material(mat)
if errors: raise RuntimeError(str(errors))
if not lib.save_loaded_asset(mat,False): raise RuntimeError(name)
u.log('Anzu reflection receiver ready')
