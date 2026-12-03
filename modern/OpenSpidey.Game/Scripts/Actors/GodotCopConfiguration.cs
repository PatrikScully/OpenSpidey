using OpenSpidey.Assets.Textures;
using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Actors.Cops;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Game.Effects;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.Player;

namespace OpenSpidey.Game.Actors;

public sealed class GodotCopConfiguration
{
    public required Func<string, ImportedAnimatedModel> ModelFactory { get; init; }
    public required Func<GodotPlayer?> PlayerProvider { get; init; }
    public required CopCombatCoordinator CopCombat { get; init; }
    public required ThugCombatCoordinator SharedCombat { get; init; }
    public required Func<int> AttackClock { get; init; }
    public required Func<uint> Timer { get; init; }
    public required Func<int, int> Random { get; init; }
    public required Func<int> SourceConstructionOrdinal { get; init; }
    public required Func<GodotCopActor, bool> IsSourceCulled { get; init; }
    public required GodotActorSessionServices Session { get; init; }
    public required Action<ushort, FixedVector3, int> PlayPositionSound { get; init; }
    public required GodotThugNativeServices Effects { get; init; }
    /// <summary>CBaddy::MakeSpriteRing flat bits, the same SMOKE ring owner the thug path uses.</summary>
    public required GodotActorSpriteRing SpriteRings { get; init; }
    /// <summary>Mem_RecoverPointer on CCop 0x104, the trap web stuck to this cop.</summary>
    public required Func<GodotCopActor, IThugTrapWeb?> RecoverTrapWeb { get; init; }
    public required GodotPlayerGrabUpdate GrabUpdate { get; init; }
    /// <summary>shell_dc 0x9F6CA828, the CSuper shadow quad texture.</summary>
    public required DecodedTexture ShadowTexture { get; init; }
    /// <summary>The police/swat CSuper part boxes.</summary>
    public Func<string, IReadOnlyList<ActorPartBox>> CollisionBoxes { get; init; } =
        _ => throw new InvalidOperationException("Cop web contacts need the original model part boxes.");
    /// <summary>Mem_RecoverPointer on CCop 0x10C, the yank web attached to this cop.</summary>
    public Func<GodotCopActor, IThugTrapWeb?> RecoverTugWeb { get; init; } =
        _ => throw new InvalidOperationException("CCop message15 needs the player's web contact owner.");
    /// <summary>Trig_SendSignal (0x4DFFE0) over this cop's authored links.</summary>
    public Action<GodotCopActor> SendSignal { get; init; } =
        _ => throw new InvalidOperationException("CCop Baddy_SendSignal needs the scene actor directory.");
}
