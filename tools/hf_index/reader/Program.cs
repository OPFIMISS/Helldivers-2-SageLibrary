using HellForge.Core;
using HellForge.Core.GameData;
using System.Globalization;
using System.Text.RegularExpressions;
using System.IO.Compression;
CultureInfo.CurrentCulture=CultureInfo.InvariantCulture;
using var game=new GameDataReader(Path.GetFullPath(args[0]));
var dest=Directory.CreateDirectory(args[1]).FullName;
var full=new Dictionary<ulong,string>();
var thin=new Dictionary<uint,string>();
if (args.Length>2) foreach(var file in new[]{"hashes.txt","cracked.txt","thinhashes.txt","dl_type_names.txt"}) {
    var path=Path.Combine(args[2],file);
    if (!File.Exists(path)) continue;
    foreach(var s in File.ReadLines(path).Select(x=>x.Trim()).Where(x=>x.Length>0 && !x.StartsWith("//") && !x.StartsWith('#') && !x.Contains('\t'))) {
        full.TryAdd(ResourceTypes.Hash(s),s);
        thin.TryAdd(EngineHash.Id32(s),s);
    }
}
var assets=game.Resources().GroupBy(r=>r.Key).ToDictionary(g=>g.Key,g=>g.Select(x=>x.At).ToList());
Console.Error.WriteLine($"{assets.Count} unique assets");
using var res=File.CreateText(Path.Combine(dest,"resources.tsv"));
using var nodes=File.CreateText(Path.Combine(dest,"joints.tsv"));
using var edges=File.CreateText(Path.Combine(dest,"edges.tsv"));
using var issues=File.CreateText(Path.Combine(dest,"issues.tsv"));
var keys=assets.Keys.Select(k=>k.Name).ToHashSet();
var skeletons=new Dictionary<ulong,byte[]>();
string TypeName(ulong t)=>full.GetValueOrDefault(t)??ResourceTypes.Describe(t);
byte[] MainPart(ResourceKey key)=>game.Read(assets[key][0] with {GpuSize=0,StreamSize=0}).Main;
var packageType=ResourceTypes.Hash("package");
foreach (var (key,locations) in assets) {
    var at=locations[0];
    var type=TypeName(key.Type);
    res.WriteLine($"{key.Name:x16}\t{type}\t{key.Type:x16}\t{full.GetValueOrDefault(key.Name)}\t{string.Join(',',locations.Select(x=>x.Archive).Distinct())}\t{at.MainSize}\t{at.GpuSize}\t{at.StreamSize}\tgame");
    if(Interesting(key)) Inspect(key,()=>MainPart(key),"game",null);
}
bool Interesting(ResourceKey k)=>k.Type==ResourceTypes.Unit || k.Type==ResourceTypes.Material ||
    k.Type==ResourceTypes.Particles || k.Type==packageType;
