using System.Buffers.Binary;
using Godot;
using OpenSpidey.Assets.Executables;
using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Actors.LizMan;
using OpenSpidey.Core.Actors.Turret;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Rendering;
using OpenSpidey.Game.Effects;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.Player;

namespace OpenSpidey.Game.Actors;

public sealed class GodotTurretConfiguration
{
    public required Func<ImportedAnimatedModel> ModelFactory { get; init; }
    public required Func<SourceModelLight> Light { get; init; }
    public required SourceVertexLightingState LightingState { get; init; }
    public required Func<uint> Clock { get; init; }
    public required Func<GodotTurretActor, bool> IsSourceCulled { get; init; }
    public Func<int, int> Random { get; init; } = _ => throw Missing("Rnd");
    public Func<GodotPlayer?> PlayerProvider { get; init; } = () => throw Missing("gPlayer");
    /// <summary>The 0x55984C hooks.</summary>
    public Func<ActorHookPacket> Hooks { get; init; } = () => throw Missing("hook packet");
    /// <summary>The 0x559870 ApplyPose links.</summary>
    public Func<ActorPoseLinkPacket> PoseLinks { get; init; } = () => throw Missing("pose packet");
    public Func<GodotTurretEffects> Effects { get; init; } = () => throw Missing("CTurretLaser/steam bit owner");
    public Func<ushort, FixedVector3, uint> PlayPositionSound { get; init; } = (_, _) => throw Missing("SFX_PlayPos");
    public Action<uint> StopSound { get; init; } = _ => throw Missing("SFX_Stop");
    /// <summary>0x5FBEF0, which LineToSphere reads.</summary>
    public Func<bool> IgnoreSphereRadius { get; init; } = () => throw Missing("the sphere-radius flag");
    public Action<ExplosionModelParameters> CreateExplosion { get; init; } = _ => throw Missing("CWibbling3DExplosion");
    /// <summary>Adopts a CTurretChunk or CTurretBase onto the BaddyList.</summary>
    public Action<object> SpawnDebris { get; init; } = _ => throw Missing("CTurretChunk/CTurretBase");

    private static InvalidOperationException Missing(string what) => new($"CTurret needs the scene's {what}.");
}

public sealed class GodotTurretResources(PsxLibraryRepository libraries, ReadOnlyMemory<byte> originalImage)
{
    private PsxAssetLibrary Library() => libraries.Load(PsxLibraryRepository.AssetPath("turret"));

    public ImportedAnimatedModel CreateModel()
    {
        PsxAssetLibrary library = Library();
        if (library.Animations is null || library.Animations.ClipCount == 0)
            throw new InvalidDataException("Original turret assets require animation data.");
        return ImportedAnimatedModel.Build(library.Scene, library.Textures, library.Animations, playerPartOrder: false);
    }

    /// <summary>One turret.psx model as a static CBody item mesh (CTurretBase model 0, CTurretChunk model 1).</summary>
    public ArrayMesh CreateDebrisMesh(int modelIndex)
    {
        PsxAssetLibrary library = Library();
        if ((uint)modelIndex >= library.Scene.Models.Count) throw new InvalidDataException($"turret.psx has no model {modelIndex}.");
        var materials = new PsxMaterialLibrary(library.Textures);
        return PsxGeometryBuilder.BuildModel(library.Scene.Models[modelIndex], library.Scene.ColorTable, materials)
            ?? throw new InvalidDataException($"turret.psx model {modelIndex} has no source faces.");
    }

    public SourceModelLight ReadLight() =>
        SourceModelLight.Read(new OriginalExecutableData(originalImage).Slice(LizManState.LightAddress, 52).Span);

    public ActorHookPacket ReadHooks(int partCount) =>
        ActorHookPacket.Read(new OriginalExecutableData(originalImage).Slice(TurretState.HooksPacketAddress, 64).Span, partCount);

    public ActorPoseLinkPacket ReadPoseLinks(int partCount)
    {
        OriginalExecutableData data = new(originalImage);
        int count = BinaryPrimitives.ReadUInt16LittleEndian(data.Slice(TurretState.PosePacketAddress, 4).Span[2..]);
        if (count != 2) throw new InvalidDataException("Original turret pose packet must link the head under the base.");
        return ActorPoseLinkPacket.Read(data.Slice(TurretState.PosePacketAddress, checked(4 + count * 12)).Span, partCount);
    }
}
