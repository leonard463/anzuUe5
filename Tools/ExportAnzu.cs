using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;

public static class ExportAnzu
{
    [Serializable] class Bundle {
        public string version;
        public List<Part> nodes=new();
        public List<Shape> meshes=new();
        public List<Surface> materials=new();
        public List<Bone> bones=new();
        public string[] expressions;
        public Vector3[] lamps;
        public int[] wishes;
        public int pictures;
    }
    [Serializable] class Part {
        public string label,group;
        public int parent=-1,mesh=-1,mat=-1,tag=-1,outfit=-1,doorIndex=-1,lod;
        public bool enabled,visible,shadow;
        public Vector3 position,scale;
        public Quaternion rotation;
        public float width,inward;
        public List<Hull> colliders=new();
        public int[] slots=Array.Empty<int>();
    }
    [Serializable] class Hull {
        public string kind;
        public int mesh=-1;
        public Vector3 center,size;
        public float radius,height;
        public int direction;
    }
    [Serializable] class Bone { public int parent; public string label; public Vector3 offset; }
    [Serializable] class Shape {
        public string label,file;
        public int vertices,indices,morphs;
        public bool skin,color;
        public int[] sections;
    }
    [Serializable] class Surface {
        public string label,shader,albedo,normal,mask,glow,detail;
        public Color tint,emission;
        public float metallic,smooth,cutoff,normalScale;
        public bool twoSided,translucent;
        public Vector2 tiling,offset;
    }
    static Bundle data=new();
    static string dir;
    static Yamate game;
    static Dictionary<Mesh,int> models=new();
    static Dictionary<Material,int> materials=new();
    static Dictionary<Renderer,int> lods=new();
    static Dictionary<Texture,string> textures=new();
    static string Capture(Texture tex){
        if(!tex)return "";
        if(textures.TryGetValue(tex,out string found))return found;
        var path=AssetDatabase.GetAssetPath(tex);
        string ext=Path.GetExtension(path).ToLowerInvariant();
        string name="Textures/"+textures.Count.ToString("D4");
        if(File.Exists(path)&&(ext==".png"||ext==".jpg"||ext==".exr")){
            name+=ext;File.Copy(path,Path.Combine(dir,name),true);
        }else if(tex is Texture2D image&&image.isReadable&&image.format is TextureFormat.RGBA32 or TextureFormat.RGB24 or TextureFormat.ARGB32){
            name+=".png";File.WriteAllBytes(Path.Combine(dir,name),image.EncodeToPNG());
        }else{
            Debug.Log("Anzu skipped texture "+path);return "";
        }
        textures[tex]=name;return name;
    }
    static int MaterialId(Material m){
        if(!m)return -1;
        if(materials.TryGetValue(m,out int id))return id;
        id=materials.Count;materials.Add(m,id);
        string Tex(string prop)=>m.HasProperty(prop)?Capture(m.GetTexture(prop)):"";
        float Number(string prop,float value)=>m.HasProperty(prop)?m.GetFloat(prop):value;
        string baseMap=m.HasProperty("_BaseColorMap")?"_BaseColorMap":"_MainTex";
        var mat=new Surface{
            label=m.name,shader=m.shader.name,albedo=Tex(baseMap),normal=Tex("_NormalMap"),mask=Tex("_MaskMap"),glow=Tex("_EmissiveColorMap"),detail=Tex("_DetailMap"),
            tint=m.HasProperty("_BaseColor")?m.GetColor("_BaseColor"):m.HasProperty("_Color")?m.GetColor("_Color"):Color.white,
            emission=m.HasProperty("_EmissiveColor")?m.GetColor("_EmissiveColor"):Color.black,
            metallic=Number("_Metallic",0),smooth=Number("_Smoothness",.34f),normalScale=Number("_NormalScale",1),
            cutoff=Number("_AlphaCutoffEnable",0)>.5f?Number("_AlphaCutoff",.33f):0,twoSided=Number("_DoubleSidedEnable",0)>.5f,
            translucent=Number("_SurfaceType",0)>.5f||m.renderQueue>=3000,
            tiling=m.HasProperty(baseMap)?m.GetTextureScale(baseMap):Vector2.one,
            offset=m.HasProperty(baseMap)?m.GetTextureOffset(baseMap):Vector2.zero
        };
        data.materials.Add(mat);return id;
    }
    static void Vec(BinaryWriter w,Vector3 p){w.Write(p.x);w.Write(p.y);w.Write(p.z);}
    static int MeshId(Mesh m){
        if(!m)return -1;
        if(models.TryGetValue(m,out int id))return id;
        id=models.Count;models.Add(m,id);
        var v=m.vertices;var n=m.normals;var uv=m.uv;var c=m.colors32;
        var ix=m.triangles;var weights=m.boneWeights;
        var shape=new Shape{label=m.name,file="Meshes/"+id.ToString("D4")+".anz",vertices=v.Length,indices=ix.Length,
            skin=weights.Length==v.Length&&v.Length>0,color=c.Length>0,morphs=m.blendShapeCount,
            sections=Enumerable.Range(0,m.subMeshCount).Select(k=>(int)m.GetIndexCount(k)).ToArray()};
        data.meshes.Add(shape);
        using var w=new BinaryWriter(new BufferedStream(File.Create(Path.Combine(dir,shape.file)),262144));
        w.Write(v.Length);w.Write(ix.Length);w.Write(shape.skin?1:0);w.Write(shape.morphs);
        for(int k=0;k<v.Length;k++){
            Vec(w,v[k]);Vec(w,n.Length>0?n[k]:Vector3.up);
            w.Write(uv.Length>0?uv[k].x:0);w.Write(uv.Length>0?uv[k].y:0);
            var color=c.Length>0?c[k]:new Color32(255,255,255,255);
            w.Write(color.r);w.Write(color.g);w.Write(color.b);w.Write(color.a);
        }
        foreach(var k in ix)w.Write(k);
        if(shape.skin)foreach(var b in weights){
            w.Write((ushort)b.boneIndex0);w.Write((ushort)b.boneIndex1);w.Write((ushort)b.boneIndex2);w.Write((ushort)b.boneIndex3);
            w.Write(b.weight0);w.Write(b.weight1);w.Write(b.weight2);w.Write(b.weight3);
        }
        for(int j=0;j<shape.morphs;j++){
            var d=new Vector3[v.Length];
            m.GetBlendShapeFrameVertices(j,m.GetBlendShapeFrameCount(j)-1,d,null,null);
            for(int k=0;k<d.Length;k++)Vec(w,d[k]);
        }
        return id;
    }

