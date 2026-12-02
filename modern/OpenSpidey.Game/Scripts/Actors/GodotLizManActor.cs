using System.Buffers.Binary;
using Godot;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.LizMan;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Missions;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.World;
using OpenSpidey.Game.Player;

namespace OpenSpidey.Game.Actors;

/// <summary>Original source317 LizMan CBaddy: construction, init/guard AI leaves and module lifetime.</summary>
public partial class GodotLizManActor : GodotScriptActor, ILizManWebHost, ILizManMessageWebHost, ILizManWebTugHost, IGodotSourceBaddyBody, IActorScriptHost, IActorHeightHost, IActorAttackMonitorHost
{
    private const string WebWrapPoseLinks =
        "000013000000ffff00000000000000000200000000000000000000000100020000000000000000000a000100000000000000000009000a0000000000000000000700010000000000000000000600070000000000000000000800060000000000000000000400010000000000000000000300040000000000000000000500030000000000000000001000000000000000000000000f001000000000000000000011000f0000000000000000001200110000000000000000000c00000000000000000000000b000c0000000000000000000d000b0000000000000000000e000d000000000000000000";
    private GodotActorRegistry registry = null!;
    private GodotLizManConfiguration configuration = null!;
    private LizManBrain brain = null!;
    private bool begun;
    private bool destroyed;
    private uint playerDistance;
    private FixedJointTransform[] hookPose = [];
    private readonly List<LizManFight.Spit> spits = [];
    private IReadOnlyList<FixedVector3>? throwPoints;
    public LizManState State { get; private set; } = null!;
    public LizManStateFlags StateFlags { get; } = new();
    public LizManAttackOwnership AttackOwnership => configuration.AttackOwnership;
    public ActorProcedureState Actor { get; private set; } = null!;
    public ActorProcedureList Procedures { get; } = new();
    public ActorBodyMotion Body => Actor.Body;
    public ActorHeightController Height { get; private set; } = null!;
    public ActorWaypointRoute Route { get; private set; } = null!;
    public ActorPathController Path { get; private set; } = null!;
    public ImportedAnimatedModel Model { get; private set; } = null!;
    public GodotSourceVertexLighting Lighting { get; private set; } = null!;
    public GodotActorWorldQuery World { get; private set; } = null!;
    public ThugMessageQueue Messages { get; } = new();
    public ActorFrameTiming FrameTiming { get; } = new();
    public FixedJointTransform SourceTransformBasis { get; private set; }
    public override ActorUpdateGroup UpdateGroup => ActorUpdateGroup.Enemy;
    public override FixedVector3 SourcePosition => Body.Position;
    public ushort ItemFlags { get => Variables.ItemFlags; set => Variables.ItemFlags = value; }
    public int AnimationId => Model.ClipId;
    public int AnimationFrame => Model.Playback.Frame;
    public bool AnimationFinished => Model.Playback.Finished != 0;
    public int ElapsedTicks => FrameTiming.ElapsedTicks;
    public int AttackClock => configuration.AttackClock();
    public int TotalTime => configuration.TotalTime();
    public FixedVector3 PlayerPosition => registry.PlayerPosition ?? default;
    public bool HasMessages => Messages.Head is not null;
    public bool HasLinkedClimbNode => (State.Field2F0 & 0x20) != 0;
    public object AttackIdentity => this;
    public uint RouteFlags { get => State.Field2F0; set { State.Field2F0 = value; Route.Flags = value; } }
    public int ShadowGroundY { get => State.ShadowGroundY; set => State.ShadowGroundY = value; }
    public ushort MinorRadius => State.MinorRadius;
    public ushort BodyFlags => unchecked((ushort)State.BodyFlags);
    public uint BehaviorFlags => State.BehaviorFlags;
    public short Health => State.Health;

