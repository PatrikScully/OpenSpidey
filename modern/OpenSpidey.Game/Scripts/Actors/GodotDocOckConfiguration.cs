using OpenSpidey.Assets.Executables;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Textures;
using OpenSpidey.Core.Actors.DocOck;
using OpenSpidey.Core.Rendering;
using OpenSpidey.Game.Import;

namespace OpenSpidey.Game.Actors;

public sealed class GodotDocOckConfiguration
{
    public required Func<ImportedAnimatedModel> ModelFactory { get; init; }
    public required Func<SourceModelLight> Light { get; init; }
    public required SourceVertexLightingState LightingState { get; init; }
    public required Func<uint> Clock { get; init; }
    public required Func<bool> WhatIf { get; init; }
    public required Action<DocOckState> CreateHealthBar { get; init; }
    public required Func<GodotDocOckActor, bool> IsSourceCulled { get; init; }
    /// <summary>Spool texture named doc_arms1 from the loaded mission bank. Null keeps the grey vertex colour.</summary>
    public Func<string, DecodedTexture?> ArmTexture { get; init; } = _ => null;
    /// <summary>Spool_GetModel(0xCAB96557, gObjFileRegion): the four claw bodies posed from ribbon point 18.</summary>
    public Func<string, GodotOckClaws> CreateClaws { get; init; } =
        name => throw new InvalidOperationException($"CDocOc claw bodies ({name}) need the scene object library.");
    /// <summary>Panel_DestroyHealthBar, called by the CDocOc destructor (0x4346F0).</summary>
    public Action DestroyHealthBar { get; init; } = () => { };
    /// <summary>gBossRelated (0x56E998), shared with the other bosses.</summary>
    public GodotBossGlobalOwner? BossGlobal { get; init; }
    /// <summary>byte_682770: a Redbook XA is playing.</summary>
    public Func<bool> SpeechBusy { get; init; } =
        () => throw new InvalidOperationException("CDocOc death waits on the session Redbook XA player.");
    /// <summary>The CSwitch bodies of ControlBaddyList in source order.</summary>
    public Func<IReadOnlyList<GodotSwitchActor>> ControlSwitches { get; init; } =
        () => throw new NotSupportedException("CDocOc::Initialise needs the source control list.");
    /// <summary>CameraList (0x56F3B8): the bound session camera, null before CPlayer/CCamera exist.</summary>
    public Func<Player.PlayerFollowCamera?> Camera { get; init; } = () => null;
    /// <summary>CPlayer, CCamera and web contacts, available once the player is bound.</summary>
    public Func<GodotEnemyPlayerBinding> PlayerBinding { get; init; } =
        () => throw new InvalidOperationException("CDocOc::AI needs the bound CPlayer/CCamera.");
}

public sealed class GodotDocOckResources(PsxLibraryRepository libraries, ReadOnlyMemory<byte> originalImage)
{
    public ImportedAnimatedModel CreateModel()
    {
        PsxAssetLibrary library = libraries.Load(PsxLibraryRepository.AssetPath(DocOckState.ModelName));
        if (library.Animations is null || library.Animations.ClipCount == 0)
            throw new InvalidDataException("Original docock assets require animation data.");
        return ImportedAnimatedModel.Build(library.Scene, library.Textures, library.Animations, playerPartOrder: false);
    }

    public SourceModelLight ReadLight() =>
        SourceModelLight.Read(new OriginalExecutableData(originalImage).Slice(DocOckState.LightAddress, 52).Span);
}
