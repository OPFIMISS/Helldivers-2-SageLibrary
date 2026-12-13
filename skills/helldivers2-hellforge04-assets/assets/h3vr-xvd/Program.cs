using HellForge.Core.GameData;
using var game=new GameDataReader(Path.GetFullPath("game/data"));
var dir=Path.GetFullPath("development/XVD129");
if(args.Contains("build")) CodWeaponAssets.Build(game,dir);
string file=Path.Combine(dir,"data","9ba626afa44a3aa3.patch_17");
var res=ResourceArchive.Read(File.ReadAllBytes(file),File.ReadAllBytes(file+".gpu_resources"),File.ReadAllBytes(file+".stream"));
var id=ResourceTypes.Hash("liuli/field_support/ice_cannon/xvd1075");
foreach(var pair in res.Where(x=>x.Key.Type==ResourceTypes.Unit||x.Key.Type==ResourceTypes.Physics))Console.WriteLine($"{ResourceTypes.Describe(pair.Key.Type)} {pair.Key.Name:X16} {pair.Value.Main.Length}");
var donor=new ResourceKey(ResourceTypes.Unit,0x2E9D0BDC48B09E60);var src=game.Read(game.Find([donor])[donor]).Main;
if(res.ContainsKey(donor) || res.ContainsKey(new(ResourceTypes.Physics,donor.Name)))throw new Exception("Shared model override");
var model=res[new(ResourceTypes.Unit,id)];var d=model.Main;
int I(byte[] a,int i)=>BitConverter.ToInt32(a,i);
if(!src.AsSpan(I(src,52),16+39*136).SequenceEqual(d.AsSpan(I(d,52),16+39*136)))throw new Exception("Skeleton");
var phys=res[new(ResourceTypes.Physics,id)].Main;foreach(int pos in new[]{8,56,64})Console.WriteLine($"physics {pos:X}: {BitConverter.ToUInt64(phys,pos):X16}");
var mt=I(d,0x70);int count=I(d,mt);Console.WriteLine($"materials {count}");if(count!=6) throw new Exception("material count");
for(int i=0;i<count;i++){
 var mat=res[new(ResourceTypes.Material,BitConverter.ToUInt64(d,mt+4+4*count+8*i))].Main;
 for(int j=0;j<I(mat,64);j++) {var tx=BitConverter.ToUInt64(mat,136+4*I(mat,64)+8*j);if(tx!=0&&!res.ContainsKey(new(ResourceTypes.Texture,tx)))throw new Exception("Missing map");}
}
var meshes=I(d,100);for(int i=0;i<I(d,meshes);i++){var at=meshes+I(d,meshes+4+i*4);var hash=I(d,meshes+4+4*I(d,meshes)+4*i);int joint=I(d,at+44);if(hash!=I(src,I(src,52)+16+132*39+joint*4))throw new Exception("mesh name");}
Console.WriteLine($"PASS {I(d,meshes)} render/shadow meshes, 39 original joints, maps resolved");