    public static GodotLizManActor Create(TriggerNode node, GodotActorRegistry registry, GodotLizManConfiguration configuration)
    {
        ArgumentNullException.ThrowIfNull(registry); ArgumentNullException.ThrowIfNull(configuration);
        TriggerActorDefinition definition = TriggerActorDefinition.Read(node);
        if (definition.ActorType != LizManState.Type) throw new NotSupportedException("LizMan factory requires source317.");
        int ordinal = registry.BaddyConstruction.RequireCurrentOrdinal();
        var actor = new GodotLizManActor { Name = $"LizMan{node.Id}", registry = registry, configuration = configuration, Definition = definition };
        try
        {
            actor.State = new(node.Id, registry.Environment.LevelId, configuration.AttackClock(), ordinal);
            if (definition.ClearsBodyFlag2) actor.State.BodyFlags &= ~2u;
            actor.Actor = new(new ActorBodyMotion
            {
                Position = new FixedVector3(definition.Position.X, definition.Position.Y, definition.Position.Z) << 12,
                Angles = new(definition.Orientation.X, definition.Orientation.Y, definition.Orientation.Z),
                LinearDamping = new(1, 1, 1), AngularDamping = new(1, 1, 1)
            });
            actor.ScriptState = new() { ActorType = LizManState.Type, NodeId = node.Id };
            actor.Variables = new(actor.ScriptState, registry)
            {
                Position = actor.Body.Position, GroundOffset = actor.State.SurfaceClearance,
                CollisionRadius = actor.State.MinorRadius, ItemFlags = 2, AnimationSpeed = 0x10000
            };
            actor.Lifecycle = new(!definition.ClearsBodyFlag2, false);
            actor.Model = configuration.ModelFactory(actor.State);
            actor.Model.AdvanceAutomatically = false; actor.AddChild(actor.Model);
            actor.Lighting = new(actor.Model, configuration.Light(), configuration.LightingState);
            actor.World = new(actor, registry.Triggers);
            actor.Height = new(actor.Actor, actor) { Clearance = actor.State.SurfaceClearance, QueryInterval = actor.State.Field212 };
            actor.Path = new(actor.Actor, actor.World) { Radius = actor.State.MinorRadius, Clearance = actor.State.SurfaceClearance };
            actor.Route = new(registry.Triggers, node.Id, actor.ParseWaypoint);
            actor.Runtime = new(new ActorScriptCursor(definition.BehaviorData,
                checked(node.SourceOffset + definition.ObjectDataOffset + 18)), actor);
            actor.brain = new(actor.State, actor.StateFlags, actor.AttackOwnership, actor);
            actor.AddChild(new GodotNativeDestructionObserver { Name = "LizManDestructor", Destroyed = actor.DestroySourceOwnedState });
            registry.ActorRemoved += actor.OnSourceRemoved;
            registry.ActorDistanceMeasured += actor.OnDistanceMeasured;
            LizManBrain.Construct(actor.State, actor, configuration.TotalTime(), () => { });
            actor.ItemFlags |= 0x480;
            actor.BuildSourceTransform();
            return actor;
        }
        catch { actor.Free(); throw; }
    }

    internal override void Begin()
    {
        Runtime.Start(registry.Environment);
        begun = true;
        BuildSourceTransform();
    }

    internal override void Advance()
    {
        SourceUpdates++;
        State.BodyFlags = FrameTiming.Prepare(configuration.Clock(), unchecked((ushort)State.BodyFlags), ItemFlags,
            new(Model.Playback.Frame, Model.Playback.ClipId, Model.Playback.Direction));
        if ((ItemFlags & 2) != 0) FrameTiming.RecordAnimationElapsed(Model.AdvanceSourceTicks(FrameTiming.ElapsedTicks));
        AdvanceSpits();
        brain.Advance();
        Variables.Position = Body.Position;
        Variables.CollisionRadius = State.MinorRadius;
        Variables.GroundOffset = State.SurfaceClearance;
        Variables.Health = State.Health;
        ScriptState.BehaviorFlags = State.BehaviorFlags;
        Model.Visible = (ItemFlags & 0x8001) == 0;
    }

    public override void _Process(double delta)
    {
        if (!begun || destroyed || registry.Player is null) return;
        ItemFlags = configuration.IsSourceCulled(this) ? (ushort)(ItemFlags | 0x8000) : (ushort)(ItemFlags & 0x7FFF);
        Model.Visible = (ItemFlags & 0x8001) == 0;
    }

