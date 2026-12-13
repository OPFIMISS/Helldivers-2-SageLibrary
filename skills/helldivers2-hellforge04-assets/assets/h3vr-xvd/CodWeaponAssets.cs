using System.Buffers.Binary;
using System.Text.Json;
using HellForge.Core;
using HellForge.Core.GameData;

static class CodWeaponAssets
{
    static void PreservePreviewLayout(byte[] b,byte[] donor)
    {
        // Native customization keeps donor mesh ordinals and the donor LOD group identity.
        // Reorder only the tables; GPU geometry and skeleton-map indices remain unchanged.
        int table=(int)U32(b,0x64),count=(int)U32(b,table);
        int native=(int)U32(donor,0x64),nativeCount=(int)U32(donor,native);
        var rank=Enumerable.Range(0,nativeCount).ToDictionary(i=>U32(donor,native+4+nativeCount*4+i*4),i=>i);
        var order=Enumerable.Range(0,count).OrderBy(i=>rank.GetValueOrDefault(U32(b,table+4+count*4+i*4),nativeCount+i)).ToArray();
        var offsets=Enumerable.Range(0,count).Select(i=>U32(b,table+4+i*4)).ToArray();
        var names=Enumerable.Range(0,count).Select(i=>U32(b,table+4+count*4+i*4)).ToArray();
        var remap=new int[count];
        for(int i=0;i<count;i++) {
            remap[order[i]]=i;
            BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(table+4+i*4),offsets[order[i]]);
            BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(table+4+count*4+i*4),names[order[i]]);
        }
        int groups=(int)U32(b,0x30),nativeGroups=(int)U32(donor,0x30);
        if(U32(b,groups)!=1 || U32(donor,nativeGroups)!=1) throw new InvalidDataException("Expected one native LOD group");
        int group=groups+(int)U32(b,groups+4),nativeGroup=nativeGroups+(int)U32(donor,nativeGroups+4);
        BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(group+4),U32(donor,nativeGroup+4));
        int levels=(int)U32(b,group+16);
        int footer=group+(int)U32(b,group+20+levels*4);
        int nativeLevels=(int)U32(donor,nativeGroup+16);
        int nativeFooter=nativeGroup+(int)U32(donor,nativeGroup+20+nativeLevels*4);
        // Keep the donor's culling joint and visibility flags. The bounds above
        // them remain those of the replacement geometry.
        donor.AsSpan(nativeFooter+28,16).CopyTo(b.AsSpan(footer+28,16));
        for(int level=0;level<levels;level++) {
            int row=group+(int)U32(b,group+20+level*4),n=(int)U32(b,row+8);
            for(int j=0;j<n;j++) {
                int at=row+12+j*4,old=(int)U32(b,at);
                if(old>=count) throw new InvalidDataException("LOD mesh index outside unit");
                BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(at),(uint)remap[old]);
            }
        }
    }
    record Spec(string Source,string Name,ulong Donor);
    static readonly Spec[] Specs=[new("xvd","liuli/field_support/ice_cannon/xvd1075",0x2E9D0BDC48B09E60)];
    public static void Build(GameDataReader game,string destination)
    {
        var groups=new Dictionary<string,Dictionary<ResourceKey,ResourceParts>>();
        var report=new List<object>();
        ResourceParts Read(ulong type,ulong id) {
            var key=new ResourceKey(type,id);var found=game.Find([key]);
            if(!found.TryGetValue(key,out var at)) throw new InvalidDataException($"Missing resource {key}");
            return game.Read(at);
        }
        foreach(var spec in Specs) {
            string folder=Path.Combine(destination,"art","cod-iw",spec.Source);
            using var document=JsonDocument.Parse(File.ReadAllBytes(Path.Combine(folder,"model.json")));
            var source=document.RootElement;
            var key=new ResourceKey(ResourceTypes.Unit,spec.Donor);
            // Thumbnail worlds need private units and materials before a card is queued.
            string target="9ba626afa44a3aa3";
            if(!groups.TryGetValue(target,out var resources)) groups[target]=resources=[];
            var original=Read(ResourceTypes.Unit,spec.Donor).Main;
            var rest=AnimationSet.UnitJoints(original);
            int js=(int)U32(original,0x34);
            ulong bones=BitConverter.ToUInt64(original,8),machine=BitConverter.ToUInt64(original,0x20);
            resources.TryAdd(new(ResourceTypes.Bones,bones),Read(ResourceTypes.Bones,bones));
            if(machine!=0) resources.TryAdd(new(ResourceTypes.StateMachine,machine),Read(ResourceTypes.StateMachine,machine));
            var named=AnimationSet.Named(original,Read(ResourceTypes.Bones,bones).Main);
            var joints=rest.Select((j,i)=>new UnitWriter.Joint(named[i].Name??$"original_joint_{i}",
                BitConverter.ToUInt16(original,js+16+128*rest.Count+4*i+2),j.Position,j.Rotation,j.Scale)).ToArray();
            int Find(string name,int fallback=0) {
                int i=rest.FindIndex(j=>j.Name==EngineHash.Id32(name));return i<0?fallback:i;
            }
            double[] World(int joint)=>Enumerable.Range(0,3).Select(k=>(double)BitConverter.ToSingle(original,
                js+16+rest.Count*64+joint*64+48+k*4)).ToArray();
            int root=Find("root"),mag=Find("attach_mag",root),muzzle=rest.FindIndex(j=>j.Name==0xA96EB126);
            if(muzzle<0) throw new InvalidDataException("Donor has no muzzle attachment");
            int meshTable=(int)U32(original,0x64),meshCount=(int)U32(original,meshTable);
            int render=Enumerable.Range(0,meshCount).Select(i=>meshTable+(int)U32(original,meshTable+4+i*4))
                .First(at=>U32(original,at+0x24)==9);
            int mapTable=(int)U32(original,0x58);
            int map=mapTable+(int)U32(original,mapTable+4+(int)U32(original,render+0x38)*4);
            int remaps=map+(int)U32(original,map+12),remap=remaps+(int)U32(original,remaps+4);
            int body=checked((int)U32(original,map+(int)U32(original,map+8)+(int)U32(original,remap)*4));
            if(body>=rest.Count) throw new InvalidDataException("Native body binding outside skeleton");
            double[] aim=World(muzzle),srcMuzzle=source.GetProperty("sourceMuzzle").EnumerateArray().Select(v=>v.GetDouble()).ToArray();
            var allSource=source.GetProperty("parts").EnumerateArray().SelectMany(p=>Vectors(p,"positions")).ToArray();
            double sourceLength=allSource.Max(p=>p[0])-allSource.Min(p=>p[0]);
            // Keep stock-to-muzzle length inside the donor's held-weapon envelope.
            Console.WriteLine($"body={body},root={root},mag={mag},muzzle={muzzle}");
            double scale=1.29;
            double[] Position(double[] p)=>[
                aim[0]-(p[1]-srcMuzzle[1])*scale,
                aim[1]+(p[0]-srcMuzzle[0])*scale,
                aim[2]+(p[2]-srcMuzzle[2])*scale];
            var materials=new Dictionary<string,ulong>();
            var parts=new List<UnitWriter.Part>();
            foreach(var part in source.GetProperty("parts").EnumerateArray()) {
                string materialName=part.GetProperty("material").GetString()!;
                ulong materialId=ResourceTypes.Hash($"liuli/field_support/cod_iw/{spec.Source}/{materialName}/material");
                if(!materials.ContainsKey(materialName)) {
                    materials[materialName]=materialId;
                    // Purifier's ordinary PBR surface has albedo/normal/MRA inputs, unlike
                    // the weapon camouflage material, whose colours come from zone LUTs.
                    const ulong template=0x6DFA768B4E2401A7;
                    var surface=Read(ResourceTypes.Material,template);var main=surface.Main.ToArray();
                    int count=(int)U32(main,0x40);
                    for(int t=0;t<count;t++) {
                        uint slot=U32(main,0x88+4*t);int at=0x88+count*4+8*t;
                        ulong old=BitConverter.ToUInt64(main,at),own=old;
                        string filename=null,format=null,category=null;
                        var textures=part.GetProperty("textures");
                        if(slot==EngineHash.Id32("albedo")) {
                            filename=textures.GetProperty("albedo").GetString();format="bc1";category="albedo";
                        } else if(slot==EngineHash.Id32("normal") && textures.TryGetProperty("normal",out var normal)) {
                            filename=normal.GetString();format="bc5";category="normal";
                        } else if(slot==EngineHash.Id32("mra")) {
                            filename=textures.GetProperty("mra").GetString();format="rgba8";category="roughness_metallic_ao";
                        }
                        if(filename!=null) {
                            own=ResourceTypes.Hash($"liuli/field_support/cod_iw/{spec.Source}/{filename}");
                            if(!resources.ContainsKey(new(ResourceTypes.Texture,own)))
                                resources[new(ResourceTypes.Texture,own)]=TextureImage.Build(
                                    [File.ReadAllBytes(Path.Combine(folder,filename))],format!,TextureImage.Category(category!));
                            BinaryPrimitives.WriteUInt64LittleEndian(main.AsSpan(at),own);
                        } else resources.TryAdd(new(ResourceTypes.Texture,old),Read(ResourceTypes.Texture,old));
                    }
                    // Include the native shader parent; it is not otherwise guaranteed
                    // to be loaded when the Scorcher or Sickle bundle supplies the model.
                    void Parent(ulong id) {
                        if(id==0 || resources.ContainsKey(new(ResourceTypes.Material,id))) return;
                        var p=Read(ResourceTypes.Material,id);resources[new(ResourceTypes.Material,id)]=p;
                        Parent(BitConverter.ToUInt64(p.Main,0x18));
                    }
                    Parent(BitConverter.ToUInt64(main,0x18));
                    resources[new(ResourceTypes.Material,materialId)]=new(main,surface.Gpu,surface.Stream);
                }
                var pos=Vectors(part,"positions");var norm=Vectors(part,"normals");var uv=Vectors(part,"uvs");
                var sourceBones=part.GetProperty("bones").EnumerateArray().Select(b=>b.GetString()!).ToArray();
                var vertices=pos.Select((p,i)=>new UnitWriter.Vertex(Position(p),[-norm[i][1],norm[i][0],norm[i][2]],
                    [uv[i],uv[i],uv[i]],sourceBones[i].StartsWith("j_mag",StringComparison.Ordinal)?mag:body)).ToArray();
                var indices=part.GetProperty("indices").EnumerateArray().Select(v=>v.GetInt32()).ToArray();
                // Source triangle lists face the opposite way to glTF/UnitWriter.
                for(int i=0;i<indices.Length;i+=3) (indices[i],indices[i+2])=(indices[i+2],indices[i]);
                parts.Add(new(materialName,vertices,indices));
            }
            parts=parts.GroupBy(p=>p.Material).Select(group=>{
                var vv=new List<UnitWriter.Vertex>();var ii=new List<int>();
                foreach(var p in group){int offset=vv.Count;vv.AddRange(p.Vertices);ii.AddRange(p.Triangles.Select(i=>i+offset));}
                return new UnitWriter.Part(group.Key,vv,ii);
            }).ToList();
            var lod1=parts.Select(p=>Simplify(p,.004)).Where(p=>p.Triangles.Count>0).ToArray();
            var lod2=parts.Select(p=>Simplify(p,.012)).Where(p=>p.Triangles.Count>0).ToArray();
            var lod3=parts.Select(p=>Simplify(p,.024)).Where(p=>p.Triangles.Count>0).ToArray();
            var lod4=parts.Select(p=>Simplify(p,.04)).Where(p=>p.Triangles.Count>0).ToArray();
            string stem="g_railgun";
            int nativeMeshes=(int)U32(original,0x64),nativeMeshCount=(int)U32(original,nativeMeshes);
            int MeshJoint(string name) {
                uint hash=EngineHash.Id32(name);
                for(int i=0;i<nativeMeshCount;i++) {
                    if(U32(original,nativeMeshes+4+nativeMeshCount*4+i*4)!=hash) continue;
                    int at=nativeMeshes+(int)U32(original,nativeMeshes+4+i*4);
                    return checked((int)U32(original,at+0x2C));
                }
                int level=name.LastIndexOf("_LOD",StringComparison.Ordinal);
                if(level>=0 && int.TryParse(name[(level+4)..],out int lod) && lod>0)
                    return MeshJoint(name[..level]+(lod==1?"":"_LOD"+(lod-1)));
                throw new InvalidDataException($"Missing native preview mesh {name}");
            }
            // UnitWriter vertices are mesh-local, not unit-local. Native preview
            // and customization also address the original render mesh names.
            var meshMatrices=Enumerable.Range(0,rest.Count).Select(j=>Enumerable.Range(0,16)
                .Select(i=>(double)BitConverter.ToSingle(original,js+16+rest.Count*64+j*64+i*4)).ToArray()).ToArray();
            double[] Local(double[] v,bool normal,int meshJoint) {
                var matrix=meshMatrices[meshJoint];
                var d=v.Select((x,i)=>x-(normal?0:matrix[12+i])).ToArray();
                return Enumerable.Range(0,3).Select(i=>Enumerable.Range(0,3).Sum(k=>matrix[i*4+k]*d[k])/
                    Enumerable.Range(0,3).Sum(k=>matrix[i*4+k]*matrix[i*4+k])).ToArray();
            }
            UnitWriter.Part[] LocalParts(IEnumerable<UnitWriter.Part> list,int meshJoint)=>list.Select(p=>p with {
                Vertices=p.Vertices.Select(v=>v with {Position=Local(v.Position,false,meshJoint),Normal=Local(v.Normal,true,meshJoint)}).ToArray()
            }).ToArray();
            var levels=new[]{parts.ToArray(),lod1,lod2,lod3,lod4};
            var meshes=new List<UnitWriter.Mesh>();
            for(int lod=0;lod<5;lod++) {
                string suffix=lod==0?"":"_LOD"+lod;
                int meshJoint=MeshJoint(stem+suffix);
                meshes.Add(new(stem+suffix,lod,false,LocalParts(levels[lod],meshJoint),meshJoint));
                if(lod<4) {
                    int shadowJoint=MeshJoint(stem+"_shadow"+suffix);
                    meshes.Add(new(stem+"_shadow"+suffix,lod,true,LocalParts(lod4,shadowJoint),shadowJoint));
                }
            }
            var built=UnitWriter.Write(new(joints,meshes,materials,UnitWriter.WeaponLodSizes,bones,machine));
            int newJs=(int)U32(built.Main,0x34);
            original.AsSpan(js,16+rest.Count*136).CopyTo(built.Main.AsSpan(newJs,16+rest.Count*136));
            PreservePreviewLayout(built.Main,original);
            ulong unit=ResourceTypes.Hash(spec.Name);
            resources[new(ResourceTypes.Unit,unit)]=new(built.Main,built.Gpu,[]);
            var physics=Read(ResourceTypes.Physics,spec.Donor);var pm=physics.Main.ToArray();
            foreach(int at in new[]{8,0x38,0x40}) if(BitConverter.ToUInt64(pm,at)==spec.Donor)
                BinaryPrimitives.WriteUInt64LittleEndian(pm.AsSpan(at),unit);
            resources[new(ResourceTypes.Physics,unit)]=new(pm,physics.Gpu,physics.Stream);
            var triangles=new[]{parts.Sum(p=>p.Triangles.Count/3),lod1.Sum(p=>p.Triangles.Count/3),lod2.Sum(p=>p.Triangles.Count/3)};
            report.Add(new{spec.Source,spec.Name,Archive=target,Triangles=triangles,Scale=scale,Muzzle=aim,DonorJoints=rest.Count});
            Console.WriteLine($"{spec.Source} -> {spec.Name}: LOD {string.Join('/',triangles)}, muzzle {string.Join(',',aim.Select(v=>v.ToString("F3")))}");
        }
        Directory.CreateDirectory(Path.Combine(destination,"data"));
        foreach(var (target,resources) in groups) {
            // Ship previews do not load the held weapon's gameplay bundle.
            // Include transitive references, as in the working Shear recipe:
            // state-machine clips and material-parent textures count too.
            var locations=game.Resources().GroupBy(r=>r.Key).ToDictionary(g=>g.Key,g=>g.First().At);
            var byName=locations.Keys.GroupBy(k=>k.Name).ToDictionary(g=>g.Key,g=>g.ToArray());
            var queue=resources.Keys.ToList();int seedCount=queue.Count;
            for(int i=0;i<queue.Count;i++) {
                var main=resources[queue[i]].Main;
                for(int at=0;at+8<=main.Length;at++) {
                    ulong reference=BinaryPrimitives.ReadUInt64LittleEndian(main.AsSpan(at,8));
                    if(reference==0 || !byName.TryGetValue(reference,out var dependencies)) continue;
                    foreach(var dependency in dependencies) {
                        if(resources.ContainsKey(dependency)) continue;
                        if(dependency.Name==Specs[0].Donor && (dependency.Type==ResourceTypes.Unit || dependency.Type==ResourceTypes.Physics)) continue;
                        if(queue.Count>=4096) throw new InvalidDataException("Preview dependency closure exceeds safe budget");
                        resources[dependency]=game.Read(locations[dependency]);queue.Add(dependency);
                    }
                }
            }
            Console.WriteLine($"Preview dependency closure: {seedCount} -> {queue.Count}; "+
                string.Join(", ",queue.Skip(seedCount).GroupBy(k=>k.Type).Select(g=>$"{ResourceTypes.Describe(g.Key)}={g.Count()}")));
            var archive=ResourceArchive.Write(resources);string path=Path.Combine(destination,"data",target+".patch_17");
            File.WriteAllBytes(path,archive.Archive);File.WriteAllBytes(path+".gpu_resources",archive.Gpu);
            File.WriteAllBytes(path+".stream",archive.Stream);
            Console.WriteLine($"XVD: {target}, {resources.Count} resources, {archive.Gpu.Length:N0} GPU bytes");
        }
        File.WriteAllText(Path.Combine(destination,"art","cod-iw","deployment.json"),JsonSerializer.Serialize(report,new JsonSerializerOptions{WriteIndented=true}));
    }

    static UnitWriter.Part Simplify(UnitWriter.Part part,double step)
    {
        var vertices=new List<UnitWriter.Vertex>();var cells=new Dictionary<(int,int,int,int,int,int),int>();
        var remap=new int[part.Vertices.Count];
        for(int i=0;i<remap.Length;i++) {
            var v=part.Vertices[i];var p=v.Position;var uv=v.Uvs[0];
            var cell=((int)Math.Round(p[0]/step),(int)Math.Round(p[1]/step),(int)Math.Round(p[2]/step),v.Joint,
                (int)Math.Floor(uv[0]*8),(int)Math.Floor(uv[1]*8));
            if(!cells.TryGetValue(cell,out int index)) {index=vertices.Count;cells[cell]=index;vertices.Add(v);}
            remap[i]=index;
        }
        var indices=new List<int>();var unique=new HashSet<(int,int,int)>();
        for(int i=0;i<part.Triangles.Count;i+=3) {
            int a=remap[part.Triangles[i]],b=remap[part.Triangles[i+1]],c=remap[part.Triangles[i+2]];
            if(a!=b && b!=c && c!=a && unique.Add((a,b,c))) {indices.Add(a);indices.Add(b);indices.Add(c);}
        }
        return part with{Vertices=vertices,Triangles=indices};
    }
    static double[][] Vectors(JsonElement element,string name)=>element.GetProperty(name).EnumerateArray()
        .Select(v=>v.EnumerateArray().Select(c=>c.GetDouble()).ToArray()).ToArray();
    static uint U32(byte[] bytes,int at)=>BinaryPrimitives.ReadUInt32LittleEndian(bytes.AsSpan(at));
}
