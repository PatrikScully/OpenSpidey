using Godot;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.DocOck;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Missions;
using OpenSpidey.Core.Rendering;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.Player;
using OpenSpidey.Game.World;

namespace OpenSpidey.Game.Actors;

/// <summary>Source308 CDocOc: module factory, constructor, CDocOc::AI (0x435610) and Hit (0x4389A0).</summary>
public partial class GodotDocOckActor : GodotScriptActor, IActorScriptHost, IGodotSourceBaddyBody, IDocOckHost
{
    private GodotActorRegistry registry = null!;
    private GodotDocOckConfiguration configuration = null!;
    private DocOckBrain brain = null!;
    private FixedJointTransform[] hookPose = [];
    private GodotOckArmRibbons? armRibbons;
    private GodotOckClaws? claws;
    private bool begun;
    private bool deathPulseSent;
    private bool destroyed;
    public DocOckState State { get; private set; } = null!;
    public ActorBodyMotion Body { get; private set; } = null!;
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
    public uint BehaviorFlags => State.CombatFlags;
    public short Health => State.Health;

    public static GodotDocOckActor Create(TriggerNode node, GodotActorRegistry registry, GodotDocOckConfiguration configuration)
    {
        ArgumentNullException.ThrowIfNull(registry);
        ArgumentNullException.ThrowIfNull(configuration);
        TriggerActorDefinition definition = TriggerActorDefinition.Read(node);
        if (definition.ActorType != DocOckState.Type)
            throw new NotSupportedException("Doc Ock factory requires source308.");
        if (definition.Links.Count != 1)
            throw new InvalidDataException($"DocOck{node.Id}: constructor requires exactly one authored link.");
        int ordinal = registry.BaddyConstruction.RequireCurrentOrdinal();
        var actor = new GodotDocOckActor { Name = $"DocOck{node.Id}", registry = registry, configuration = configuration, Definition = definition };
        try
        {
            TriggerPosition link = TriggerPlacement.Read(registry.Triggers.Nodes[definition.Links[0]]).Position;
            actor.State = new(node.Id, registry.Environment.LevelId, ordinal)
            {
                LinkPosition = new FixedVector3(link.X, link.Y, link.Z) << 12
            };
            if (definition.ClearsBodyFlag2) actor.State.BodyFlags &= ~2u;
            actor.State.BodyFlags &= ~0x10u;
            actor.Body = new()
            {
                Position = new FixedVector3(definition.Position.X, definition.Position.Y, definition.Position.Z) << 12,
                Angles = new(definition.Orientation.X, definition.Orientation.Y, definition.Orientation.Z),
                LinearDamping = new(1, 1, 1), AngularDamping = new(1, 1, 1)
            };
            actor.ScriptState = new() { ActorType = DocOckState.Type, NodeId = node.Id };
            actor.Variables = new(actor.ScriptState, registry)
            {
                Position = actor.Body.Position, GroundOffset = 100, CollisionRadius = actor.State.MinorRadius,
                ItemFlags = 2, AnimationSpeed = 0x10000, Health = actor.State.Health
            };
            actor.Lifecycle = new(!definition.ClearsBodyFlag2, false);
            actor.Model = configuration.ModelFactory();
            actor.Model.AdvanceAutomatically = false;
            actor.AddChild(actor.Model);
            actor.armRibbons = GodotOckArmRibbons.Create("DocOckArmRibbons", configuration.ArmTexture(OckArmRibbons.DocOckTextureName));
            actor.AddChild(actor.armRibbons);
            actor.Lighting = new(actor.Model, configuration.Light(), configuration.LightingState);
            actor.World = new(actor, registry.Triggers);
            // CDocOc keeps SquirtAngles' return (field_4A8) as its own command script; it never runs CBaddy::ParseScript.
            actor.Runtime = new(new ActorScriptCursor(definition.BehaviorData,
                checked(node.SourceOffset + definition.ObjectDataOffset + 18)), actor);
            actor.brain = new(actor.State, actor, definition.BehaviorData);
            actor.AddChild(new GodotNativeDestructionObserver { Name = "DocOckDestructor", Destroyed = actor.DestroySourceOwnedState });
            registry.ActorRemoved += actor.OnSourceRemoved;
            actor.ItemFlags |= 0x480;
            if (configuration.WhatIf())
            {
                actor.ItemFlags |= 0x200;
                actor.Model.Scale = new Vector3(0.5f, 0.5f, 0.5f);
                actor.State.Field21E = 50;
            }
            configuration.CreateHealthBar(actor.State);
            actor.Model.RunClip(0);
            actor.BuildSourceTransform();
            return actor;
        }
        catch { actor.Free(); throw; }
    }

