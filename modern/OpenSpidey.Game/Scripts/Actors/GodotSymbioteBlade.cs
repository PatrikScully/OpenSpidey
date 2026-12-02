using Godot;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Carnage;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Game.Effects;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.Player;
using OpenSpidey.Game.World;

namespace OpenSpidey.Game.Actors;

/// <summary>A thrown CSymbioteBlade on the source BulletList (0x56EFE4), advanced by CSymbioteBlade_AI (0x41B3A0).</summary>
public partial class GodotSymbioteBlade : Node3D, ISymbioteBladeHost
{
    private GodotActorRegistry registry = null!;
    private GodotActorWorldQuery world = null!;
    private Func<uint> clock = null!;
    private Func<bool> ignoreSphereRadius = null!;
    private readonly ActorFrameTiming frameTiming = new();
    private ushort bodyFlags = 0x16;
    private bool attached;
    public SymbioteBlade Blade { get; private set; } = null!;
    public int ElapsedTicks => frameTiming.ElapsedTicks;

    internal static GodotSymbioteBlade Spawn(FixedVector3 start, FixedVector3 target, GodotActorRegistry registry,
        Func<uint, MeshInstance3D> objectMesh, Func<uint> clock, Func<bool> ignoreSphereRadius)
    {
        ArgumentNullException.ThrowIfNull(registry); ArgumentNullException.ThrowIfNull(objectMesh);
        ArgumentNullException.ThrowIfNull(clock); ArgumentNullException.ThrowIfNull(ignoreSphereRadius);
        var blade = new GodotSymbioteBlade { Name = "SymbioteBlade", registry = registry, clock = clock, ignoreSphereRadius = ignoreSphereRadius };
        try
        {
            // The 88-byte trail (0x410F50) is a ribbon renderer only; its points are not drawn yet.
            blade.Blade = SymbioteBlade.Create(start, target, registry.RandomSource, () => { });
            blade.AddChild(objectMesh(SymbioteBlade.ModelChecksum));
            registry.AddChild(blade);
            blade.world = new(blade, registry.Triggers);
            registry.SourceList(ActorUpdateGroup.Bullet).Attach(blade, blade.Advance);
            blade.attached = true;
            blade.Synchronize();
            return blade;
        }
        catch { blade.Detach(); blade.Free(); throw; }
    }

    private void Advance()
    {
        bodyFlags = frameTiming.PrepareClock(clock(), bodyFlags);
        Blade.Advance(this);
        Synchronize();
        if (Blade.Dead) QueueFree();
    }

    private void Synchronize()
    {
        ActorAngles angles = Blade.Angles;
        Transform3D transform = PsxCoordinates.CharacterTransform(FixedJointTransform.FromJoint(new(angles.X, angles.Y, angles.Z, 0, 0, 0)));
        transform.Origin = PsxCoordinates.FixedWorldPosition(Blade.Position);
        Transform = transform;
    }

    public int Random(int bound) => registry.RandomSource(bound);
    public bool SweepHitsPlayer(FixedVector3 from, FixedVector3 to, out FixedVector3 contact)
    {
        contact = default;
        if (registry.Player is not { } player) return false;
        var body = new ActorLaserBody(player, player.Controller.Position, player.ActorState.MinorRadius, player.ActorState.BodyFlags);
        if (ActorLaserCollision.CheckBodies(from, to, [body], radiusScale: 4096, ignoreRadius: ignoreSphereRadius()) is not { } hit) return false;
        contact = hit.Position;
        return true;
    }
    public void HitPlayer(ActorHit hit) =>
        (registry.Player ?? throw new InvalidOperationException("CSymbioteBlade needs the live player (MechList).")).Combat.Hit(hit);
    public SymbioteBladeLineHit? LineToItem(FixedVector3 start, FixedVector3 end)
    {
        if (world.Trace(start, end) is not { } hit) return null;
        ActorAngles normal = GodotImpactWebNativeHost.Normal(hit);
        return new(hit.Position, new(normal.X, normal.Y, normal.Z));
    }
    public int WebGroundY(FixedVector3 position) => GodotBouncingRocks.GetGroundY(world, position);
    // The impact flash bit, CCarnageHitSpark, CSymbioteBladeWallSplat/Spark and the trail ribbon are not rendered yet;
    // the blade still runs its own Rnd draw and ground probe.
    public void EmitImpactFlash(FixedVector3 position) { }
    public void SetImpactFlashSpin(short spin) { }
    public void EmitHitSpark(FixedVector3 position) { }
    public void EmitWallSplat(FixedVector3 position, FixedVector3 normal) { }
    public void EmitBladeSpark(FixedVector3 position, int groundY, FixedVector3 normal) { }
    public void UpdateTrail(FixedVector3 position) { }
    public void Retire() => Detach();

    private void Detach()
    {
        if (!attached) return;
        attached = false;
        registry.SourceList(ActorUpdateGroup.Bullet).Detach(this);
    }

    public override void _Notification(int what)
    {
        if (what == NotificationPredelete) Detach();
    }
}
