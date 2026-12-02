using Godot;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Turret;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Game.Effects;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.World;

namespace OpenSpidey.Game.Actors;

public sealed class GodotTurretDebrisConfiguration
{
    public required Func<int, ArrayMesh> DebrisMesh { get; init; }
    public required Func<uint> Clock { get; init; }
    public required Func<int, int> Random { get; init; }
    public required Func<GodotTurretEffects> Effects { get; init; }
}

/// <summary>Transient type401 BaddyList bodies left by CTurret::Hit: CTurretChunk (model 1) and CTurretBase (model 0).</summary>
public partial class GodotTurretDebrisActor : GodotScriptActor, IGodotSourceBaddyBody
{
    private GodotTurretDebrisConfiguration configuration = null!;
    private GodotActorWorldQuery world = null!;
    private uint bodyFlags = 0x216;
    public TurretChunkState? Chunk { get; private set; }
    public TurretBaseState? Base { get; private set; }
    public ActorFrameTiming FrameTiming { get; } = new();
    public ActorBodyMotion Body { get; } = new();
    public MeshInstance3D SourceMesh { get; private set; } = null!;
    ImportedAnimatedModel IGodotSourceBaddyBody.Model =>
        throw new NotSupportedException("CTurretChunk/CTurretBase draw a static turret.psx model, not an animated actor.");
    public override ActorUpdateGroup UpdateGroup => ActorUpdateGroup.Enemy;
    public override FixedVector3 SourcePosition => Body.Position;
    /// <summary>The constructors clear item bit 2 and set 0x200.</summary>
    public ushort ItemFlags { get => Variables.ItemFlags; set => Variables.ItemFlags = value; }
    public ushort MinorRadius => 0;
    public ushort BodyFlags => unchecked((ushort)bodyFlags);
    public uint BehaviorFlags => 0;
    public short Health => 0;

    public static GodotTurretDebrisActor Create(object state, GodotActorRegistry registry, GodotTurretDebrisConfiguration configuration)
    {
        ArgumentNullException.ThrowIfNull(registry); ArgumentNullException.ThrowIfNull(configuration);
        var actor = new GodotTurretDebrisActor { configuration = configuration };
        try
        {
            actor.ScriptState = new() { ActorType = TurretChunkState.Type, NodeId = ushort.MaxValue };
            actor.Variables = new(actor.ScriptState, registry) { CollisionRadius = 0, ItemFlags = 0x200 };
            actor.Lifecycle = new(true, false);
            actor.world = new(actor, registry.Triggers);
            int model;
            switch (state)
            {
                case TurretChunkState chunk: actor.Chunk = chunk; model = TurretChunkState.ModelIndex; actor.Name = "OriginalTurretChunk"; break;
                case TurretBaseState turretBase: actor.Base = turretBase; model = TurretBaseState.ModelIndex; actor.Name = "OriginalTurretBase"; break;
                default: throw new ArgumentException("Turret debris is a CTurretChunk or CTurretBase.", nameof(state));
            }
            actor.SourceMesh = new MeshInstance3D { Name = "OriginalTurretModel", Mesh = configuration.DebrisMesh(model) };
            actor.AddChild(actor.SourceMesh);
            actor.Synchronize();
            return actor;
        }
        catch { actor.Free(); throw; }
    }

    internal override void Begin() => Synchronize();

    internal override void Advance()
    {
        SourceUpdates++;
        bodyFlags = FrameTiming.PrepareClock(configuration.Clock(), unchecked((ushort)bodyFlags));
        if (Chunk is { } chunk)
        {
            chunk.Advance(FrameTiming.ElapsedTicks, (from, to) => world.Trace(from, to, includeEnvironmentalActors: true) is not null);
            if (!chunk.Alive) { bodyFlags |= 0x40; ItemFlags |= 1; Lifecycle.Kill(); }
        }
        else if (Base!.Advance(FrameTiming.ElapsedTicks, configuration.Random) is { } steam) configuration.Effects().EmitSteam(steam);
        Synchronize();
    }

    private void Synchronize()
    {
        Body.Position = Chunk?.Position ?? Base!.Position;
        Body.Angles = Chunk?.Angles ?? Base!.Angles;
        Variables.Position = Body.Position;
        Transform3D transform = PsxCoordinates.CharacterTransform(FixedJointTransform.FromJoint(new(Body.Angles.X, Body.Angles.Y, Body.Angles.Z, 0, 0, 0)));
        transform.Origin = PsxCoordinates.FixedWorldPosition(Body.Position);
        Transform = transform;
        Visible = (ItemFlags & 0x8001) == 0;
    }

    /// <summary>CBody::Hit (vtable slot 3, 0x460710) accepts the contact without changing the body.</summary>
    public bool Hit(ActorHit hit) => true;
    // CTurretChunk/CTurretBase AI never reads CMessages; the list only empties at deletion.
    public void ReceiveMessage(int code, object? sender, FixedVector3 vector = default) { }
    public void MarkSourceBodyDead() => bodyFlags |= 0x40;
}
