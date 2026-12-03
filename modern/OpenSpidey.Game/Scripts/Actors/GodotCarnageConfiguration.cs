using Godot;
using OpenSpidey.Assets.Archives;
using OpenSpidey.Assets.Executables;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Textures;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Carnage;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Cameras;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Rendering;
using OpenSpidey.Game.Import;

namespace OpenSpidey.Game.Actors;

/// <summary>Real scene dependencies for source314; the session binds the camera and speech hooks to their canonical owners.</summary>
public sealed class GodotCarnageConfiguration
{
    public required Func<ImportedAnimatedModel> ModelFactory { get; init; }
    public required Func<SourceModelLight> Light { get; init; }
    public required SourceVertexLightingState LightingState { get; init; }
    public required Func<uint> Clock { get; init; }
    public required Func<GodotCarnageActor, bool> IsSourceCulled { get; init; }
    /// <summary>carnage.psx CSuper part boxes for melee and trap/yank web contacts.</summary>
    public Func<IReadOnlyList<ActorPartBox>> CollisionBoxes { get; init; } =
        () => throw new InvalidOperationException("CCarnage melee/web contacts need carnage.psx part boxes.");
    /// <summary>The object-file region models: CSymbioteBlade 0x90581B70. The sonic bubble uses the wobbling builder.</summary>
    public Func<uint, MeshInstance3D> ObjectMesh { get; init; } =
        checksum => throw new InvalidOperationException($"CCarnage object model {checksum:X8} needs the scene object library.");
    /// <summary>CreateSonicBubbleVertexWobbler (0x41B9B0), called from the CCarnage constructor.</summary>
    public Func<Func<int, int>, VertexWobbleState> CreateSonicBubbleWobble { get; init; } =
        _ => throw new InvalidOperationException("CCarnage::CreateSonicBubbleVertexWobbler needs the object-region sonic bubble model.");
    /// <summary>CSonicBubble drawn from the SModel vertices that wobbler is already moving.</summary>
    public Func<VertexWobbleState, GodotSonicBubble> CreateSonicBubbleMesh { get; init; } =
        _ => throw new InvalidOperationException("CSonicBubble needs the object-region sonic bubble model.");
    /// <summary>Panel_CreateHealthBar(this, 314) (0x463610).</summary>
    public Action<CarnageState> CreateHealthBar { get; init; } = _ => { };
    /// <summary>CPlayer, CCamera, web contacts and combat owners, available once the player is bound.</summary>
    public Func<GodotEnemyPlayerBinding> PlayerBinding { get; init; } =
        () => throw new InvalidOperationException("CCarnage::AI needs the bound CPlayer/CCamera.");
    /// <summary>CameraList (0x56F3B8): the player's follow camera once the player is bound.</summary>
    public Func<OpenSpidey.Game.Player.PlayerFollowCamera> Camera { get; init; } =
        () => throw new InvalidOperationException("CCarnage::AI needs CameraList.");
    /// <summary>Actor-owned trap (false) or tug (true) web contact behind CBaddy 0x104/0x10C; null when none exists.</summary>
    public Func<GodotCarnageActor, bool, IThugTrapWeb?> RecoverWeb { get; init; } = (_, _) => null;
    /// <summary>Bound after BindCamera to gBossRelated 0x56E998 via GodotScorpionEncounterRuntime.</summary>
    public Action<CameraFocusTarget?> SetGlobalBoss { get; set; } =
        _ => throw new NotSupportedException("CCarnage::Initialise gBossRelated needs the session BindCamera hook.");
    /// <summary>Redbook_XAPlayPos (0x479D30: XAPlay 0x479EE0 plus the retained bank/slot/vblank) at the given position and priority.</summary>
    public Func<int, int, FixedVector3, int, bool> TryPlayPositionSpeech { get; set; } =
        (_, _, _, _) => throw new InvalidOperationException("CCarnage::PlayXA needs the session speech host.");
    /// <summary>CSkinGoo texture name (carnage_bit0n_32) from the loaded level bank. Null keeps the quad's grey vertex colour.</summary>
    public Func<string, DecodedTexture?> GooTexture { get; init; } = _ => null;
    /// <summary>CQuadBit::SetTexture(0, 0) resolves to the genuine Shadow2 page.</summary>
    public required DecodedTexture ShadowTexture { get; init; }
    public required Action<SourceParticleRegistration> SourceShadowCreated { get; init; }
    public required Action<object> SourceShadowRemoved { get; init; }
    /// <summary>gCarnageXaRelated (0x550D81) is set while no XA plays; gCarnageXaRelatedTwo (0x68276C) is the post-XA countdown.</summary>
    public Func<bool> XaIdle { get; set; } = () => throw new InvalidOperationException("CCarnage XA gating needs the session speech host.");
    public Func<int> XaCooldown { get; set; } = () => throw new InvalidOperationException("CCarnage XA gating needs the session speech host.");
}

