"""Previous local positions for the CPU-skinned procedural mesh sections."""
import unreal as u

def add_avatar_motion(mat):
    edit=u.MaterialEditingLibrary
    def node(kind,x,y,**props):
        obj=edit.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
        for key,value in props.items():
            obj.set_editor_property(key,value)
        return obj

    def link(src,dest,index=0):
        pin=edit.get_material_expression_input_names(dest)[index]
        if not edit.connect_material_expressions(src,'',dest,pin):
            raise RuntimeError(f'Cannot connect {dest.get_name()} {pin}')

    xy=node('TextureCoordinate',-1500,-1030,coordinate_index=3)
    h=node('TextureCoordinate',-1500,-850,coordinate_index=2)
    z=node('ComponentMask',-1250,-850,r=False,g=True,b=False,a=False)
    link(h,z)
    delta=node('AppendVector',-1000,-970)
    link(xy,delta)
    link(z,delta,1)
    world=node('Transform',-780,-970,
               transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
               transform_type=u.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    link(delta,world)
    offset=node('PreviousFrameSwitch',-360,-1070)
    link(node('Constant3Vector',-780,-1250,constant=u.LinearColor(0,0,0,1)),offset)
    link(world,offset,1)
    if not edit.connect_material_property(offset,'',u.MaterialProperty.MP_WORLD_POSITION_OFFSET):
        raise RuntimeError(mat.get_name()+' vertex motion output')