    internal override void Begin()
    {
        begun = true;
        BuildSourceTransform();
    }

    internal override void Advance()
    {
        SourceUpdates++;
        State.BodyFlags = FrameTiming.Prepare(configuration.Clock(), unchecked((ushort)State.BodyFlags), ItemFlags,
            new(Model.Playback.Frame, Model.Playback.ClipId, Model.Playback.Direction));
        if ((ItemFlags & 2) != 0) FrameTiming.RecordAnimationElapsed(Model.AdvanceSourceTicks(FrameTiming.ElapsedTicks));
        if (!State.IsDead)
        {
            brain.Advance();
            Model.PlaybackSpeed = Variables.AnimationSpeed = State.AnimationSpeed;
        }
        SyncScriptStorage();
        Model.Visible = (ItemFlags & 0x8001) == 0;
    }

    public override void _Process(double delta)
    {
        if (!begun || destroyed) return;
        if (State.ArmsBuilt)
        {
            armRibbons?.Sync(State.ArmPoints);
            SyncClaws();
        }
        if (registry.Player is null) return;
        ItemFlags = configuration.IsSourceCulled(this) ? (ushort)(ItemFlags | 0x8000) : (ushort)(ItemFlags & 0x7FFF);
        Model.Visible = (ItemFlags & 0x8001) == 0;
    }

    public void BuildTransform() => BuildSourceTransform();
    private void BuildSourceTransform()
    {
        ActorAngles angles = Body.Angles;
        SourceTransformBasis = FixedJointTransform.FromJoint(new(angles.X, angles.Y, angles.Z, 0, 0, 0));
        Transform3D transform = PsxCoordinates.CharacterTransform(SourceTransformBasis);
        transform.Origin = PsxCoordinates.FixedWorldPosition((Body.Position >> 12) << 12);
        Transform = transform;
    }

    // IDocOckHost: animation, timing and the authored node graph.
    public int AnimationId => Model.ClipId;
    public int AnimationFrame => Model.Playback.Frame;
    public bool AnimationFinished => Model.Playback.Finished != 0;
    public int ElapsedTicks => FrameTiming.ElapsedTicks;
    public ushort PendingSignals { get => ScriptState.PendingSignals; set => ScriptState.PendingSignals = value; }
    public bool FastForwardRequested => registry.Environment.FastForwardDeath;
    public int Difficulty => registry.Difficulty;
    public int Random(int bound) => registry.RandomSource(bound);
    public void RunAnimation(int animation) => Model.RunClip(animation);
    public FixedVector3 TriggerPosition(int node) => World.WaypointPosition(node);
    public IReadOnlyList<ushort> TriggerLinks(int node) => (uint)node < registry.Triggers.Nodes.Count
        ? MissionRuntime.ReadLinks(registry.Triggers.Nodes[node])
        : throw new InvalidDataException($"DocOck{Definition.NodeId}: link lookup references missing node {node}.");
    public int TriggerNodeCount => registry.Triggers.Nodes.Count;
    public ushort TriggerNodeType(int node) => registry.Triggers.Nodes[node].TypeCode;
    public int GroundHeight(FixedVector3 position, int above, int below) => World.GroundHeight(position, above, below);
    public void SendPulseToNode(int node) => registry.ReceivePulse(checked((ushort)node));

