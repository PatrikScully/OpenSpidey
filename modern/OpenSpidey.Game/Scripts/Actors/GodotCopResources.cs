using OpenSpidey.Assets.Archives;
using OpenSpidey.Assets.Models;
using OpenSpidey.Game.Import;

namespace OpenSpidey.Game.Actors;

public sealed class GodotCopResources(PkrArchive archive, PsxLibraryRepository libraries)
{
    private sealed record Resource(PsxAssetLibrary Library, IReadOnlyList<ActorPartBox> CollisionBoxes);
    private readonly Dictionary<string, Resource> loaded = new(StringComparer.OrdinalIgnoreCase);

    public ImportedAnimatedModel CreateModel(string name)
    {
        PsxAssetLibrary library = Load(name).Library;
        return ImportedAnimatedModel.Build(library.Scene, library.Textures, library.Animations!, playerPartOrder: false);
    }

    /// <summary>The model's CSuper part boxes, used by trap/yank web contacts.</summary>
    public IReadOnlyList<ActorPartBox> CollisionBoxes(string name) => Load(name).CollisionBoxes;

    private Resource Load(string name)
    {
        if (name is not ("police" or "swat")) throw new NotSupportedException($"Unknown cop model {name}.");
        string path = PsxLibraryRepository.AssetPath(name);
        if (loaded.TryGetValue(path, out Resource? resource)) return resource;
        PsxAssetLibrary library = libraries.Load(path);
        if (library.Animations is null) throw new InvalidDataException($"{path} has no original actor animations.");
        resource = new(library, PsxActorCollisionBoxes.Read(archive.Read(path)));
        loaded[path] = resource;
        return resource;
    }
}