    public void SynchronizeSourceLighting() => Lighting.Synchronize(SourceTransformBasis, ItemFlags);
    public void BuildTransform() => BuildSourceTransform();
    private void BuildSourceTransform()
    {
        ActorAngles angles = Body.Angles;
        SourceTransformBasis = FixedJointTransform.FromJoint(new(angles.X, angles.Y, angles.Z, 0, 0, 0));
        Transform3D transform = PsxCoordinates.CharacterTransform(SourceTransformBasis);
        transform.Origin = PsxCoordinates.FixedWorldPosition((Body.Position >> 12) << 12);
        Transform = transform;
    }

    public bool TryAdvanceWaypoint()
    {
        if (!Route.Advance()) return false;
        State.Field1F4 = Route.CurrentNode;
        RouteFlags = Route.Flags;
        return true;
    }
    public int GroundHeight(FixedVector3 position, int above, int below, int flags)
    {
        if (flags != 0) throw new NotSupportedException("LizMan source ground queries use flags0.");
        return World.GroundHeight(position, above, below);
    }
    public int GetGroundHeight(FixedVector3 position, int above, int below, out ActorBodyMotion? support) =>
        World.GetGroundHeight(position, above, below, out support);
    public int SetHeight(bool initial, int above, int below) => Height.SetHeight(initial, above, below, ElapsedTicks);
    public void RunAnimation(int animation) => Model.RunClip(animation);
    public void CycleAnimation(int animation) => Model.CycleClip(animation, 1);
    public void Neutralize()
    {
        Actor.Neutralize(Procedures);
        State.CombatFlags &= 0xB7FFFFFB;
    }
    public void ProcessMessages() => LizManMessages.Process(State, Messages, this);
    public void UpdateFootstepBits() { }
    public void PlaySounds() { }
    private readonly ActorBodyMotion playerBody = new();
    public ActorBodyMotion? RecoverPlayerBody()
    {
        if (registry.Player is not { } player || !GodotObject.IsInstanceValid(player)) return null;
        playerBody.Position = player.Controller.Position;
        return playerBody;
    }
    public void SetAnimationFrame(int frame) => Model.SetSourceAnimationFrame(frame);
    public int ScanNearbyNodesForJumpTarget()
    {
        var candidates = new List<LizManJumpCandidate>();
        foreach (TriggerNode node in registry.Triggers.Nodes)
        {
            if (node.Id == 0 || node.TypeCode != 1000) continue;
            TriggerPlacement placement = TriggerPlacement.Read(node);
            int scriptOffset = placement.AfterPositionOffset + 6;
            if (scriptOffset + 2 > node.Data.Length) continue;
            if (BinaryPrimitives.ReadUInt16LittleEndian(node.Data.Span[scriptOffset..]) != 0x470A) continue;
            candidates.Add(new(node.Id, new FixedVector3(placement.Position.X, placement.Position.Y, placement.Position.Z) << 12));
        }
        return LizManJumpScan.Select(Body.Position, PlayerPosition, candidates, IsJumpSlotOccupied);
    }
    /// <summary>Every type317 in BaddyList, this one included, blocks a node near its body or its jump landing (array+564).</summary>
    private bool IsJumpSlotOccupied(FixedVector3 position)
    {
        foreach (object identity in registry.SourceList(ActorUpdateGroup.Enemy).SourceOrder)
        {
            if (identity is not GodotLizManActor other || !registry.Owns(other)) continue;
            if (unchecked((uint)ThugPerception.ApproximateHorizontalDistance(position, other.Body.Position)) < 0x100) return true;
            if (other.State.JumpPositions is { } landing &&
                unchecked((uint)ThugPerception.ApproximateHorizontalDistance(position, landing[47])) < 0x100) return true;
        }
        return false;
    }
    public FixedVector3 TriggerPosition(int node) => World.WaypointPosition(node);
    public FixedVector3 WaypointPosition(int node) => World.WaypointPosition(node);
    public FixedVector3 PathPointPosition(int index) => Path.GetPoint(index);
    // CBody::KillShadow clears CBody flag 8; the source shadow bit itself is not modelled here.
    public void KillShadow() => State.BodyFlags &= ~8u;
    public bool DetermineFightState() => LizManPerception.DetermineFightState(State, AttackOwnership, this);
    private GodotPlayer RequirePlayer() =>
        registry.Player ?? throw new InvalidOperationException("CLizMan fight probes require MechList.");
    public short PlayerHealth => RequirePlayer().Combat.State.Health;
    public byte PlayerUnavailable => unchecked((byte)RequirePlayer().ActorState.InvisibilityFlag);
    public bool PlayerIsDead => (RequirePlayer().ActorState.BodyFlags & 0x40) != 0;
    public bool LineOfSight(FixedVector3 from, FixedVector3 to)
    {
        FixedVector3 hit = default;
        return World.LineOfSight(from, to, 0, ref hit);
    }
    public int PathCheck(FixedVector3 from, FixedVector3 to)
    {
        SyncPath();
        return Path.PathCheck(from, to, false, 55).Code;
    }
    public bool AddPointToPath(FixedVector3 point, int distanceLimit)
    {
        SyncPath();
        bool added = Path.AddPointToPath(point, distanceLimit);
        State.Field1F0 = Path.PathCount;
        State.CombatFlags = Actor.BehaviorFlags;
        return added;
    }
    private void SyncPath()
    {
        Actor.BehaviorFlags = State.CombatFlags;
        Path.PathCount = State.Field1F0;
        Path.CurrentWaypoint = State.Field1F4;
        Path.StoredBodyY = State.Field29C;
        Path.Radius = State.MinorRadius;
        Path.Clearance = State.SurfaceClearance;
    }
    /// <summary>CBaddy::Baddy_SendSignal (0x403230): Trig_SendSignal (0x4DFFE0) flags linked bodies, not a mission pulse.</summary>
    public void SendSignal() => configuration.SendSignal(this);
    public IEnumerable<LizManWarnCandidate> OtherLizMen()
    {
        foreach (object identity in registry.SourceList(ActorUpdateGroup.Enemy).SourceOrder)
            if (identity is GodotLizManActor other && !ReferenceEquals(other, this) && registry.Owns(other))
                yield return new(other, other.Body.Position, other.State.Field374);
    }
    public void SendMessage(object target, int code) =>
        (target as GodotLizManActor ?? throw new InvalidDataException("CLizMan warning target is not a source317 baddy."))
            .ReceiveMessage(code, this);
    public FixedVector3? RecoverSenderPosition(object? handle) =>
        handle is GodotLizManActor sender && registry.Owns(sender) && !sender.destroyed ? sender.Body.Position : null;
    public ActorPathCheckResult PathCheckWithHit(FixedVector3 from, FixedVector3 to)
    {
        SyncPath();
        return Path.PathCheck(from, to, true, 55, to);
    }
    public void EnsureMatrixFacing() => Body.MovementFlags |= 1;
    public void ClearClimbFacing()
    {
        Body.Angles = Body.Angles with { X = 0, Z = 0 };
        Body.MovementFlags &= ~1u;
    }
    public bool WaypointHasLinks(int node) => node > 0 && (uint)node < registry.Triggers.Nodes.Count &&
        MissionRuntime.ReadLinks(registry.Triggers.Nodes[node]).Count > 0;
    public void RunTimer(ref int ticks)
    {
        if (ticks <= ElapsedTicks) ticks = 0;
        else ticks -= ElapsedTicks;
    }
    public void PlayPositionalSound(int id) => PlaySoundAt(id, Body.Position);
    public void PlaySoundAt(int id, FixedVector3 position) =>
        registry.Sounds?.PlayAt(unchecked((uint)id), position, registry.SoundListener());
    public int PlayerDistance => unchecked((int)playerDistance);
    public int PlayerActionState => unchecked((int)RequirePlayer().Combat.State.ActionState);
    public FixedVector3 SampleHook(int part) => HookPosition(part);
    public void SpawnSpit(FixedVector3 position, short pitch, short yaw, int speed, int parameter)
    {
        _ = parameter;
        spits.Add(new(position, pitch, yaw, speed));
    }
    public void AttachPlayerLook(uint completionMask, int rate, int tolerance) =>
        Procedures.Attach(ActorLookAtProcedure.ForBody(Actor, RecoverPlayerBody, completionMask, rate, tolerance));
    public void AttachMove(FixedVector3 destination, int speed, int turn, int tolerance, uint completionMask) =>
        Procedures.AttachMove(new(Actor, destination, speed, turn, tolerance, completionMask));
    public void AttachAttackMonitor(int startFrame, uint hookMask, int frameCount, uint completionMask) =>
        Procedures.Attach(new ActorAttackMonitorProcedure(Actor, this, startFrame, hookMask, frameCount, completionMask));
    public bool TryGetCombatant(object identity, out LizManCombatant combatant)
    {
        if (identity is GodotLizManActor other && registry.Owns(other) && !other.destroyed)
        {
            combatant = new(other, other.State, other);
            return true;
        }
        combatant = default;
        return false;
    }
    public void PulseClaw(int part) { _ = part; }
    public bool TryBeginTailGrab(FixedVector3 contact, FixedVector3 direction)
    {
        _ = contact;
        _ = direction;
        if (registry.Player is not { } player || !GodotObject.IsInstanceValid(player)) return false;
        if ((player.Combat.State.ActionState & 1) == 0) return false;
        player.Combat.State.ActionState = 0x10000000;
        player.Combat.PlaySingleAnimation(150, 0, -1);
        return true;
    }
    public void MarkPlayerBite()
    {
        if (registry.Player is { } player && GodotObject.IsInstanceValid(player)) player.Combat.State.Field564 = 1;
    }
    public void HitPlayer(ActorHit hit) => RequirePlayer().Combat.Hit(hit);
    public int DomeCount => 0;
    public ushort AttackDamage => Variables.Damage;
    public FixedVector3 GetActorHookPosition(ActorHook hook) => HookPosition(hook.PartIndex);
    public bool CollideWithPlayer(FixedVector3 from, FixedVector3 to, int collisionScale, out ActorHook hitHook) =>
        RequirePlayer().Combat.CollideWithPlayer(from, to, collisionScale, out hitHook);
    public void CreateCombatImpactEffect(FixedVector3 position, int flags) { _ = position; _ = flags; }
    public void PlayPositionSound(ushort sound, FixedVector3 position, int volume)
    {
        _ = volume;
        PlaySoundAt(sound, position);
    }
    public void Victorious() { }
    private FixedVector3 HookPosition(int part)
    {
        if ((uint)part >= (uint)Model.SourcePartCount) return Body.Position;
        if (hookPose.Length != Model.SourcePartCount) hookPose = new FixedJointTransform[Model.SourcePartCount];
        for (int index = 0; index < hookPose.Length; index++) hookPose[index] = Model.GetSourcePartPose(index);
        return ActorHookPosition.Evaluate(Body.Position, Body.Position >> 12, SourceTransformBasis, hookPose,
            new(0, 0, 0, (ushort)part));
    }
    private void AdvanceSpits()
    {
        if (spits.Count == 0) return;
        bool playerPresent = registry.Player is not null && GodotObject.IsInstanceValid(registry.Player);
        for (int index = spits.Count - 1; index >= 0; index--)
        {
            if (spits[index].Advance(ElapsedTicks, PlayerPosition, playerPresent) && playerPresent)
                HitPlayer(new(4, 0, 0, 8, default));
            if (!spits[index].Alive) spits.RemoveAt(index);
        }
    }
    private void OnDistanceMeasured(GodotScriptActor actor, uint distance)
    {
        if (ReferenceEquals(actor, this)) playerDistance = distance;
    }
    public int Random(int bound) => configuration.Random(bound);
    public int PlayerAnimationId => registry.Player is { } player && GodotObject.IsInstanceValid(player) ? player.Model.ClipId : 0;
    public void SendSelfMessage(int code) => Messages.Enqueue(new ThugMessage(code, this));
    public void AttachStateSwitchMessage(int message) =>
        Procedures.Attach(new LizManStateSwitchMessageProcedure(State, message, SendSelfMessage));
    public IThugTrapWeb? RecoverTrapWeb(bool tug) => configuration.RecoverWeb(this, tug);
    public IThugInjuryBody? StruckPlayer()
    {
        if (registry.Player is not { } player || !GodotObject.IsInstanceValid(player)) return null;
        var host = new PlayerOnlyRecoilHost(player, World);
        return ActorRecoilCollision.StruckGameObject(this, State.Field2FC, Body.Position, true, false, host);
    }
    public void HitStruckBody(IThugInjuryBody body, ActorHit hit)
    {
        object identity = body is ActorCollisionBody snapshot ? snapshot.Identity : body;
        if (identity is GodotPlayer player && GodotObject.IsInstanceValid(player)) player.Combat.Hit(hit);
    }
    public bool HasJoints => Model.HasSourceJoints;
    public short GetJointRoll(int index) => Model.GetSourceJoint(index).RotationZ;
    public void SetJointRoll(int index, short roll) =>
        Model.SetSourceJoint(index, Model.GetSourceJoint(index) with { RotationZ = roll });
    public void ApplyWebWrapPose()
    {
        Model.InitializeSourceJoints(ActorPoseLinkPacket.Read(Convert.FromHexString(WebWrapPoseLinks),
            Math.Max(Model.SourcePartCount, 19)));
        if ((ItemFlags & 4) != 0) BuildTransform();
        Model.ApplySourceJointPose((ItemFlags & 4) != 0);
    }
    public FixedVector3 GetThrowPoint(int index) =>
        (throwPoints ?? throw new InvalidOperationException("CLizMan mpThrowPoints is null."))[index];
    public int PathCheckWithHit(FixedVector3 from, FixedVector3 to, int clearance, out FixedVector3 hit)
    {
        SyncPath();
        ActorPathCheckResult result = Path.PathCheck(from, to, true, clearance, to);
        hit = result.HitPoint;
        return result.Code;
    }
    public void LookAtPoint(FixedVector3 point, uint completionMask, int rate, int tolerance) =>
        Procedures.Attach(ActorLookAtProcedure.ForPoint(Actor, point, completionMask, rate, tolerance));
    public void ReplaceThrowPoints(IReadOnlyList<FixedVector3> points) => throwPoints = points;
    /// <summary>CLizMan::TugImpulse (0x44B4F0) from the player's web snap.</summary>
    public bool TugImpulse(FixedVector3 direction, IReadOnlyList<FixedVector3>? path) =>
        LizManWebTug.TugImpulse(State, Actor, direction, path, this);
    public void NotifyKill(int actorType) => configuration.NotifyKill(actorType);
    public bool RunDeathStage(int stage)
    {
        bool finished = BaddyDeath.Die(Death, stage);
        if ((State.BodyFlags & 0x40) != 0) Lifecycle.Kill();
        return finished;
    }
    public bool Hit(ActorHit hit) => brain.Hit(hit);
    public void MarkSourceBodyDead() => State.BodyFlags |= 0x40;
    private GodotBaddyDeathHost? death;
    private GodotBaddyDeathHost Death => death ??= new(registry, this)
    {
        GetBodyFlags = () => State.BodyFlags, SetBodyFlags = value => State.BodyFlags = value,
        GetItemFlags = () => ItemFlags, SetItemFlags = value => ItemFlags = value,
        BehaviorFlags2A8 = () => State.CombatFlags,
        GetTint = () => State.TintColor, SetTint = value => State.TintColor = value,
        GetTransparency = () => State.Transparency, SetTransparency = value => State.Transparency = value,
        GetFadeCounter = () => State.Field1F8, SetFadeCounter = value => State.Field1F8 = value,
        OnKillShadow = KillShadow
    };
    public void ReceiveMessage(int code, object? sender, FixedVector3 vector = default) =>
        Messages.Enqueue(new ThugMessage(code, sender) { Vector0 = vector });

