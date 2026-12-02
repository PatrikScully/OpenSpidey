using System.Buffers.Binary;
using Godot;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Mysterio;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Cameras;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Missions;
using OpenSpidey.Core.Player;
using OpenSpidey.Core.Rendering;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.Player;
using OpenSpidey.Game.World;

namespace OpenSpidey.Game.Actors;

/// <summary>Source311 CMysterio: constructor 0x45C910, AI 0x45EF10 with its attacks, soft spots and eye lasers.</summary>
public partial class GodotMysterioActor : GodotScriptActor, IMysterioHost, IMysterioLaserHost, IActorScriptHost, IGodotSourceBaddyBody
{
    private GodotActorRegistry registry = null!;
    private GodotMysterioConfiguration configuration = null!;
    private MysterioBrain brain = null!;
    private readonly ActorBodyMotion playerBody = new();
    private readonly List<GodotMysterioSoftSpotActor> softSpots = [];
    private FixedJointTransform[] hookPose = [];
    private bool begun, destroyed, deathPulseSent;
    public MysterioState State { get; private set; } = null!;
    public ActorProcedureState Actor { get; private set; } = null!;
    public ActorProcedureList Procedures { get; } = new();
    public ActorBodyMotion Body => Actor.Body;
    public ImportedAnimatedModel Model { get; private set; } = null!;
    public GodotSourceVertexLighting Lighting { get; private set; } = null!;
    public GodotActorWorldQuery World { get; private set; } = null!;
    public ThugMessageQueue Messages { get; } = new();
    public ActorFrameTiming FrameTiming { get; } = new();
    public FixedJointTransform SourceTransformBasis { get; private set; }
    public override ActorUpdateGroup UpdateGroup => ActorUpdateGroup.Enemy;
    public override FixedVector3 SourcePosition => Body.Position;
    public ushort ItemFlags { get => Variables.ItemFlags; set => Variables.ItemFlags = value; }
    public ushort MinorRadius => State.MinorRadius;
    public ushort BodyFlags => unchecked((ushort)State.BodyFlags);
    public uint BehaviorFlags => State.BehaviorFlags;
    public short Health => State.Health;
    public int ElapsedTicks => FrameTiming.ElapsedTicks;
    public int AttackClock => configuration.AttackClock();
    public int Difficulty => registry.Difficulty;
    public int AnimationId => Model.ClipId;
    public int AnimationFrame => Model.Playback.Frame;
    public bool AnimationFinished => Model.Playback.Finished != 0;
    public ushort InputFlags { get => ScriptState.PendingSignals; set => ScriptState.PendingSignals = value; }
    public uint CompletionFlags { get => Actor.CompletionFlags; set => Actor.CompletionFlags = value; }
    public bool HasProcedures => Procedures.Count != 0;
    public IReadOnlyList<GodotMysterioSoftSpotActor> SoftSpots => softSpots;

