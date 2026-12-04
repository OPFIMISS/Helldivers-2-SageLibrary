using HellForge.Core.GameData;

if(args.Length!=2) throw new ArgumentException("usage: <game-data> <mod-root>");
using var game=new GameDataReader(Path.GetFullPath(args[0]));
CodWeaponAssets.Build(game,Path.GetFullPath(args[1]));