    private void SyncScriptStorage()
    {
        Variables.Position = Body.Position; Variables.Health = State.Health;
        Variables.CollisionRadius = State.MinorRadius; Variables.GroundOffset = State.SurfaceClearance;
        ScriptState.BehaviorFlags = State.BehaviorFlags;
    }
    public short ReadVariable(ushort variable, ActorScriptCursor operands) { SyncScriptStorage(); return Variables.Read(variable, operands); }
    public void WriteVariable(ushort variable, ActorScriptCursor operands)
    {
        SyncScriptStorage(); Variables.Write(variable, operands);
        Body.Position = Variables.Position; State.Health = Variables.Health;
        State.MinorRadius = Variables.CollisionRadius; Model.PlaybackSpeed = Variables.AnimationSpeed;
    }
    public bool ExecuteCommand(ushort opcode, ActorScriptCursor operands, ActorScriptEnvironment environment)
    {
        if (GodotLinkedBaddyCommands.TryExecute(registry, Definition.NodeId, opcode, operands)) return true;
        if (GodotActorLinkEventCommands.TryExecute(registry, opcode, operands, ReadVariable)) return true;
        if (GodotActorDirectEventCommands.TryExecute(registry, opcode, operands, ReadVariable)) return true;
        if (GodotEnvironmentChunkCommands.TryExecute(registry, opcode, operands)) return true;
        if (GodotActorScreenFlashCommands.TryExecute(registry, opcode, operands)) return true;
        if (GodotActorSparkCommands.TryExecute(registry, opcode, operands, SourcePosition, Body.Angles)) return true;
        if (GodotActorCameraShakeCommands.TryExecute(registry, opcode, operands, ReadVariable, SourcePosition)) return true;
        if (GodotActorVisualEffectCommands.TryExecute(registry, opcode, operands, SourcePosition)) return true;
        if (GodotActorSpeechCommands.TryExecute(registry, opcode, operands, ScriptState, environment, SourcePosition)) return true;
        if (opcode == 0x42B9 && GodotActorPlayerScriptCommands.TryExecute(registry, opcode, operands)) return true;
        if (Route.TryExecuteCommand(opcode, operands)) return true;
        if (opcode == 0x470F) { State.CombatFlags |= 0x02000000; return true; }
        if (opcode == 0x4227)
        {
            ushort interval = operands.ReadWord();
            Route.Flags |= 4;
            Height.QueryInterval = unchecked((byte)interval);
            Height.QueryElapsed = 0;
            return true;
        }
        throw new NotSupportedException($"LizMan{Definition.NodeId}: original script command0x{opcode:X4} is not connected.");
    }
    public ActorScriptCursor ScriptAtNode(ushort node) => registry.ScriptAtNode(node);
    public bool PlayerCeilingCheck(short x, short z) => registry.PlayerCeilingCheck(x, z);
    public void FlashCompass() => registry.FlashCompass();
    /// <summary>The script fast-forward has already claimed byte 0x211.</summary>
    void IActorScriptHost.SendDeathPulse() => PulseLinks();
    /// <summary>CBaddy::SendDeathPulse (0x4048B0).</summary>
    public void SendDeathPulse() => BaddyDeath.SendDeathPulse(ScriptState, PulseLinks);
    private void PulseLinks() { foreach (ushort link in Definition.Links) registry.ReceivePulse(link); }
    public void Retire() { SendDeathPulse(); State.BodyFlags |= 0x40; ItemFlags |= 1; Lifecycle.Kill(); }
    private void ParseWaypoint(ActorScriptCursor script)
    {
        SyncScriptStorage();
        Runtime = new(script, this);
        Runtime.Start(registry.Environment);
    }