    public static GodotMysterioActor Create(TriggerNode node, GodotActorRegistry registry, GodotMysterioConfiguration configuration)
    {
        ArgumentNullException.ThrowIfNull(registry);
        ArgumentNullException.ThrowIfNull(configuration);
        TriggerActorDefinition definition = TriggerActorDefinition.Read(node);
        if (definition.ActorType != MysterioState.Type)
            throw new NotSupportedException("Mysterio factory requires source311.");
        int ordinal = registry.BaddyConstruction.RequireCurrentOrdinal();
        var actor = new GodotMysterioActor { Name = $"Mysterio{node.Id}", registry = registry, configuration = configuration, Definition = definition };
        try
        {
            actor.State = new(node.Id, registry.Environment.LevelId, ordinal);
            if (definition.ClearsBodyFlag2) actor.State.BodyFlags &= ~2u;
            actor.Actor = new(new ActorBodyMotion
            {
                Position = new FixedVector3(definition.Position.X, definition.Position.Y, definition.Position.Z) << 12,
                Angles = new(definition.Orientation.X, definition.Orientation.Y, definition.Orientation.Z),
                LinearDamping = new(1, 1, 1), AngularDamping = new(1, 1, 1)
            });
            actor.Actor.BehaviorFlags = actor.State.BehaviorFlags;
            actor.ScriptState = new() { ActorType = MysterioState.Type, NodeId = node.Id };
            actor.Variables = new(actor.ScriptState, registry)
            {
                Position = actor.Body.Position, GroundOffset = 100, CollisionRadius = actor.State.MinorRadius,
                ItemFlags = 2, AnimationSpeed = 0x10000, Health = actor.State.Health
            };
            actor.Lifecycle = new(!definition.ClearsBodyFlag2, false);
            actor.Model = configuration.ModelFactory();
            actor.Model.AdvanceAutomatically = false;
            actor.AddChild(actor.Model);
            actor.Lighting = new(actor.Model, configuration.Light(), configuration.LightingState);
            actor.World = new(actor, registry.Triggers);
            actor.Runtime = new(new ActorScriptCursor(definition.BehaviorData,
                checked(node.SourceOffset + definition.ObjectDataOffset + 18)), actor);
            actor.brain = new(actor.State, actor);
            actor.AddChild(new GodotNativeDestructionObserver { Name = "MysterioDestructor", Destroyed = actor.DestroySourceOwnedState });
            registry.ActorRemoved += actor.OnSourceRemoved;
            // CMysterioHeadGlow (0x45AAA0) and the type413 CMystFoot items are not ported; see FootPresent and HeadGlow*.
            configuration.CreateHealthBar(actor.State);
            MysterioBrain.Construct(actor.State, actor, actor.ReadLinks(), value => configuration.SecondPhase = value);
            actor.Actor.BehaviorFlags = actor.State.BehaviorFlags;
            actor.BuildSourceTransform();
            return actor;
        }
        catch
        {
            foreach (GodotMysterioSoftSpotActor spot in actor.softSpots) if (GodotObject.IsInstanceValid(spot)) spot.Free();
            actor.Free();
            throw;
        }
    }

    /// <summary>Trig_GetLinkInfoList (0x4DFE70): each link and its type1002 waypoint word.</summary>
    private IReadOnlyList<MysterioBrain.Link> ReadLinks() => Definition.Links.Select(link =>
    {
        if (link >= registry.Triggers.Nodes.Count) throw new InvalidDataException("CMysterio link references a missing source node.");
        TriggerNode target = registry.Triggers.Nodes[link];
        int type = target.TypeCode == 1002 ? BinaryPrimitives.ReadInt16LittleEndian(target.Data.Span[2..]) : 0;
        return new MysterioBrain.Link(link, type);
    }).ToArray();

    internal override void Begin()
    {
        begun = true;
        BuildSourceTransform();
        foreach (GodotMysterioSoftSpotActor spot in softSpots.ToArray()) AdoptSoftSpot(spot);
    }

    internal override void Advance()
    {
        SourceUpdates++;
        State.BodyFlags = FrameTiming.Prepare(configuration.Clock(), unchecked((ushort)State.BodyFlags), ItemFlags,
            new(Model.Playback.Frame, Model.Playback.ClipId, Model.Playback.Direction));
        if ((ItemFlags & 2) != 0) FrameTiming.RecordAnimationElapsed(Model.AdvanceSourceTicks(FrameTiming.ElapsedTicks));
        brain.Advance();
        MoveLasers();
        State.BehaviorFlags = Actor.BehaviorFlags;
        Variables.Position = Body.Position;
        Variables.Health = State.Health;
        Model.Visible = (ItemFlags & 0x8001) == 0;
    }

    /// <summary>CMysterioLaser::Move (0x45BAC0) after every baddy AI: a laser not repositioned this frame dies.</summary>
    private void MoveLasers()
    {
        for (int side = 0; side < configuration.Lasers.Length; side++)
        {
            if (configuration.Lasers[side] is not { } laser) continue;
            if (!laser.Active) configuration.Lasers[side] = null;
            laser.Active = false;
        }
    }

