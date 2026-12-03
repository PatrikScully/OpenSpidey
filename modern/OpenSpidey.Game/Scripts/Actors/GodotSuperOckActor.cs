using System.Buffers.Binary;
using Godot;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.DocOck;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Actors.SuperOck;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Missions;
using OpenSpidey.Core.Player;
using OpenSpidey.Core.Rendering;
using OpenSpidey.Game.Effects;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.Player;
using OpenSpidey.Game.World;

namespace OpenSpidey.Game.Actors;

/// <summary>Source309 CSuperDocOck: module factory, constructor 0x4CBF40, CSuperDocOck_AI (0x4CCF80) and Hit (0x4D0860).</summary>
public partial class GodotSuperOckActor : GodotScriptActor, IActorScriptHost, IGodotSourceBaddyBody, ISuperOckHost
{
    private GodotActorRegistry registry = null!;
    private GodotSuperOckConfiguration configuration = null!;
    private SuperOckBrain brain = null!;
    private FixedJointTransform[] hookPose = [];
    private GodotOckArmRibbons? armRibbons;
    private GodotOckClaws? claws;
    private GodotCinematicFootprintShadow? shadow;
    private SkinGooEmitter? electrified;
    private GodotSkinGoo? goo;
    private bool begun, destroyed, deathPulseSent, grabLatch;
    public SuperOckState State { get; private set; } = null!;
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

    public static GodotSuperOckActor Create(TriggerNode node, GodotActorRegistry registry, GodotSuperOckConfiguration configuration)
    {
        ArgumentNullException.ThrowIfNull(registry);
        ArgumentNullException.ThrowIfNull(configuration);
        TriggerActorDefinition definition = TriggerActorDefinition.Read(node);
        if (definition.ActorType != SuperOckState.Type)
            throw new NotSupportedException("SuperOck factory requires source309.");
        int ordinal = registry.BaddyConstruction.RequireCurrentOrdinal();
        var actor = new GodotSuperOckActor { Name = $"SuperOck{node.Id}", registry = registry, configuration = configuration, Definition = definition };
        try
        {
            actor.State = new(node.Id, registry.Environment.LevelId, ordinal);
            if (definition.ClearsBodyFlag2) actor.State.BodyFlags &= ~2u;
            actor.State.BodyFlags &= ~0x10u;
            actor.Body = new()
            {
                Position = new FixedVector3(definition.Position.X, definition.Position.Y, definition.Position.Z) << 12,
                Angles = new(definition.Orientation.X, definition.Orientation.Y, definition.Orientation.Z),
                LinearDamping = new(1, 1, 1), AngularDamping = new(1, 1, 1)
            };
            actor.ScriptState = new() { ActorType = SuperOckState.Type, NodeId = node.Id };
            actor.Variables = new(actor.ScriptState, registry)
            {
                Position = actor.Body.Position, GroundOffset = 100, CollisionRadius = actor.State.MinorRadius,
                ItemFlags = 2, AnimationSpeed = 0x10000, Health = actor.State.Health
            };
            actor.Lifecycle = new(!definition.ClearsBodyFlag2, false);
            actor.Model = configuration.ModelFactory();
            actor.Model.AdvanceAutomatically = false;
            actor.AddChild(actor.Model);
            actor.armRibbons = GodotOckArmRibbons.Create("SuperOckArmRibbons", configuration.ArmTexture(OckArmRibbons.SuperOckTextureName));
            actor.AddChild(actor.armRibbons);
            actor.Lighting = new(actor.Model, configuration.Light(), configuration.LightingState);
            actor.World = new(actor, registry.Triggers);
            // CSuperDocOck keeps SquirtAngles' return (0x344) as its own command script; it never runs CBaddy::ParseScript.
            actor.Runtime = new(new ActorScriptCursor(definition.BehaviorData,
                checked(node.SourceOffset + definition.ObjectDataOffset + 18)), actor);
            actor.brain = new(actor.State, actor, definition.BehaviorData);
            actor.AddChild(new GodotNativeDestructionObserver { Name = "SuperOckDestructor", Destroyed = actor.DestroySourceOwnedState });
            registry.ActorRemoved += actor.OnSourceRemoved;
            actor.ItemFlags |= 0x480;
            SuperOckBrain.ArmCountdown(configuration.Countdown ??
                throw new InvalidOperationException("CSuperDocOck's constructor arms the session panel countdown."), configuration.Clock());
            actor.Model.RunClip(0);
            actor.BuildSourceTransform();
            return actor;
        }
        catch { actor.Free(); throw; }
    }