    private void OnSourceRemoved(GodotScriptActor actor) { if (ReferenceEquals(actor, this)) DestroySourceOwnedState(); }
    private void DestroySourceOwnedState()
    {
        if (destroyed) return;
        destroyed = true; registry.ActorRemoved -= OnSourceRemoved; registry.ActorDistanceMeasured -= OnDistanceMeasured;
        LizManAttackFlags.Clear(State, this, AttackOwnership);
        Messages.Cleanup(all: true);
    }

    private sealed class PlayerOnlyRecoilHost(GodotPlayer player, GodotActorWorldQuery world) : IActorRecoilCollisionHost
    {
        public IReadOnlyList<ActorCollisionBody> SourcePlayerBodies =>
        [
            new(player, 50, player.Controller.Position, player.ActorState.MinorRadius,
                player.ActorState.BodyFlags, player.Combat.State.Health)
        ];
        public IReadOnlyList<ActorCollisionBody> SourceBaddyBodies => [];
        public bool IgnoreSphereRadius => false;
        public bool LineOfSightCheck { get => world.LineOfSightCheck; set => world.LineOfSightCheck = value; }
        public ActorCollisionBody? TraceEnvironmental(FixedVector3 start, FixedVector3 end) => null;
        public void ApplyElasticHit(ActorCollisionBody target, ActorElasticHit hit) { }
    }
}
