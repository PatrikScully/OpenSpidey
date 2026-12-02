using Godot;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Actors.Turret;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.Player;
using OpenSpidey.Game.World;

namespace OpenSpidey.Game.Actors;

/// <summary>Source325 CTurret: constructor 0x4E4780, AI 0x4E49F0, Hit 0x4E4C70 and ~CTurret 0x4E4900.
/// The constructor never calls ParseScript, so the authored script is never run.</summary>
public partial class GodotTurretActor : GodotScriptActor, IActorScriptHost, IGodotSourceBaddyBody, ITurretHost, ITurretDeathHost,
    ITurretLaserHost
{
    private GodotActorRegistry registry = null!;
    private GodotTurretConfiguration configuration = null!;
    private bool begun;
    private bool destroyed;
    private GodotBaddyDeathHost? death;
    private TurretLaserState? laser;
    private FixedJointTransform[] hookPose = [];
    public TurretState State { get; private set; } = null!;
    public ActorBodyMotion Body { get; private set; } = null!;
    public ImportedAnimatedModel Model { get; private set; } = null!;
    public GodotSourceVertexLighting Lighting { get; private set; } = null!;
    public ActorFrameTiming FrameTiming { get; } = new();
    public ThugMessageQueue Messages { get; } = new();
    public GodotActorWorldQuery World { get; private set; } = null!;
    public FixedJointTransform SourceTransformBasis { get; private set; }
    public FixedVector3 SourceTransformTranslation { get; private set; }
    public override ActorUpdateGroup UpdateGroup => ActorUpdateGroup.Enemy;
    public override FixedVector3 SourcePosition => Body.Position;
    public ushort ItemFlags { get => Variables.ItemFlags; set => Variables.ItemFlags = value; }
    public ushort MinorRadius => State.MinorRadius;
    public ushort BodyFlags => unchecked((ushort)State.BodyFlags);
    public uint BehaviorFlags => State.TargetFlags;
    public short Health => State.Health;
    public uint PlayerDistance { get; private set; }
    public TurretLaserState? Laser => laser;

    public static GodotTurretActor Create(TriggerNode node, GodotActorRegistry registry, GodotTurretConfiguration configuration)
    {
        ArgumentNullException.ThrowIfNull(registry);
        ArgumentNullException.ThrowIfNull(configuration);
        TriggerActorDefinition definition = TriggerActorDefinition.Read(node);
        if (definition.ActorType != TurretState.Type)
            throw new NotSupportedException("Turret factory requires source325.");
        int ordinal = registry.BaddyConstruction.RequireCurrentOrdinal();
        var actor = new GodotTurretActor { Name = $"Turret{node.Id}", registry = registry, configuration = configuration, Definition = definition };
        try
        {
            actor.State = new(node.Id, registry.Environment.LevelId, ordinal);
            if (definition.ClearsBodyFlag2) actor.State.BodyFlags &= ~2u;
            actor.Body = new()
            {
                Position = new FixedVector3(definition.Position.X, definition.Position.Y, definition.Position.Z) << 12,
                Angles = new(definition.Orientation.X, definition.Orientation.Y, definition.Orientation.Z),
                LinearDamping = new(1, 1, 1), AngularDamping = new(1, 1, 1)
            };
            actor.ScriptState = new() { ActorType = TurretState.Type, NodeId = node.Id };
            actor.Variables = new(actor.ScriptState, registry)
            {
                Position = actor.Body.Position, GroundOffset = 100, CollisionRadius = actor.State.MinorRadius,
                ItemFlags = 2, AnimationSpeed = 0x10000, Health = actor.State.Health
            };
            actor.Lifecycle = new(!definition.ClearsBodyFlag2, false);
            actor.World = new(actor, registry.Triggers);
            actor.Model = configuration.ModelFactory();
            actor.Model.AdvanceAutomatically = false;
            actor.AddChild(actor.Model);
            actor.Lighting = new(actor.Model, configuration.Light(), configuration.LightingState);
            // The definition still carries the authored script bytes; CTurret stores the cursor but never parses it.
            actor.Runtime = new(new ActorScriptCursor(definition.BehaviorData,
                checked(node.SourceOffset + definition.ObjectDataOffset + 18)), actor);
            actor.AddChild(new GodotNativeDestructionObserver { Name = "TurretDestructor", Destroyed = actor.DestroySourceOwnedState });
            registry.ActorRemoved += actor.OnSourceRemoved;
            registry.ActorDistanceMeasured += actor.OnDistanceMeasured;
            TurretBrain.Construct(actor.State, () => { });
            actor.Model.RunClip(0);
            actor.BuildTransform();
            return actor;
        }
        catch { actor.Free(); throw; }
    }

    internal override void Begin()
    {
        begun = true;
        BuildTransform();
    }

    internal override void Advance()
    {
        SourceUpdates++;
        State.BodyFlags = FrameTiming.Prepare(configuration.Clock(), unchecked((ushort)State.BodyFlags), ItemFlags,
            new(Model.Playback.Frame, Model.Playback.ClipId, Model.Playback.Direction));
        if ((ItemFlags & 2) != 0) FrameTiming.RecordAnimationElapsed(Model.AdvanceSourceTicks(FrameTiming.ElapsedTicks));
        TurretBrain.Advance(State, this, configuration.Random);
        Variables.Position = Body.Position;
        Variables.Health = State.Health;
        Model.Visible = (ItemFlags & 0x8001) == 0;
    }

    public override void _Process(double delta)
    {
        if (!begun || destroyed || registry.Player is null) return;
        ItemFlags = configuration.IsSourceCulled(this) ? (ushort)(ItemFlags | 0x8000) : (ushort)(ItemFlags & 0x7FFF);
        Model.Visible = (ItemFlags & 0x8001) == 0;
    }

    public void BuildTransform()
    {
        ActorAngles angles = Body.Angles;
        SourceTransformBasis = FixedJointTransform.FromJoint(new(angles.X, angles.Y, angles.Z, 0, 0, 0));
        SourceTransformTranslation = Body.Position >> 12;
        Transform3D transform = PsxCoordinates.CharacterTransform(SourceTransformBasis);
        transform.Origin = PsxCoordinates.FixedWorldPosition(SourceTransformTranslation << 12);
        Transform = transform;
    }

    // ITurretHost.
    public ushort InputFlags
    {
        get => ScriptState.PendingSignals;
        set => ScriptState.PendingSignals = value;
    }
    public int ElapsedTicks => FrameTiming.ElapsedTicks;
    public TurretPlayer? Player => configuration.PlayerProvider() is { } player
        ? new TurretPlayer(player, player.Controller.Position, (player.ActorState.BodyFlags & 0x40) != 0, player.ActorState.InvisibilityFlag != 0)
        : null;
    public bool HasMessages => Messages.Head is not null;
    public void DeleteAllMessages() => Messages.Cleanup(all: true);
    public void RunFirstAnimation() => Model.RunClip(0);
    public int GroundHeight(FixedVector3 position, int above, int below) => World.GroundHeight(position, above, below);
    public FixedVector3 PositionOf(object target) => target is GodotPlayer player
        ? player.Controller.Position : throw new NotSupportedException("CTurret only tracks gPlayer through 0x378.");
    public FixedVector3 HookPosition(int hook)
    {
        ActorHook source = configuration.Hooks().Hooks[hook];
        if (hookPose.Length != Model.SourcePartCount) hookPose = new FixedJointTransform[Model.SourcePartCount];
        for (int part = 0; part < hookPose.Length; part++) hookPose[part] = Model.GetSourcePartPose(part);
        return ActorHookPosition.Evaluate(Body.Position, SourceTransformTranslation, SourceTransformBasis, hookPose, source);
    }
    public bool HasJoints => Model.HasSourceJoints;
    public void ApplyPose()
    {
        Model.InitializeSourceJoints(configuration.PoseLinks());
        if ((ItemFlags & 4) != 0) BuildTransform();
        Model.ApplySourceJointPose((ItemFlags & 4) != 0);
    }
    public void SetHeadJoint(short pitch, short yaw) =>
        Model.SetSourceJoint(1, Model.GetSourceJoint(1) with { RotationX = pitch, RotationY = yaw });
    public bool LaserPresent => laser is not null && configuration.Effects().Contains(laser);
    public void CreateLaser() => laser = configuration.Effects().CreateLaser();
    public void DeleteLaser()
    {
        if (laser is not null) configuration.Effects().DeleteLaser(laser);
        laser = null;
    }
    public void SetLaserPosition(FixedVector3 start, ActorAngles direction) =>
        (laser ?? throw new InvalidOperationException("CTurretLaser::SetPos without a live 0x370 laser.")).SetPosition(start, direction, this, configuration.Random);
    public uint PlayPositionSound(ushort sound, FixedVector3 position) => configuration.PlayPositionSound(sound, position);
    public void StopSound(uint handle) => configuration.StopSound(handle);

    // ITurretLaserHost.
    public uint Timer => configuration.Clock();
    public TurretLaserWorldHit? TraceWorld(FixedVector3 start, FixedVector3 end)
    {
        GodotActorWorldHit? hit = World.Trace(start, end, includeEnvironmentalActors: true);
        return hit is null ? null : new(hit.Position, GodotImpactWebNativeHost.Normal(hit).Y);
    }
    public TurretLaserBodyHit? LineToPlayer(FixedVector3 start, FixedVector3 end)
    {
        if (configuration.PlayerProvider() is not { } player) return null;
        var body = new ActorLaserBody(player, player.Controller.Position, player.ActorState.MinorRadius, player.ActorState.BodyFlags);
        return ActorLaserCollision.CheckBodies(start, end, [body], null, 4096, configuration.IgnoreSphereRadius()) is { } contact
            ? new(contact.Body.Identity, contact.Position) : null;
    }
    public void HitBody(object body, ActorHit hit)
    {
        if (body is not GodotPlayer player) throw new NotSupportedException("CTurretLaser only strikes gPlayer's list.");
        player.Combat.Hit(hit);
    }
    public void CreateSmoke(FixedVector3 position) => configuration.Effects().EmitLaserSmoke(position);

    // ITurretDeathHost.
    public void CreateExplosion(ExplosionModelParameters parameters) => configuration.CreateExplosion(parameters);
    public void CreateChunk(FixedVector3 position, ActorAngles angles, FixedVector3 velocity) =>
        configuration.SpawnDebris(new TurretChunkState(position, angles, velocity, configuration.Random));
    public void CreateBase(FixedVector3 position, ActorAngles angles) => configuration.SpawnDebris(new TurretBaseState(position, angles));
    private GodotBaddyDeathHost Death => death ??= new(registry, this)
    {
        GetBodyFlags = () => State.BodyFlags, SetBodyFlags = value => State.BodyFlags = value,
        GetItemFlags = () => ItemFlags, SetItemFlags = value => ItemFlags = value, BehaviorFlags2A8 = () => State.CombatFlags
    };
    /// <summary>CBaddy::Die(0) (0x404320).</summary>
    public void Die()
    {
        if (State.IsDead) return;
        BaddyDeath.Die(Death, 0);
        Lifecycle.Kill();
    }

    public bool Hit(ActorHit hit) => TurretBrain.Hit(State, hit.Flags, hit.Damage, this);
    public void MarkSourceBodyDead() => State.BodyFlags |= 0x40;
    public void ReceiveMessage(int code, object? sender, FixedVector3 vector = default) =>
        Messages.Enqueue(new ThugMessage(code, sender) { Vector0 = vector });

    public short ReadVariable(ushort variable, ActorScriptCursor operands) => Variables.Read(variable, operands);
    public void WriteVariable(ushort variable, ActorScriptCursor operands) => Variables.Write(variable, operands);
    public ActorScriptCursor ScriptAtNode(ushort nodeId) => registry.ScriptAtNode(nodeId);
    public bool PlayerCeilingCheck(short x, short z) => registry.PlayerCeilingCheck(x, z);
    public void FlashCompass() => registry.FlashCompass();
    /// <summary>The script fast-forward has already claimed byte 0x211.</summary>
    void IActorScriptHost.SendDeathPulse() => Death.PulseLinks();
    public void SendDeathPulse() => Death.SendDeathPulse();
    public void Retire() { SendDeathPulse(); MarkSourceBodyDead(); ItemFlags |= 1; Lifecycle.Kill(); }
    public bool ExecuteCommand(ushort opcode, ActorScriptCursor operands, ActorScriptEnvironment environment) =>
        throw new InvalidOperationException($"Turret{Definition.NodeId}: CTurret (0x4E4780) never parses its script, so command 0x{opcode:X4} cannot run.");

    private void OnDistanceMeasured(GodotScriptActor actor, uint distance) { if (ReferenceEquals(actor, this)) PlayerDistance = distance; }
    private void OnSourceRemoved(GodotScriptActor actor) { if (ReferenceEquals(actor, this)) DestroySourceOwnedState(); }
    /// <summary>~CTurret (0x4E4900) and DeleteStuff (0x4E49A0): delete the laser and stop the 0x340 loop.</summary>
    private void DestroySourceOwnedState()
    {
        if (destroyed) return;
        destroyed = true;
        registry.ActorRemoved -= OnSourceRemoved;
        registry.ActorDistanceMeasured -= OnDistanceMeasured;
        if (laser is not null && configuration.Effects().Contains(laser)) configuration.Effects().DeleteLaser(laser);
        laser = null;
        if (State.LaserSound != 0) { configuration.StopSound(State.LaserSound); State.LaserSound = 0; }
        Messages.Cleanup(all: true);
    }
}