    public override void _Process(double delta)
    {
        if (!begun || destroyed || registry.Player is null) return;
        ItemFlags = configuration.IsSourceCulled(this) ? (ushort)(ItemFlags | 0x8000) : (ushort)(ItemFlags & 0x7FFF);
        Model.Visible = (ItemFlags & 0x8001) == 0;
    }

    public void BuildTransform() => BuildSourceTransform();
    private void BuildSourceTransform()
    {
        ActorAngles angles = Body.Angles;
        FixedJointTransform rotation = FixedJointTransform.FromJoint(new(angles.X, angles.Y, angles.Z, 0, 0, 0));
        bool scaled = (ItemFlags & 0x200) != 0;
        // M3d_BuildTransform folds CBody 0x28..0x2C into the 0x164 matrix (0x46D480), which hooks and part angles read.
        SourceTransformBasis = scaled ? ScaleColumns(rotation, State.ScaleX, State.ScaleY, State.ScaleZ) : rotation;
        Transform3D transform = PsxCoordinates.CharacterTransform(rotation);
        if (scaled) transform.Basis = transform.Basis.Scaled(new Vector3(State.ScaleX, State.ScaleY, State.ScaleZ) / 4096f);
        transform.Origin = PsxCoordinates.FixedWorldPosition((Body.Position >> 12) << 12);
        Transform = transform;
    }

    /// <summary>The 0x46CD90 product of the rotation with diag(scale): each column scaled and narrowed to 16 bits.</summary>
    private static FixedJointTransform ScaleColumns(FixedJointTransform m, short x, short y, short z)
    {
        static short Scale(short value, short scale) => unchecked((short)((value * scale) >> 12));
        return m with
        {
            M00 = Scale(m.M00, x), M01 = Scale(m.M01, y), M02 = Scale(m.M02, z),
            M10 = Scale(m.M10, x), M11 = Scale(m.M11, y), M12 = Scale(m.M12, z),
            M20 = Scale(m.M20, x), M21 = Scale(m.M21, y), M22 = Scale(m.M22, z)
        };
    }

