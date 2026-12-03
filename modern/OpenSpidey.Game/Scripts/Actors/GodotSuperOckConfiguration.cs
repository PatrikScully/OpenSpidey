using OpenSpidey.Assets.Executables;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Textures;
using OpenSpidey.Core.Actors.SuperOck;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Gameplay;
using OpenSpidey.Core.Rendering;
using OpenSpidey.Game.Import;

namespace OpenSpidey.Game.Actors;

public sealed class GodotSuperOckConfiguration
{
    public required Func<ImportedAnimatedModel> ModelFactory { get; init; }
    public required Func<SourceModelLight> Light { get; init; }
    public required SourceVertexLightingState LightingState { get; init; }
    public required Func<uint> Clock { get; init; }
    public required Func<GodotSuperOckActor, bool> IsSourceCulled { get; init; }
    /// <summary>Spool texture named doc_arms2 from the loaded mission bank. Null keeps the grey vertex colour.</summary>
    public Func<string, DecodedTexture?> ArmTexture { get; init; } = _ => null;
    /// <summary>CSkinGoo texture name (carnage_bit0n_32). Null keeps the quad's grey vertex colour.</summary>
    public Func<string, DecodedTexture?> GooTexture { get; init; } = _ => null;
    /// <summary>Spool_GetModel(0xCAB96557, gObjFileRegion): the four claw bodies posed from ribbon point 18.</summary>
    public Func<string, GodotOckClaws> CreateClaws { get; init; } =
        name => throw new InvalidOperationException($"CSuperDocOck claw bodies ({name}) need the scene object library.");
    /// <summary>CQuadBit::SetTexture(0, 0) resolves to the genuine Shadow2 page.</summary>
    public required DecodedTexture ShadowTexture { get; init; }
    public required Action<SourceParticleRegistration> SourceShadowCreated { get; init; }
    public required Action<object> SourceShadowRemoved { get; init; }
    /// <summary>The panel countdown the CSuperDocOck constructor arms through the gBomb* globals.</summary>
    public MissionCountdown? Countdown { get; init; }
    /// <summary>Bound after the player is composed; grab states need PriorToVenomDistanceAttack and field_554.</summary>
    public Func<GodotEnemyPlayerBinding>? PlayerBinding { get; set; }
}

public sealed class GodotSuperOckResources(PsxLibraryRepository libraries, ReadOnlyMemory<byte> originalImage)
{
    public ImportedAnimatedModel CreateModel()
    {
        PsxAssetLibrary library = libraries.Load(PsxLibraryRepository.AssetPath(SuperOckState.ModelName));
        if (library.Animations is null || library.Animations.ClipCount == 0)
            throw new InvalidDataException("Original superock assets require animation data.");
        return ImportedAnimatedModel.Build(library.Scene, library.Textures, library.Animations, playerPartOrder: false);
    }

    public SourceModelLight ReadLight() =>
        SourceModelLight.Read(new OriginalExecutableData(originalImage).Slice(SuperOckState.LightAddress, 52).Span);
}