    static void Walk(Transform t,int parent,string zone){
        var o=t.gameObject;var rig=game.actor;
        if(t==game.pig)zone="Pig";
        if(t==game.crane.transform)zone="Crane";
        if(t==game.actor.transform)zone="Avatar";
        if(t==game.door)zone="TowerDoor";
        if(t==game.park.transform)zone="Park";
        if(t==game.cape.transform)zone="Cape";
        if(t==game.crane.toys[0].transform)zone="Beret_Doll";
        if(t==game.crane.toys[1].transform)zone="Ribbon_Doll";
        var piece=new Part{label=o.name,group=zone,parent=parent,enabled=o.activeSelf,
            position=t.localPosition,scale=t.localScale,rotation=t.localRotation};
        var r=t.GetComponent<Renderer>();
        if(r is SkinnedMeshRenderer sk){
            int k=Array.IndexOf(rig.pieces,sk);
            if(k>=0){piece.tag=rig.tags[k];piece.outfit=rig.outfits[k];}
            piece.mesh=MeshId(sk.sharedMesh);
        }else if(t.TryGetComponent<MeshFilter>(out var mf)){
            piece.mesh=MeshId(mf.sharedMesh);
        }
        if(r){
            piece.slots=r.sharedMaterials.Select(MaterialId).ToArray();
            piece.mat=MaterialId(r.sharedMaterial);piece.visible=r.enabled;
            piece.shadow=r.shadowCastingMode!=UnityEngine.Rendering.ShadowCastingMode.Off;
            piece.lod=lods.TryGetValue(r,out int tier)?tier:0;
        }
        if(o.TryGetComponent<HouseDoor>(out var door)){
            piece.width=door.width;piece.inward=door.inward;
        }
        if(t.parent&&t.parent.TryGetComponent<HouseDoor>(out _))piece.doorIndex=t.GetSiblingIndex();
        foreach(var c in o.GetComponents<Collider>()){
            if(!c.enabled||c.isTrigger)continue;
            if(c is BoxCollider box)piece.colliders.Add(new Hull{kind="box",center=box.center,size=box.size});
            if(c is MeshCollider mc)piece.colliders.Add(new Hull{kind="mesh",mesh=MeshId(mc.sharedMesh)});
            if(c is SphereCollider sphere)piece.colliders.Add(new Hull{kind="sphere",center=sphere.center,radius=sphere.radius});
            if(c is CapsuleCollider cap)piece.colliders.Add(new Hull{kind="capsule",center=cap.center,radius=cap.radius,height=cap.height,direction=cap.direction});
        }
        int index=data.nodes.Count;data.nodes.Add(piece);
        foreach(Transform child in t)Walk(child,index,zone);
    }
    public static void Run(){
        var argv=Environment.GetCommandLineArgs();dir=argv[Array.IndexOf(argv,"-anzuDest")+1];
        var scene=EditorSceneManager.OpenScene("Assets/Generated/Yamate.unity");
        game=UnityEngine.Object.FindFirstObjectByType<Yamate>();
        data.version=PlayerSettings.bundleVersion;
        data.lamps=game.lampPositions;data.pictures=game.pictures;data.wishes=game.wishes;
        var rig=game.actor;
        foreach(var j in rig.joints)data.bones.Add(new Bone{label=j.name,offset=j.localPosition,parent=Array.IndexOf(rig.joints,j.parent)});
        data.expressions=Enumerable.Range(0,rig.face.sharedMesh.blendShapeCount).Select(rig.face.sharedMesh.GetBlendShapeName).ToArray();
        foreach(var obj in scene.GetRootGameObjects())foreach(var group in obj.GetComponentsInChildren<LODGroup>(true)){
            int level=0;
            foreach(var lod in group.GetLODs()){
                foreach(var r in lod.renderers)if(r)lods[r]=level;
                level++;
            }
        }
        foreach(var obj in scene.GetRootGameObjects())Walk(obj.transform,-1,obj.name);
        File.WriteAllText(Path.Combine(dir,"scene.json"),JsonUtility.ToJson(data));
        Debug.Log($"Anzu export complete {data.version} nodes={data.nodes.Count} meshes={models.Count} materials={materials.Count} textures={textures.Count} bones={data.bones.Count}");
    }
}