    // IMysterioHost
    public FixedVector3 PlayerPosition
    {
        get => registry.PlayerPosition ?? throw new InvalidOperationException("CMysterio::AI needs the live player (MechList).");
        set
        {
            GodotPlayer player = RequirePlayer();
            player.Combat.State.Position = value;
            player.Controller.ApplyCombatState();
            player.RefreshCombatTransform();
        }
    }
    public short PlayerHealth => RequirePlayer().Combat.State.Health;
    public ushort PlayerMinorRadius => RequirePlayer().ActorState.MinorRadius;
    public int PlayerActionState
    {
        get => unchecked((int)RequirePlayer().Combat.State.ActionState);
        set
        {
            GodotPlayer player = RequirePlayer();
            player.Combat.State.ActionState = unchecked((uint)value);
            player.Controller.ApplyCombatState();
        }
    }
    public bool PlayerCanTalk() => registry.Player is { } player && (player.Combat.State.ActionState & 0x800080) == 0;
    public void HitPlayer(ActorHit hit) => RequirePlayer().Combat.Hit(hit);
    public bool PlayerSphereHit(FixedVector3 start, FixedVector3 end, int radiusScale) =>
        ActorLaserCollision.CheckBodies(start, end, [PlayerBody()], radiusScale: radiusScale, ignoreRadius: IgnoreSphereRadius) is not null;
    public int Random(int bound) => configuration.Random(bound);
    public void RunAnimation(int animation, int frame) => Model.RunClip(animation, frame);
    public void CycleAnimation(int animation) => Model.CycleClip(animation);
    public void Neutralize() => Actor.Neutralize(Procedures);
    public void ExecuteProcedures() => Procedures.Execute(ElapsedTicks);
    /// <summary>CBaddy::DoPhysics(0) (0x404C50): local velocity only from CBaddy 0x2A8 bit 1.</summary>
    public void DoPhysics()
    {
        Body.UseLocalVelocity = (Actor.BehaviorFlags & 1) != 0;
        Body.Integrate(ElapsedTicks);
    }
    public void AttachPlayerLookAt(uint completionMask, int rate, int tolerance) =>
        Procedures.Attach(ActorLookAtProcedure.ForBody(Actor, RecoverPlayerBody, completionMask, rate, tolerance));
    public void AttachLookAtYaw(int yaw, uint completionMask, int rate, int tolerance) =>
        Procedures.Attach(ActorLookAtProcedure.ForYaw(Actor, yaw, completionMask, rate, tolerance));
    public void AttachStateSwitchMessage(int message) =>
        Procedures.Attach(new MysterioStateSwitchMessageProcedure(State, message, code => Messages.Enqueue(new ThugMessage(code, this))));
    public FixedVector3 HookPosition(ActorHook hook)
    {
        if (hookPose.Length != Model.SourcePartCount) hookPose = new FixedJointTransform[Model.SourcePartCount];
        for (int part = 0; part < hookPose.Length; part++) hookPose[part] = Model.GetSourcePartPose(part);
        return ActorHookPosition.Evaluate(Body.Position, Body.Position >> 12, SourceTransformBasis, hookPose, hook);
    }
    public ActorAngles PartAngles(int part) =>
        PlayerAdditionalBodyRules.PartAngles(SourceTransformBasis, Model.ReadSourceEffectPartPose(part, (ItemFlags & 4) != 0));
    public int GroundHeight(FixedVector3 position, int above, int below) => World.GroundHeight(position, above, below);
    public void SendPulse(int node)
    {
        if ((uint)node >= registry.Triggers.Nodes.Count) throw new InvalidDataException("CMysterio pulse references a missing source node.");
        foreach (ushort link in MissionRuntime.ReadLinks(registry.Triggers.Nodes[node])) registry.ReceivePulse(link);
    }
    public bool PlayXA(int bank, int track, int priority) => configuration.TryPlaySpeech(bank, track, priority);
    public void AttachPlayerXA(int bank, int track) => RequirePlayer().Combat.SpeechAttachment.Attach(configuration.SourceClock(), bank, track);
    public void SetXAVolume(int volume) => configuration.SetSpeechVolume(volume);
    public int PlaySoundAt(int sound, FixedVector3 position) => unchecked((int)configuration.PlaySoundAt(unchecked((uint)sound), position));
    public int PlaySound(int sound) => unchecked((int)configuration.PlaySound(unchecked((uint)sound), 0x3FFF));
    public void StopSound(int handle) => configuration.StopSound(unchecked((uint)handle));
    public void ShakeCamera(FixedVector3 position) => configuration.PlayerBinding().Camera.Shake(position, 0);
    public bool VibrationEnabled => RequirePlayer().Combat.VibrationEnabled;
    public int ActuatorTime(int controller, int actuator) =>
        configuration.PlayerBinding().Combat.ControllerFeedback.RemainingTicks(controller, actuator);
    public void ActuatorOn(int controller, int duration, int actuator, int strength) =>
        configuration.PlayerBinding().Combat.ControllerFeedback.Activate(controller, unchecked((ushort)duration), actuator, strength);
    public void BeginBossCamera() => configuration.BeginBossCamera(new CameraFocusTarget(this, () => SourcePosition));
    public MysterioSoftSpotState CreateSoftSpot(short health, ushort node, int index)
    {
        GodotMysterioSoftSpotActor spot = GodotMysterioSoftSpotActor.Create(this, health, node, index, registry, configuration);
        softSpots.Add(spot);
        if (begun) AdoptSoftSpot(spot);
        return spot.State;
    }
    private void AdoptSoftSpot(GodotMysterioSoftSpotActor spot)
    {
        if (spot.GetParent() is not null || !GodotObject.IsInstanceValid(spot)) return;
        registry.Adopt(spot);
    }
    internal void ForgetSoftSpot(GodotMysterioSoftSpotActor spot) => softSpots.Remove(spot);
    /// <summary>The type413 CMystFoot items (0x45C910 inline constructor) are not ported, so Mem_RecoverPointer finds none.</summary>
    public bool FootPresent(int foot) => false;
    public void PlaceFoot(int foot, FixedVector3 position, ActorAngles angles) =>
        throw new NotSupportedException("CMystFoot type413 collision items are not ported.");
    // CMysterioHeadGlow and its circles/goldfish/CAngrySpark render nothing yet; the AI still performs its own Rnd draws.
    public void BeginHeadGlowAnger() { }
    public void HeadGlowAngry(ReadOnlySpan<int> firstTable, ReadOnlySpan<int> secondTable) { }
    public void PlaceHeadGlow(FixedVector3 position) { }
    public void DeleteHeadGlow() { }
    // Mysterio_Stomp (0x45BAE0) sparks, flash and ring are not rendered.
    public void StompEffect(FixedVector3 position) { }
    public bool FireLaser(int laser, FixedVector3 origin, ActorAngles direction)
    {
        if (configuration.Lasers[laser] is not { } beam)
        {
            beam = new MysterioLaser(laser);
            beam.Construct(this);
            configuration.Lasers[laser] = beam;
        }
        return beam.SetPos(this, origin, direction);
    }
    public void SetSecondPhaseGlobal(int value) => configuration.SecondPhase = value;
    public void PlayerPlaySingleAnimation(int animation) =>
        RequirePlayer().Combat.PlaySingleAnimation(unchecked((ushort)animation), 0, -1);
    public void PlayerPriorToDistanceAttack()
    {
        GodotPlayer player = RequirePlayer();
        GodotPlayerDistanceAttackPreparation prep = configuration.PlayerBinding().Web.DistanceAttackPreparation
            ?? throw new InvalidOperationException("CMysterio grab requires PriorToVenomDistanceAttack (DistanceAttackPreparation).");
        // CPlayer 0xC6C is mForwardDirection, the vector PriorToVenomDistanceAttack orients to.
        FixedVector3 forward = player.Combat.State.ForwardDirection;
        prep.Prepare(forward == default ? player.Controller.Orientation.Forward : forward);
    }
    public int PlayerFlags
    {
        get => RequirePlayer().ActorState.ItemFlags;
        set => RequirePlayer().ActorState.ItemFlags = unchecked((ushort)value);
    }
    public void ReplacePlayerAi(bool thrownByMysterio)
    {
        GodotPlayerCombat combat = RequirePlayer().Combat;
        if (thrownByMysterio) combat.InstallPlayerAi(ThrownByMysterioFrame, savePrevious: true);
        else combat.RestorePlayerAi();
    }
    public void SetPlayerRotation(FixedVector3 column0, FixedVector3 column1, FixedVector3 column2) =>
        RequirePlayer().Controller.Orientation.SetColumns(column0, column1, column2);