    // Sounds and Redbook XA.
    public void PlayPositionalSound(int sound) =>
        registry.Sounds?.PlayAt(unchecked((uint)sound), Body.Position, registry.SoundListener());
    public void PlaySpeech(int bank, int slot, int priority) => registry.VoicePlayback(bank, slot, priority);
    public void PlayPositionSpeech(int bank, int slot) => registry.PositionVoicePlayback(bank, slot, Body.Position, 0);
    public bool SpeechBusy => configuration.SpeechBusy();

    // MechList and CameraList.
    public bool PlayerPresent => registry.Player is not null;
    public FixedVector3 PlayerPosition => registry.PlayerPosition ?? throw new InvalidOperationException("CDocOc::AI reads MechList.");
    public short PlayerHealth => RequirePlayer().Combat.State.Health;
    public bool PlayerSynthesizingInput => RequirePlayer().Combat.State.SynthesizedInputActive;
    public int PlayerInputSuppression => RequirePlayer().Combat.State.FieldE18;
    public bool PlayerOnCeiling => RequirePlayer().Combat.State.Field8E9 != 0;
    public bool PlayerCrawling => RequirePlayer().Combat.State.IsCrawling;
    public void HitPlayer(ActorHit hit) => RequirePlayer().Combat.Hit(hit);
    public bool ArmSweepHitsPlayer(FixedVector3 start, FixedVector3 end, int radiusScale)
    {
        GodotPlayer player = RequirePlayer();
        return OckArms.SweepTouches(start, end, radiusScale,
            new ActorLaserBody(player, PlayerPosition, player.ActorState.MinorRadius, player.ActorState.BodyFlags));
    }
    public bool CameraPresent => configuration.Camera() is not null;
    public void SetCameraHorizontalDistance(ushort distance, ushort duration) =>
        RequireCamera().SetEncounterHorizontalDistance(distance, duration);
    public void SetCameraVerticalDistance(short distance, ushort duration) =>
        RequireCamera().SetEncounterCameraYOffset(distance, duration);
    public void BeginBossCamera()
    {
        PlayerFollowCamera camera = RequireCamera();
        camera.ScriptRig.SetMode(17);
        camera.Ai.Boss.SpinRate = 127;
        camera.Ai.Boss.StationaryRadius = 128;
        camera.Tripod.EaseX = 4;
        camera.Tripod.EaseY = 8;
        camera.Tripod.EaseZ = 4;
        RequireBossGlobal().Set(this, () => SourcePosition);
    }

    // ControlBaddyList switches and the trap web at field_104.
    public IReadOnlyList<object> ControlSwitches => configuration.ControlSwitches();
    public int SwitchState(object control) => (int)RequireSwitch(control).State.Mode;
    public void FlickSwitch(object control) => RequireSwitch(control).Flick();
    private IThugTrapWeb? TrapWeb() => configuration.PlayerBinding().Web.Contacts.RecoverContact(this, false);
    public bool TrapWebHandleSet => TrapWeb() is not null;
    public void BurstTrapWeb() => TrapWeb()?.Burst();
    // TrapWebEffect.Burst clears its contact binding, which is all that field_104 = 0 releases here.
    public void ReleaseTrapWebHandle() { }

    public bool HasMessages => Messages.Head is not null;
    public void CleanUpMessages() => Messages.Cleanup(all: true);
    public void ReceiveMessage(int code, object? sender, FixedVector3 vector = default) =>
        Messages.Enqueue(new ThugMessage(code, sender) { Vector0 = vector });

    /// <summary>M3dUtils_GetDynamicHookPosition with a zero offset on the posed part.</summary>
    public FixedVector3 DynamicHookPosition(int part)
    {
        if (hookPose.Length != Model.SourcePartCount) hookPose = new FixedJointTransform[Model.SourcePartCount];
        for (int index = 0; index < hookPose.Length; index++) hookPose[index] = Model.GetSourcePartPose(index);
        return ActorHookPosition.Evaluate(Body.Position, Body.Position >> 12, SourceTransformBasis, hookPose, OckArms.Hook(part));
    }