    internal override void Begin() { begun = true; BuildSourceTransform(); }
    internal override void Advance()
    {
        SourceUpdates++;
        State.BodyFlags = FrameTiming.Prepare(configuration.Clock(), unchecked((ushort)State.BodyFlags), ItemFlags,
            new(Model.Playback.Frame, Model.Playback.ClipId, Model.Playback.Direction));
        if ((ItemFlags & 2) != 0) FrameTiming.RecordAnimationElapsed(Model.AdvanceSourceTicks(FrameTiming.ElapsedTicks));
        if (!State.IsDead)
        {
            brain.Advance();
            TickElectrified();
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
        if (goo is not null && electrified is not null) goo.Sync(electrified.Particles);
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

    // ISuperOckHost: animation, timing and the authored node graph.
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
    public IReadOnlyList<ushort> TriggerLinks(int node) => MissionRuntime.ReadLinks(RequireNode(node));
    public ushort TriggerNodeType(int node) => RequireNode(node).TypeCode;
    public short TriggerNodeSubtype(int node) => BinaryPrimitives.ReadInt16LittleEndian(RequireNode(node).Data.Span[2..]);
    public ushort TriggerNodeValue(int node)
    {
        TriggerNode trigger = RequireNode(node);
        return BinaryPrimitives.ReadUInt16LittleEndian(trigger.Data.Span[(TriggerPlacement.Read(trigger).PositionOffset + 18)..]);
    }
    public void PulseLinks(int node) { foreach (ushort link in TriggerLinks(node)) registry.ReceivePulse(link); }
    public int GroundHeight(FixedVector3 position, int above, int below) => World.GroundHeight(position, above, below);
    private TriggerNode RequireNode(int node) => (uint)node < registry.Triggers.Nodes.Count ? registry.Triggers.Nodes[node] :
        throw new InvalidDataException($"SuperOck{Definition.NodeId}: node lookup references missing node {node}.");

    // Sounds, Redbook XA and MechList.
    public void PlayPositionalSound(int sound) => PlayPositionalSound(sound, Body.Position);
    public void PlayPositionalSound(int sound, FixedVector3 position) =>
        registry.Sounds?.PlayAt(unchecked((uint)sound), position, registry.SoundListener());
    public void PlaySpeech(int bank, int slot, int priority) => registry.VoicePlayback(bank, slot, priority);
    public void PlayPositionSpeech(int bank, int slot) => registry.PositionVoicePlayback(bank, slot, Body.Position, 0);
    public FixedVector3 PlayerPosition => registry.PlayerPosition ?? throw new InvalidOperationException("CSuperDocOck_AI reads MechList.");
    public short PlayerHealth => RequirePlayer().Combat.State.Health;
    public void HitPlayer(ActorHit hit) => RequirePlayer().Combat.Hit(hit);
    public bool HasMessages => Messages.Head is not null;
    public void CleanUpMessages() => Messages.Cleanup(all: true);
    public void ReceiveMessage(int code, object? sender, FixedVector3 vector = default) =>
        Messages.Enqueue(new ThugMessage(code, sender) { Vector0 = vector });

    public FixedVector3 DynamicHookPosition(int part)
    {
        FillHookPose();
        return ActorHookPosition.Evaluate(Body.Position, Body.Position >> 12, SourceTransformBasis, hookPose, OckArms.Hook(part));
    }

    private void FillHookPose()
    {
        if (hookPose.Length != Model.SourcePartCount) hookPose = new FixedJointTransform[Model.SourcePartCount];
        for (int index = 0; index < hookPose.Length; index++) hookPose[index] = Model.GetSourcePartPose(index);
    }

    /// <summary>CSuperDocOck footprint: hooks 3, 6, 16 and 13 on ShadowY, one subtractive Shadow2 quad.</summary>
    public void UpdateShadow()
    {
        Span<FixedVector3> hooks = stackalloc FixedVector3[SuperOckShadow.HookParts.Length];
        for (int index = 0; index < hooks.Length; index++) hooks[index] = DynamicHookPosition(SuperOckShadow.HookParts[index]);
        FixedVector3[] corners = SuperOckShadow.Corners(Body.Position, SourceTransformBasis, State.ShadowY, hooks);
        if (shadow is null)
        {
            shadow = GodotCinematicFootprintShadow.Create(configuration.ShadowTexture);
            AddChild(shadow);
            GodotCinematicFootprintShadow captured = shadow;
            configuration.SourceShadowCreated(new(captured, _ => { }, () => captured.IsAlive, captured.DestroySourceBit));
        }
        shadow.SetCorners(corners);
    }

    /// <summary>CSuperDocOck_BuildArms creates the claw meshes once; RenderClaws draws the chain from claw 0.</summary>
    private void SyncClaws()
    {
        if (claws is null)
        {
            GodotOckClaws created = configuration.CreateClaws("SuperOckClaws");
            AddChild(created);
            claws = created;
        }
        claws.Sync(State.Claws);
    }

    /// <summary>
    /// CSuperDocOckElectrified Move at 0x4CBE80. The brain calls this once; every later tick spawns one
    /// CSkinGoo from the 19 name sources at 0x557408 and runs CSkinGoo::Move (0x43AD30).
    /// </summary>
    public void CreateElectrifiedEffect()
    {
        if (electrified is not null) return;
        electrified = new SkinGooEmitter(SuperOckSkinGoo.Sources, SuperOckSkinGoo.Parameters);
        goo = GodotSkinGoo.Create("Electrified", configuration.GooTexture);
        AddChild(goo);
    }

    private void TickElectrified()
    {
        if (electrified is null) return;
        FillHookPose();
        bool tinted = (State.BodyFlags & 0x800) != 0;
        byte tint = (byte)State.Rgb;
        electrified.Tick(Random, SourceVertex, Body.Position, tinted, tint, particle =>
        {
            FixedVector3 a = ActorHookPosition.Evaluate(Body.Position, Body.Position >> 12, SourceTransformBasis, hookPose,
                new ActorHook(particle.LocalA.X, particle.LocalA.Y, particle.LocalA.Z, particle.Part));
            FixedVector3 b = ActorHookPosition.Evaluate(Body.Position, Body.Position >> 12, SourceTransformBasis, hookPose,
                new ActorHook(particle.LocalB.X, particle.LocalB.Y, particle.LocalB.Z, particle.Part));
            return (a, b);
        });
    }

    private SkinGooVertex SourceVertex(int part, int index)
    {
        var vertices = Model.SourceScene.Models[part].Vertices;
        if ((uint)index >= (uint)vertices.Count)
            throw new InvalidDataException($"Super Ock part {part} has no vertex {index} for CSkinGoo.");
        var position = vertices[index].Position;
        return new((short)position.X, (short)position.Y, (short)position.Z);
    }

    /// <summary>Grab states 16/64/256: PriorToVenomDistanceAttack, PlaySingleAnim(183), MechList field_554.</summary>
    public void BeginPlayerGrab(FixedVector3 direction, bool singleClaw)
    {
        GodotPlayer player = RequirePlayer();
        GodotPlayerDistanceAttackPreparation prep = (configuration.PlayerBinding?.Invoke().Web.DistanceAttackPreparation)
            ?? throw new InvalidOperationException("CSuperDocOck grab requires PriorToVenomDistanceAttack (DistanceAttackPreparation).");
        FixedVector3 forward = player.Combat.State.ForwardDirection;
        FixedVector3 orient = direction != default ? direction
            : forward != default ? forward : player.Controller.Orientation.Forward;
        prep.Prepare(orient);
        player.Combat.PlaySingleAnimation(183, 0, -1);
        grabLatch = false;
        // Original field_554 is UpdatePlayerGrab; SuperOckBrain also calls it while grabbing.
        player.Combat.InstallPlayerAi(() => UpdatePlayerGrab(singleClaw), savePrevious: true);
    }

    /// <summary>Grab release: restore field_554, Hit {4,20}, ActionState 0x800000, anim 176, push 256 along heading.</summary>
    public void EndPlayerGrab(ActorAngles heading)
    {
        GodotPlayer player = RequirePlayer();
        player.Combat.RestorePlayerAi();
        player.Combat.Hit(new ActorHit(4, 0, 0, 20, default));
        player.Combat.State.ActionState = 0x800000;
        player.Combat.PlaySingleAnimation(176, 0, -1);
        player.Combat.State.Velocity = FixedAim.Velocity(256, new AimAngles(heading.X, heading.Y));
        player.Controller.ApplyCombatState();
        grabLatch = false;
    }

    /// <summary>MechList 0x554 callbacks 0x4CE7D0/0x4CF270: latch, clear item 0x800, snap to claw(s), pose/transform.</summary>
    public void UpdatePlayerGrab(bool singleClaw)
    {
        grabLatch = !grabLatch;
        if (!grabLatch) return;
        GodotPlayer player = RequirePlayer();
        player.ActorState.ItemFlags = unchecked((ushort)(player.ActorState.ItemFlags & ~0x800));
        player.Combat.State.Position = GrabHoldPosition(singleClaw);
        player.Controller.ApplyCombatState();
        if ((player.ActorState.ItemFlags & 4) != 0) player.Melee?.ApplyPlayerPose();
        else player.RefreshCombatTransform();
    }

    private FixedVector3 GrabHoldPosition(bool singleClaw)
    {
        // Original searches BaddyList for type-308; fall back to SuperOck's own built claws.
        OckClaw[] claws = FindDocOck()?.State.Claws ?? State.Claws;
        FixedVector3 fallback = Body.Position + new FixedVector3(0, 0x80000, 0);
        if (singleClaw) return claws[1].Position == default ? fallback : claws[1].Position;
        FixedVector3 a = claws[0].Position, b = claws[1].Position;
        if (a == default) return b == default ? fallback : b;
        if (b == default) return a;
        return new(unchecked((a.X + b.X) >> 1), unchecked((a.Y + b.Y) >> 1), unchecked((a.Z + b.Z) >> 1));
    }

    private GodotDocOckActor? FindDocOck() =>
        registry.SourceList(ActorUpdateGroup.Enemy).SourceOrder.OfType<GodotDocOckActor>()
            .FirstOrDefault(actor => registry.Owns(actor) && !actor.State.IsDead);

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
        electrified?.Clear();
        goo?.Clear();
        Lifecycle.Kill();
    }

    public bool Hit(ActorHit hit)
    {
        bool accepted = brain.Hit(hit) != 0;
        SyncScriptStorage();
        return accepted;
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
        throw new NotSupportedException($"SuperOck{Definition.NodeId}: CSuperDocOck runs its own command blocks (0x4CC1F0); " +
            $"the generic CBaddy script command0x{opcode:X4} never reaches it in the original.");
    public void MarkSourceBodyDead() => State.BodyFlags |= 0x40;
    private GodotPlayer RequirePlayer() => registry.Player ?? throw new InvalidOperationException("CSuperDocOck_AI needs the live player (MechList).");
    private void OnSourceRemoved(GodotScriptActor actor) { if (ReferenceEquals(actor, this)) DestroySourceOwnedState(); }
    /// <summary>CSuperDocOck::~CSuperDocOck (0x4CC080): command blocks, arm buffers, claws and ribbons.</summary>
    private void DestroySourceOwnedState()
    {
        if (destroyed) return;
        destroyed = true;
        registry.ActorRemoved -= OnSourceRemoved;
        if (shadow is { } quad) { quad.DestroySourceBit(); configuration.SourceShadowRemoved(quad); }
        armRibbons?.Release();
        claws?.Release();
        electrified?.Clear();
        goo?.Clear();
        State.CommandBlocks.Clear();
        Messages.Cleanup(all: true);
    }
}