    private void ThrownByMysterioFrame()
    {
        GodotPlayer player = RequirePlayer();
        PlayerBossHeldAi.ThrownByMysterio(new HeldAiHost(player));
    }

    private sealed class HeldAiHost(GodotPlayer player) : IPlayerBossHeldAiHost
    {
        public ushort ItemFlags
        {
            get => player.ActorState.ItemFlags;
            set => player.ActorState.ItemFlags = value;
        }
        public bool AnimationFinished => player.Controller.AnimationFinished;
        public void PlaySingleAnimation(ushort animation) => player.Combat.PlaySingleAnimation(animation, 0, -1);
        public void ApplyHeldPoseOrTransform()
        {
            if ((player.ActorState.ItemFlags & 4) != 0) player.Melee?.ApplyPlayerPose();
            else player.RefreshCombatTransform();
        }
        public void UpdateHeldGroundShadow() { }
    }

    // IMysterioLaserHost
    public MysterioLaserWorldHit? TraceWorld(FixedVector3 start, FixedVector3 end) =>
        World.Trace(start, end) is { } hit ? new(hit.Position, hit.Triangle.FixedNormal) : null;
    public FixedVector3? PlayerSphereHit(FixedVector3 start, FixedVector3 end) =>
        ActorLaserCollision.CheckBodies(start, end, [PlayerBody()], ignoreRadius: IgnoreSphereRadius) is { } contact ? contact.Position : null;
    // The 0x43B410 impact flash and CMysterioLaserSpark (0x45B0E0) are not rendered.
    public void ImpactFlash(FixedVector3 position, int size, bool steep, byte red, byte green, byte blue, byte kind) { }
    public void Spark(FixedVector3 position, FixedVector3 normal) { }