/// <summary>Original carnage.psx model, M3d_CarnageLight at 0x548980 and the object-region bubble and blade models.</summary>
public sealed class GodotCarnageResources(PkrArchive archive, PsxLibraryRepository libraries, ReadOnlyMemory<byte> originalImage)
{
    private IReadOnlyList<ActorPartBox>? collisionBoxes;

    public ImportedAnimatedModel CreateModel()
    {
        PsxAssetLibrary library = libraries.Load(PsxLibraryRepository.AssetPath(CarnageState.ModelName));
        if (library.Animations is null || library.Animations.ClipCount == 0)
            throw new InvalidDataException("Original carnage assets require animation data.");
        return ImportedAnimatedModel.Build(library.Scene, library.Textures, library.Animations, playerPartOrder: false);
    }

    public IReadOnlyList<ActorPartBox> CollisionBoxes()
    {
        if (collisionBoxes is not null) return collisionBoxes;
        string path = PsxLibraryRepository.AssetPath(CarnageState.ModelName);
        PsxAssetLibrary library = libraries.Load(path);
        if (library.Animations is null) throw new InvalidDataException($"{path} has no original actor animations.");
        IReadOnlyList<ActorPartBox> boxes = PsxActorCollisionBoxes.Read(archive.Read(path));
        if (boxes.Count != library.Animations.Parents.Count)
            throw new InvalidDataException($"{path} collision parts do not match its source skeleton.");
        return collisionBoxes = boxes;
    }

    public SourceModelLight ReadLight() =>
        SourceModelLight.Read(new OriginalExecutableData(originalImage).Slice(CarnageState.LightAddress, 52).Span);

    /// <summary>CreateSonicBubbleVertexWobbler (0x41B9B0) against every vertex of model 0xE9DD4877. Indices are 0..36.</summary>
    public static VertexWobbleState CreateSonicBubbleWobble(PsxAssetLibrary objects, Func<int, int> random)
    {
        ArgumentNullException.ThrowIfNull(objects);
        ArgumentNullException.ThrowIfNull(random);
        PsxModel model = objects.Scene.Models[objects.FindModel(CarnageState.SonicBubbleModelChecksum)];
        if (model.Vertices.Count < SonicBubbleVertexWobble.VertexCount)
            throw new InvalidDataException(
                $"Sonic bubble model {CarnageState.SonicBubbleModelChecksum:X8} has {model.Vertices.Count} vertices; CVertexWobble indexes 0..36.");
        var positions = new (short X, short Y, short Z)[model.Vertices.Count];
        for (int index = 0; index < positions.Length; index++)
        {
            System.Numerics.Vector3 position = model.Vertices[index].Position;
            positions[index] = ((short)position.X, (short)position.Y, (short)position.Z);
        }
        return SonicBubbleVertexWobble.Create(new VertexWobbleModel(positions), random);
    }

    /// <summary>CSonicBubble mesh for the vertices CreateSonicBubbleWobble is mutating.</summary>
    public static GodotSonicBubble CreateSonicBubble(PsxAssetLibrary objects, IReadOnlyList<DecodedTexture> textures,
        VertexWobbleState wobble)
    {
        ArgumentNullException.ThrowIfNull(objects);
        ArgumentNullException.ThrowIfNull(textures);
        ArgumentNullException.ThrowIfNull(wobble);
        PsxModel model = objects.Scene.Models[objects.FindModel(CarnageState.SonicBubbleModelChecksum)];
        return GodotSonicBubble.Create(model, objects.Scene.ColorTable, textures, wobble);
    }

    /// <summary>Spool_GetModel(checksum, gObjFileRegion) built with the region's textures.</summary>
    public static MeshInstance3D CreateObjectMesh(PsxAssetLibrary objects, IReadOnlyList<DecodedTexture> textures, uint checksum)
    {
        ArgumentNullException.ThrowIfNull(objects);
        ArgumentNullException.ThrowIfNull(textures);
        PsxModel model = objects.Scene.Models[objects.FindModel(checksum)];
        ArrayMesh mesh = PsxGeometryBuilder.BuildModel(model, objects.Scene.ColorTable, new PsxMaterialLibrary(textures))
            ?? throw new InvalidDataException($"Original object model {checksum:X8} has no geometry.");
        return new MeshInstance3D { Name = $"ObjectModel{checksum:X8}", Mesh = mesh };
    }
}
