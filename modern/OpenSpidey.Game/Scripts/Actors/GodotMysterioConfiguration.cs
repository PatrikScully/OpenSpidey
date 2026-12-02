using OpenSpidey.Assets.Executables;
using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Actors.Mysterio;
using OpenSpidey.Core.Cameras;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Rendering;
using OpenSpidey.Game.Import;

namespace OpenSpidey.Game.Actors;

/// <summary>Real scene dependencies for source311 and its type329 soft spots; the session binds the camera and XA hooks.</summary>
public sealed class GodotMysterioConfiguration
{
    public required Func<ImportedAnimatedModel> ModelFactory { get; init; }
    public required Func<string, ImportedAnimatedModel> SoftSpotModelFactory { get; init; }
    public required Func<SourceModelLight> Light { get; init; }
    public required SourceVertexLightingState LightingState { get; init; }
    public required Func<uint> Clock { get; init; }
    public required Func<GodotMysterioActor, bool> IsSourceCulled { get; init; }
    public required Func<GodotMysterioSoftSpotActor, bool> IsSoftSpotCulled { get; init; }
    public Func<int> AttackClock { get; init; } = () => throw new InvalidOperationException("CMysterio needs the 0x5FCCF4 attack clock.");
    public Func<int, int> Random { get; init; } = _ => throw new InvalidOperationException("CMysterio needs the source Rnd stream.");
    /// <summary>Panel_CreateHealthBar(this, 311) (0x463610).</summary>
    public Action<MysterioState> CreateHealthBar { get; init; } = _ => { };
    /// <summary>CPlayer, CCamera and controller feedback, available once the player is bound.</summary>
    public Func<GodotEnemyPlayerBinding> PlayerBinding { get; init; } =
        () => throw new InvalidOperationException("CMysterio::AI needs the bound CPlayer/CCamera.");
    /// <summary>SFX_PlayPos, SFX_Play(id, 0x3FFF, 0) and SFX_Stop on the scene sound channels.</summary>
    public Func<uint, FixedVector3, uint> PlaySoundAt { get; init; } =
        (_, _) => throw new InvalidOperationException("CMysterio SFX_PlayPos needs the scene sound channels.");
    public Func<uint, short, uint> PlaySound { get; init; } =
        (_, _) => throw new InvalidOperationException("CMysterio SFX_Play needs the scene sound channels.");
    public Action<uint> StopSound { get; init; } = _ => throw new InvalidOperationException("CMysterio SFX_Stop needs the scene sound channels.");
    /// <summary>CCamera::SetMode(17), BossCamSpinRate 511, SetTripodInterpolationMode(4, 8, 4) and gBoss 0x56E998.</summary>
    public Action<CameraFocusTarget> BeginBossCamera { get; set; } =
        _ => throw new NotSupportedException("CMysterio::AI boss camera (CAMERAMODE 17) requires the session BindCamera hook.");
    public Action<CameraFocusTarget?> SetGlobalBoss { get; set; } = _ => { };
    /// <summary>Redbook_XAPlay (0x479EE0) and Redbook_XASetVol (0x4798A0).</summary>
    public Func<int, int, int, bool> TryPlaySpeech { get; set; } =
        (_, _, _) => throw new InvalidOperationException("CMysterio::PlayXAPlease needs the session speech host.");
    public Action<int> SetSpeechVolume { get; set; } =
        _ => throw new InvalidOperationException("CMysterio::DieMyst Redbook_XASetVol needs the session speech host.");
    public Func<uint> SourceClock { get; set; } = () => 0;
    /// <summary>gSecondPhase 0x60D880 for this scene.</summary>
    public int SecondPhase { get; set; }
    /// <summary>The two CMysterioLaser handles 0x60D980 and 0x60D988.</summary>
    public MysterioLaser?[] Lasers { get; } = new MysterioLaser?[2];
}

/// <summary>Original mysterio.psx, softspot.psx/softeyes.psx and M3d_MysterioLight at 0x54E0F0.</summary>
public sealed class GodotMysterioResources(PsxLibraryRepository libraries, ReadOnlyMemory<byte> originalImage)
{
    public ImportedAnimatedModel CreateModel() => Build(MysterioState.ModelName);

    public ImportedAnimatedModel CreateSoftSpotModel(string name) => Build(name);

    public SourceModelLight ReadLight() =>
        SourceModelLight.Read(new OriginalExecutableData(originalImage).Slice(MysterioState.LightAddress, 52).Span);

    private ImportedAnimatedModel Build(string name)
    {
        PsxAssetLibrary library = libraries.Load(PsxLibraryRepository.AssetPath(name));
        if (library.Animations is null || library.Animations.ClipCount == 0)
            throw new InvalidDataException($"Original {name} assets require animation data.");
        return ImportedAnimatedModel.Build(library.Scene, library.Textures, library.Animations, playerPartOrder: false);
    }
}