    private ActorLaserBody PlayerBody()
    {
        GodotPlayer player = RequirePlayer();
        return new ActorLaserBody(player, PlayerPosition, player.ActorState.MinorRadius, player.ActorState.BodyFlags);
    }
    private ActorBodyMotion? RecoverPlayerBody()
    {
        if (registry.PlayerPosition is not { } position) return null;
        playerBody.Position = position;
        return playerBody;
    }
    /// <summary>The 0x5FBEF0 flag Utils_CheckObjectCollision reads.</summary>
    private bool IgnoreSphereRadius => configuration.PlayerBinding().Combat.Session.IgnoreSphereRadius;
    private GodotPlayer RequirePlayer() => registry.Player ?? throw new InvalidOperationException("CMysterio needs the live player (MechList).");

    // CMysterio has no script runner of its own: the AI never parses its command block.
    public short ReadVariable(ushort variable, ActorScriptCursor operands) => Variables.Read(variable, operands);
    public void WriteVariable(ushort variable, ActorScriptCursor operands) => Variables.Write(variable, operands);
    public ActorScriptCursor ScriptAtNode(ushort nodeId) => registry.ScriptAtNode(nodeId);
    public bool PlayerCeilingCheck(short x, short z) => registry.PlayerCeilingCheck(x, z);
    public void FlashCompass() => registry.FlashCompass();
    public void SendDeathPulse() { foreach (ushort link in Definition.Links) registry.ReceivePulse(link); }
    public void Retire()
    {
        if (!deathPulseSent) { deathPulseSent = true; SendDeathPulse(); }
        MarkSourceBodyDead(); ItemFlags |= 1; Lifecycle.Kill();
    }
    public bool ExecuteCommand(ushort opcode, ActorScriptCursor operands, ActorScriptEnvironment environment) =>
        throw new NotSupportedException($"Mysterio{Definition.NodeId}: CMysterio never parses actor script command 0x{opcode:X4}.");
    /// <summary>CMysterio vtable slot3 is 0x4B0D60, the unconditional return0 leaf; damage arrives through CSoftSpot::Hit.</summary>
    public bool Hit(ActorHit hit) => false;
    public void MarkSourceBodyDead() => State.BodyFlags |= 0x40;
    public void ReceiveMessage(int code, object? sender, FixedVector3 vector = default) =>
        Messages.Enqueue(new ThugMessage(code, sender) { Vector0 = vector });
    private void OnSourceRemoved(GodotScriptActor actor) { if (ReferenceEquals(actor, this)) DestroySourceOwnedState(); }
    /// <summary>~CMysterio (0x45CCD0): boss global, health bar, laser loop SFX; soft spots keep running without an owner.</summary>
    private void DestroySourceOwnedState()
    {
        if (destroyed) return;
        destroyed = true;
        registry.ActorRemoved -= OnSourceRemoved;
        configuration.SetGlobalBoss(null);
        if (State.LaserSound != 0) configuration.StopSound(unchecked((uint)State.LaserSound));
        State.LaserSound = 0;
        foreach (GodotMysterioSoftSpotActor spot in softSpots) spot.State.Owner = null;
        Messages.Cleanup(all: true);
        Procedures.CleanUp(all: true);
    }
}