void Inspect(ResourceKey key,Func<byte[]> read,string origin,Dictionary<ulong,byte[]>? localBones) {
    var type=TypeName(key.Type);
    try {
        var b=read();
        void Link(ulong id,string role,int off) {
            if(id!=0) edges.WriteLine($"{key.Name:x16}\t{type}\t{id:x16}\t{role}\t{off}\t{origin}");
        }
        if(key.Type==ResourceTypes.Unit) {
            ulong bones=BitConverter.ToUInt64(b,8);
            Link(bones,"bones",8); Link(BitConverter.ToUInt64(b,32),"state_machine",32);
            int ma=BitConverter.ToInt32(b,0x70);
            if(ma>0 && ma<=b.Length-4) {
                int n=BitConverter.ToInt32(b,ma);
                if(n>=0 && n<4096 && ma+4+12*n<=b.Length)
                    for(int i=0;i<n;i++) { int p=ma+4+4*n+i*8; Link(BitConverter.ToUInt64(b,p),"material",p); }
            }
            var bonesKey=new ResourceKey(ResourceTypes.Bones,bones);
            if(bones!=0 && !skeletons.ContainsKey(bones) && assets.ContainsKey(bonesKey)) skeletons[bones]=MainPart(bonesKey);
            var boneBytes=localBones?.GetValueOrDefault(bones) ?? skeletons.GetValueOrDefault(bones);
            var joints=AnimationSet.Named(b,null);
            if(boneBytes!=null) {
                try { joints=AnimationSet.Named(b,boneBytes); }
                catch(InvalidDataException e) {
                    issues.WriteLine($"{origin}\t{key}\tnames skipped, joints retained: {e.Message}");
                }
            }
            var start=BitConverter.ToInt32(b,0x34)+16+128*joints.Count;
            for(int i=0;i<joints.Count;i++) {
                var (joint,name)=joints[i];
                var parent=BitConverter.ToUInt16(b,start+4*i+2);
                var known=!string.IsNullOrEmpty(name) ? name : thin.GetValueOrDefault(joint.Name);
                nodes.WriteLine($"{key.Name:x16}\t{bones:x16}\t{i}\t{parent}\t{joint.Name:x8}\t{known}\t{string.Join(',',joint.Position)}\t{(string.IsNullOrEmpty(name) ? known==null ? "unknown":"dictionary":"bones")}\t{origin}");
            }
        } else {
            // A matching 64-bit word is a candidate reference, never a decoded field.
            for(int i=0;i<=b.Length-8;i+=4) {
                var id=BitConverter.ToUInt64(b,i);
                if(id==0 || id==key.Name)continue;
                if(!keys.Contains(id) && !(key.Type==ResourceTypes.Material && i==24))continue;
                var role="candidate";
                if(key.Type==ResourceTypes.Material && i==24) role="parent_material";
                if(key.Type==packageType && i>=24 && i%16==8 &&
                    assets.ContainsKey(new ResourceKey(BitConverter.ToUInt64(b,i-8),id))) role="package_member";
                Link(id,role,i);
            }
        }
    } catch(Exception e) {issues.WriteLine($"{origin}\t{key}\t{e.Message}");}
}
// Index main-stream metadata only. ZIPs are opt-in and read in place.
var install=Directory.GetParent(Path.GetFullPath(args[0]))!.Parent!.FullName;
var mods=Path.Combine(install,"mods");
var pattern=new Regex(@"^[a-fA-F0-9]{16}\.patch_\d+$");
void Patch(byte[] b,string origin,string file) {
    try {
        if(b.Length<72 || BitConverter.ToUInt32(b)!=0xf0000011)throw new InvalidDataException("archive header");
        int start=checked(72+32*(int)BitConverter.ToUInt32(b,4)),n=checked((int)BitConverter.ToUInt32(b,8));
        if(start+80L*n>b.Length)throw new InvalidDataException("archive table");
        var local=new Dictionary<ulong,byte[]>();
        var parts=new List<(ResourceKey key,int pos,int size)>();
        for(int i=0;i<n;i++) {
            int p=start+i*80;
            var k=new ResourceKey(BitConverter.ToUInt64(b,p+8),BitConverter.ToUInt64(b,p));
            int pos=checked((int)BitConverter.ToUInt64(b,p+16)),size=checked((int)BitConverter.ToUInt32(b,p+56));
            if(pos+(long)size>b.Length)throw new InvalidDataException("resource bounds");
            res.WriteLine($"{k.Name:x16}\t{TypeName(k.Type)}\t{k.Type:x16}\t{full.GetValueOrDefault(k.Name)}\t{file[..16]}\t{size}\t{BitConverter.ToUInt32(b,p+64)}\t{BitConverter.ToUInt32(b,p+60)}\t{origin}");
            keys.Add(k.Name);
            if(k.Type==ResourceTypes.Bones)local[k.Name]=b[pos..(pos+size)];
            if(Interesting(k) && size>0)parts.Add((k,pos,size));
        }
        foreach(var (key,pos,size) in parts) Inspect(key,()=>b[pos..(pos+size)],origin,local);
    } catch(Exception ex) {issues.WriteLine($"{origin}\t{ex.Message}");}
}
const long maxMain=128L*1024*1024;
if(Directory.Exists(mods))foreach(var f in Directory.EnumerateFiles(mods,"*.patch_*",new EnumerationOptions{RecurseSubdirectories=true,AttributesToSkip=FileAttributes.ReparsePoint})) {
    if(!pattern.IsMatch(Path.GetFileName(f)))continue;
    var relative=Path.GetRelativePath(install,f).Replace('\\','/');
    if(new FileInfo(f).Length>maxMain){issues.WriteLine($"{relative}\toversize"); continue;}
    Patch(File.ReadAllBytes(f),relative,Path.GetFileName(f));
}
foreach(var path in args.Skip(3)) {
    using var zip=ZipFile.OpenRead(path);
    // A material or texture may be defined by a later option of the same ZIP.
    foreach(var entry in zip.Entries.Where(e=>pattern.IsMatch(e.Name) && e.Length>=72 && e.Length<=maxMain)) {
        using var stream=entry.Open();
        using var reader=new BinaryReader(stream);
        if(reader.ReadUInt32()!=0xf0000011)continue;
        long start=72+32L*reader.ReadUInt32(), count=reader.ReadUInt32();
        if(start+80L*count>entry.Length)continue;
        stream.ReadExactly(new byte[start-12]);
        var record=new byte[80];
        for(long i=0;i<count;i++) {stream.ReadExactly(record); keys.Add(BitConverter.ToUInt64(record));}
    }
    foreach(var entry in zip.Entries.Where(e=>pattern.IsMatch(e.Name))) {
        var origin=$"zip/{Path.GetFileName(path)}!{entry.FullName}".Replace('\t',' ').Replace('\r',' ').Replace('\n',' ');
        if(entry.Length>maxMain){issues.WriteLine($"{origin}\toversize");continue;}
        using var stream=entry.Open();
        var b=new byte[entry.Length];stream.ReadExactly(b);
        Patch(b,origin,entry.Name);
    }
}
Console.Error.WriteLine("Asset export complete");
