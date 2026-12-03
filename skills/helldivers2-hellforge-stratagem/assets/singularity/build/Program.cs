using HellForge.Core.GameData;

if (args.Length != 2) {
    Console.Error.WriteLine("Usage: SingularityAssets <game-data> <destination-mod>");
    return 1;
}
using var game = new GameDataReader(Path.GetFullPath(args[0]));
SingularityAssets.Build(game, Path.GetFullPath(args[1]));
return 0;
