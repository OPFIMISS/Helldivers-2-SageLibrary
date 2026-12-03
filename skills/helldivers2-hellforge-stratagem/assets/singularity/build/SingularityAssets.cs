using HellForge.Core;
using HellForge.Core.GameData;

static class SingularityAssets
{
    const string Prefix="liuli/field_support/singularity/";

    public static void Build(GameDataReader game,string destination)
    {
        const ulong donor=0xEEA5E3CEF1E12C14;
        var resources=new Dictionary<ResourceKey,ResourceParts>();
        ResourceParts Read(ulong type,ulong id) {
            var key=new ResourceKey(type,id);var found=game.Find([key]);
            if(!found.TryGetValue(key,out var at)) throw new InvalidDataException($"Missing {key}");
            return game.Read(at);
        }
        foreach(var type in new[]{ResourceTypes.Unit,ResourceTypes.Physics}) {
            var key=new ResourceKey(type,donor);var found=game.Find([key]);
            if(!found.TryGetValue(key,out var loc)) throw new InvalidDataException("Missing Scorcher resource");
            var p=game.Read(loc);var b=p.Main.ToArray();
            if(type==ResourceTypes.Physics) ResourceEdits.Replace(b,donor,ResourceTypes.Hash(Prefix+"weapon"));
            resources[new(type,ResourceTypes.Hash(Prefix+"weapon"))]=new(b,p.Gpu,p.Stream);
        }

        // Custom stages read scene/depth only; unused native texture slots keep
        // their layout but reference a 1x1 dummy rather than large equipment maps.
        const ulong white=0x9C5191FB9EEA4BF7;
        resources[new(ResourceTypes.Texture,white)]=Read(ResourceTypes.Texture,white);
        void Dummies(byte[] main) {
            int count=BitConverter.ToInt32(main,0x40);
            for(int i=0;i<count;i++) BitConverter.GetBytes(white).CopyTo(main,0x88+count*4+i*8);
        }
        void Surface(string name,string hostName,string compiled) {
            var host=ShaderHosts.Current.Hosts[hostName];
            var original=Read(ResourceTypes.Material,host.Root);
            var file=Path.Combine(destination,"shaders",compiled+".dxbc");
            var code=File.ReadAllBytes(file);
            foreach(var stage in host.Stages) stage.Check(original.Gpu);
            var gpu=ShaderSplice.ApplyAll(original.Gpu,host.Stages.Select(s=>(s.Offset,code,file)).ToArray());
            ulong root=ResourceTypes.Hash(Prefix+name+(host.Child!=null?"/root":"/material"));
            ShaderSplice.RenameMaterial(gpu,root);
            ShaderSplice.RenameTemplates(gpu,root);
            var main=original.Main.ToArray();Dummies(main);
            resources[new(ResourceTypes.Material,root)]=new(main,gpu,original.Stream);
            ulong material=root;
            if(host.Child is {} child) {
                material=ResourceTypes.Hash(Prefix+name+"/material");
                var p=Read(ResourceTypes.Material,child.Material);var b=p.Main.ToArray();
                ResourceEdits.Replace(b,host.Root,root,[child.ParentAt]);Dummies(b);
                resources[new(ResourceTypes.Material,material)]=new(b,p.Gpu,p.Stream);
            }
            var unit=Read(ResourceTypes.Unit,host.Unit);var unitMain=unit.Main.ToArray();
            ResourceEdits.Replace(unitMain,host.UnitMaterial,material,[host.UnitMaterialAt]);
            // XZ billboard, +Y faces the observer. Keep the host's vertex layout.
            var mesh=new UnitMesh.Mesh(
                [new[]{-3.35,0.0,-3.35},new[]{3.35,0.0,-3.35},new[]{3.35,0.0,3.35},new[]{-3.35,0.0,3.35}],
                [new[]{0.0,1.0,0.0},new[]{0.0,1.0,0.0},new[]{0.0,1.0,0.0},new[]{0.0,1.0,0.0}],
                [new[]{0.0,1.0},new[]{1.0,1.0},new[]{1.0,0.0},new[]{0.0,0.0}],
                [0,2,1,0,3,2]);
            var built=UnitMesh.Replace(unitMain,unit.Gpu,mesh,true);
            resources[new(ResourceTypes.Unit,ResourceTypes.Hash(Prefix+name))]=new(built.Main,built.Gpu,[]);
            Console.WriteLine($"Black-hole {name}: {hostName}, {host.Stages.Count} native stages checked; private templates");
        }
        Surface("lens_low","refract","singularity_lens_low");
        Surface("lens_medium","refract","singularity_lens_medium");
        Surface("lens_high","refract","singularity_lens_high");
        Surface("dust","transparent","singularity_dust");
        Surface("burst","transparent","singularity_burst");
        var archive=ResourceArchive.Write(resources);
        foreach(var target in new[]{"c51f160470b34ae3","007e093ca718ca1a"}) {
            var path=Path.Combine(destination,"data",target+".patch_4");
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            File.WriteAllBytes(path,archive.Archive);
            File.WriteAllBytes(path+".gpu_resources",archive.Gpu);
            File.WriteAllBytes(path+".stream",archive.Stream);
        }
        Console.WriteLine($"SG-12 visual rebuild: {resources.Count} resources; GPU {archive.Gpu.Length:N0} bytes; weapon and gameplay unchanged");
    }
}