    /// <summary>CBaddy::Die(0) (0x404320).</summary>
    public void Die()
    {
        if (State.IsDead) return;
        if (!deathPulseSent && Definition.NodeId != ushort.MaxValue)
        {
            deathPulseSent = true;
            SendDeathPulse();
        }
        State.BodyFlags |= 0x40;
        ItemFlags |= 1;
        Lifecycle.Kill();
    }

    public bool Hit(ActorHit hit)
    {
        bool accepted = brain.Hit(hit) != 0;
        SyncScriptStorage();
        return accepted;
    }

    /// <summary>CDocOc_BuildArms creates the claw meshes once; each later call only reposes them. RenderClaws draws the chain.</summary>
    private void SyncClaws()
    {
        if (claws is null)
        {
            GodotOckClaws created = configuration.CreateClaws("DocOckClaws");
            AddChild(created);
            claws = created;
        }
        claws.Sync(State.Claws);
    }

    private void SyncScriptStorage()
    {
        Variables.Position = Body.Position;
        Variables.Health = State.Health;
        Variables.CollisionRadius = State.MinorRadius;
        Variables.GroundOffset = unchecked((short)State.Field21E);
    }
    public short ReadVariable(ushort variable, ActorScriptCursor operands) { SyncScriptStorage(); return Variables.Read(variable, operands); }
    public void WriteVariable(ushort variable, ActorScriptCursor operands)
    {
        SyncScriptStorage(); Variables.Write(variable, operands);
        Body.Position = Variables.Position; State.Health = Variables.Health; State.MinorRadius = Variables.CollisionRadius;
    }
    public ActorScriptCursor ScriptAtNode(ushort nodeId) => registry.ScriptAtNode(nodeId);
    public bool PlayerCeilingCheck(short x, short z) => registry.PlayerCeilingCheck(x, z);
    public void FlashCompass() => registry.FlashCompass();
    public void SendDeathPulse() { foreach (ushort link in Definition.Links) registry.ReceivePulse(link); }
    public void Retire() { SendDeathPulse(); MarkSourceBodyDead(); ItemFlags |= 1; Lifecycle.Kill(); }
    public bool ExecuteCommand(ushort opcode, ActorScriptCursor operands, ActorScriptEnvironment environment) =>
        throw new NotSupportedException($"DocOck{Definition.NodeId}: CDocOc runs its own command blocks (0x4347F0); " +
            $"the generic CBaddy script command0x{opcode:X4} never reaches it in the original.");
    public void MarkSourceBodyDead() => State.BodyFlags |= 0x40;

    private GodotPlayer RequirePlayer() => registry.Player ?? throw new InvalidOperationException("CDocOc::AI needs the live player (MechList).");
    private PlayerFollowCamera RequireCamera() => configuration.Camera() ??
        throw new InvalidOperationException("CDocOc::AI reaches CameraList before the session camera is bound.");
    private GodotBossGlobalOwner RequireBossGlobal() => configuration.BossGlobal ??
        throw new InvalidOperationException("CDocOc publishes gBossRelated through the scene boss slot.");
    private static GodotSwitchActor RequireSwitch(object control) =>
        control as GodotSwitchActor ?? throw new InvalidDataException("CDocOc switch slot does not hold a source CSwitch.");

    private void OnSourceRemoved(GodotScriptActor actor) { if (ReferenceEquals(actor, this)) DestroySourceOwnedState(); }
    /// <summary>CDocOc::~CDocOc (0x4346F0): gBossRelated = 0, Panel_DestroyHealthBar, command blocks and arm buffers.</summary>
    private void DestroySourceOwnedState()
    {
        if (destroyed) return;
        destroyed = true;
        registry.ActorRemoved -= OnSourceRemoved;
        configuration.BossGlobal?.Set(null, null);
        configuration.DestroyHealthBar();
        armRibbons?.Release();
        claws?.Release();
        State.CommandBlocks.Clear();
        Messages.Cleanup(all: true);
    }
}
