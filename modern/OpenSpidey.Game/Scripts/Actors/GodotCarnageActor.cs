using Godot;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Carnage;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Cameras;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Game.Effects;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.Player;
using OpenSpidey.Game.World;

namespace OpenSpidey.Game.Actors;

/// <summary>Original source314 CCarnage: constructor 0x41BB10, CCarnage::AI 0x41C7F0 with every state leaf, Hit, Grab and TugImpulse.</summary>
public partial class GodotCarnageActor : GodotScriptActor, ICarnageHost, IActorScriptHost, IGodotSourceBaddyBody, IActorAttackMonitorHost
{
    private GodotActorRegistry registry = null!;
    private GodotCarnageConfiguration configuration = null!;
    private CarnageBrain brain = null!;
    private GodotSonicBubble? sonicBubble;
    private VertexWobbleState bubbleWobble = null!;
    private SkinGooEmitter? electrified;
    private GodotSkinGoo? goo;
    private GodotCinematicFootprintShadow? shadow;
    private FixedJointTransform[] hookPose = [];
    private bool begun, destroyed, publishedBoss;
    public CarnageState State { get; private set; } = null!;
    public ActorProcedureState Actor { get; private set; } = null!;
    public ActorProcedureList Procedures { get; } = new();
    public ThugMessageQueue Messages { get; } = new();
    public ActorBodyMotion Body => Actor.Body;
    public ImportedAnimatedModel Model { get; private set; } = null!;
    public GodotSourceVertexLighting Lighting { get; private set; } = null!;
    public GodotActorWorldQuery World { get; private set; } = null!;
    public ActorFrameTiming FrameTiming { get; } = new();
    public FixedJointTransform SourceTransformBasis { get; private set; }
    public override ActorUpdateGroup UpdateGroup => ActorUpdateGroup.Enemy;
    public override FixedVector3 SourcePosition => Body.Position;
    public ushort ItemFlags { get => Variables.ItemFlags; set => Variables.ItemFlags = value; }
    public ushort MinorRadius => State.MinorRadius;
    public ushort BodyFlags => unchecked((ushort)State.BodyFlags);
    public uint BehaviorFlags => State.Field218;
    public short Health => State.Health;

    public static GodotCarnageActor Create(TriggerNode node, GodotActorRegistry registry, GodotCarnageConfiguration configuration)
    {
        ArgumentNullException.ThrowIfNull(registry);
        ArgumentNullException.ThrowIfNull(configuration);
        TriggerActorDefinition definition = TriggerActorDefinition.Read(node);
        if (definition.ActorType != CarnageState.Type)
            throw new NotSupportedException("Carnage factory requires source314.");
        if (definition.Links.Count != 1)
            throw new InvalidDataException($"Carnage{node.Id}: constructor requires exactly one authored link.");
        int ordinal = registry.BaddyConstruction.RequireCurrentOrdinal();
        var actor = new GodotCarnageActor { Name = $"Carnage{node.Id}", registry = registry, configuration = configuration, Definition = definition };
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
            actor.ScriptState = new() { ActorType = CarnageState.Type, NodeId = node.Id };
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
            // CCarnage::CCarnage never calls CBaddy::ParseScript, so the authored behavior bytes are never executed.
            actor.Runtime = new(new ActorScriptCursor(definition.BehaviorData,
                checked(node.SourceOffset + definition.ObjectDataOffset + 18)), actor);
            actor.brain = new(actor.State, actor);
            actor.AddChild(new GodotNativeDestructionObserver { Name = "CarnageDestructor", Destroyed = actor.DestroySourceOwnedState });
            registry.ActorRemoved += actor.OnSourceRemoved;
            actor.ItemFlags |= 0x480;
            CarnageBrain.Construct(actor.State, definition.Links[0]);
            configuration.CreateHealthBar(actor.State);
            // CCarnage::CCarnage calls CreateSonicBubbleVertexWobbler after the health bar, before the first AI tick.
            actor.bubbleWobble = configuration.CreateSonicBubbleWobble(actor.Random);
            actor.Model.SetSourceHiddenParts(actor.State.HiddenParts);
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
        State.InputFlags = ScriptState.PendingSignals;
        // The bit is on the global list from construction, including frames before CSonicBubble exists.
        if (sonicBubble is not null) sonicBubble.Step();
        else bubbleWobble.Move();
        brain.Advance();
        TickElectrified();
        ScriptState.PendingSignals = State.InputFlags;
        SyncScriptStorage();
        Model.SetSourceHiddenParts(State.HiddenParts);
        Model.Visible = (ItemFlags & 0x8001) == 0;
    }

    public override void _Process(double delta)
    {
        if (!begun || destroyed) return;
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

    // Body, animation and procedures.
    public int ElapsedTicks => FrameTiming.ElapsedTicks;
    public int AnimationId => Model.ClipId;
    public int AnimationFrame => Model.Playback.Frame;
    public bool AnimationFinished
    {
        get => Model.Playback.Finished != 0;
        set => Model.SetAnimationFinished((byte)(value ? 1 : 0));
    }
    public void RunAnimation(int animation) => Model.RunClip(animation);
    public int Difficulty => registry.Difficulty;
    public bool WhatIf => registry.Environment.WhatIf;
    public int Random(int bound) => registry.RandomSource(bound);
    public void AttachAttackMonitor(int startFrame, uint hookMask, int frames, uint completionMask) =>
        Procedures.Attach(new ActorAttackMonitorProcedure(Actor, this, startFrame, hookMask, frames, completionMask));
    public void AttachStateSwitchMessage(CarnageState state, int message) =>
        Procedures.Attach(new CarnageStateSwitchMessageProcedure(state, message, code => ReceiveMessage(code, this)));

    // MechList.
    public FixedVector3 PlayerPosition => registry.PlayerPosition ?? default;
    public FixedVector3 PlayerVelocity => RequirePlayer().Controller.Velocity;
    public ushort PlayerCollisionFlags => RequirePlayer().Combat.State.CollisionFlags;
    public short PlayerHealth => registry.Player?.Combat.State.Health ?? 0;
    public short PlayerYaw => RequirePlayer().Controller.Orientation.Heading;
    public uint PlayerActionState => RequirePlayer().Combat.State.ActionState;
    public bool PlayerIsCrawling => RequirePlayer().Combat.State.IsCrawling;
    public bool PlayerOnWall => RequirePlayer().Combat.State.Field8E8 != 0;
    public bool PlayerOnCeiling => RequirePlayer().Combat.State.Field8E9 != 0;
    public void HitPlayer(ActorHit hit) => RequirePlayer().Combat.Hit(hit);
    public bool PlayerGrabUpdate(ref FixedVector3 position, ref short yaw) =>
        (configuration.PlayerBinding().Player.Melee ?? throw new InvalidOperationException("CPlayer::GrabUpdate needs the player melee owner."))
            .ZipDive.GrabUpdate(ref position, ref yaw);
    public bool SweepHitsPlayer(FixedVector3 from, FixedVector3 to)
    {
        if (registry.Player is not { } player) return false;
        var body = new ActorLaserBody(player, PlayerPosition, player.ActorState.MinorRadius, player.ActorState.BodyFlags);
        return ActorLaserCollision.CheckBodies(from, to, [body], radiusScale: 4096,
            ignoreRadius: configuration.PlayerBinding().Combat.Session.IgnoreSphereRadius) is not null;
    }

    // World.
    public int GroundHeight(FixedVector3 position) => World.GroundHeight(position, 0, 0x2000);
    public bool LineOfSight(FixedVector3 from, FixedVector3 to)
    {
        FixedVector3 hit = default;
        return World.LineOfSight(from, to, 0, ref hit);
    }
    public CarnageLineHit? LineToItem(FixedVector3 start, FixedVector3 end)
    {
        int length = OpenSpidey.Core.Actors.Venom.VenomLineProbe.Length(start, end);
        if (length <= 0 || World.Trace(start, end) is not { } hit) return null;
        // SLineInfo.Distance is the hit parameter in whole units along the line; derive it from the contact point.
        return new CarnageLineHit(FixedVectorMath.OriginalDistance(start, hit.Position), length);
    }
    public FixedVector3 GetHookPosition(ActorHook hook) => GetDynamicHookPosition(hook);
    /// <summary>M3dUtils_GetDynamicHookPosition against the live posed carnage skeleton.</summary>
    public FixedVector3 GetDynamicHookPosition(ActorHook hook)
    {
        if (hookPose.Length != Model.SourcePartCount) hookPose = new FixedJointTransform[Model.SourcePartCount];
        for (int part = 0; part < hookPose.Length; part++) hookPose[part] = Model.GetSourcePartPose(part);
        return ActorHookPosition.Evaluate(Body.Position, Body.Position >> 12, SourceTransformBasis, hookPose, hook);
    }
    /// <summary>carnage.psx CSuper part boxes for melee and trap/yank web contacts.</summary>
    public IReadOnlyList<ActorPartBox> CollisionBoxes() => configuration.CollisionBoxes();
    /// <summary>Posed-part collide for player melee and trap/yank web contacts.</summary>
    public bool CollideWithPartBoxes(FixedVector3 start, FixedVector3 end, int scale, out ActorHook hit)
    {
        IReadOnlyList<ActorPartBox> boxes = CollisionBoxes();
        if (hookPose.Length != Model.SourcePartCount) hookPose = new FixedJointTransform[Model.SourcePartCount];
        for (int part = 0; part < hookPose.Length; part++) hookPose[part] = Model.GetSourceAnimationPartPose(part);
        ActorAngles angles = Body.Angles;
        FixedJointTransform basis = FixedJointTransform.FromJoint(new(angles.X, angles.Y, angles.Z, 0, 0, 0));
        return ActorPartCollision.TryCollide(Body.Position, basis, hookPose, boxes, Model.SourceHiddenParts, start, end, scale, out hit);
    }

    // Audio.
    public void PlayPositionalSound(int sound) => registry.Sounds?.PlayAt(unchecked((uint)sound), Body.Position, registry.SoundListener());
    public void PlayXa(int bank, int slot) => configuration.TryPlayPositionSpeech(bank, slot, Body.Position, 0);
    public bool XaIdle => configuration.XaIdle();
    public int XaCooldown => configuration.XaCooldown();

    // Webs: CTrapWebEffect::Burst clears the contact binding, which is all pWhatever = 0 releases here.
    private IThugTrapWeb? Web(bool tug) => configuration.RecoverWeb(this, tug);
    public bool WebHandleSet(bool tug) => Web(tug) is not null;
    public bool BurstWeb(bool tug)
    {
        IThugTrapWeb? web = Web(tug);
        web?.Burst();
        return web is not null;
    }
    public void ClearWebHandle(bool tug) { }
    public int? TrapWebSegmentCount() => Web(false) switch
    {
        null => null,
        TrapWebEffect web => web.HookCount,
        _ => throw new NotSupportedException("Carnage trap webs must be CTrapWebEffect contacts.")
    };

    // Sonic bubble, signals and the level-end pulse.
    public void CreateSonicBubble()
    {
        if (sonicBubble is not null) throw new InvalidOperationException("CCarnage::Initialise builds one CSonicBubble.");
        // CSonicBubble stays on BaddyList at the origin after Carnage itself is gone; only the level teardown frees it.
        // The mesh is the object-region SModel whose vertices CreateSonicBubbleVertexWobbler has been moving.
        sonicBubble = configuration.CreateSonicBubbleMesh(bubbleWobble);
        sonicBubble.Name = "SonicBubble";
        registry.AddChild(sonicBubble);
        SetSonicBubbleScale(0);
    }
    public bool SetSonicBubbleScale(int scale)
    {
        if (sonicBubble is null || !GodotObject.IsInstanceValid(sonicBubble)) return false;
        short value = unchecked((short)scale);
        Transform3D transform = PsxCoordinates.CharacterTransform(FixedJointTransform.FromJoint(new(0, 0, 0, 0, 0, 0)));
        transform.Basis = transform.Basis.Scaled(Vector3.One * (value / 4096f));
        transform.Origin = PsxCoordinates.FixedWorldPosition(default);
        sonicBubble.Transform = transform;
        sonicBubble.Visible = value != 0;
        return true;
    }
    public void SignalControlNode(int node)
    {
        foreach (GodotScriptActor actor in registry.SourceActors(ActorUpdateGroup.Control))
            if (actor.SourceNodeId == node) actor.ScriptState.PendingSignals |= 1;
    }
    public int TriggerNodeCount => registry.Triggers.Nodes.Count;
    public ushort TriggerNodeKind(int node) => registry.Triggers.Nodes[node].TypeCode;
    public FixedVector3 TriggerPosition(int node) => World.WaypointPosition(node);
    public void SendPulseToNode(int node) => registry.ReceivePulse(checked((ushort)node));

    // Boss camera.
    public void EnterBossCamera()
    {
        if (registry.Player is { } player) player.Combat.ExitLookaroundMode();
        PlayerFollowCamera camera = configuration.Camera();
        camera.ScriptRig.SetMode(16);
        camera.Ai.Boss.SpinRate = 63;
        camera.Ai.Boss.StationaryRadius = 128;
        CameraTripodState tripod = camera.Ai.Tripod;
        tripod.EaseX = 4;
        tripod.EaseY = 8;
        tripod.EaseZ = 4;
        configuration.SetGlobalBoss(new CameraFocusTarget(this, () => SourcePosition));
        publishedBoss = true;
    }
    public void SetBossCameraStationaryRadius(int radius) => configuration.Camera().Ai.Boss.StationaryRadius = radius;

    public void ThrowBlade(FixedVector3 start, FixedVector3 target) =>
        GodotSymbioteBlade.Spawn(start, target, registry, configuration.ObjectMesh, configuration.Clock,
            () => configuration.PlayerBinding().Combat.Session.IgnoreSphereRadius);
    /// <summary>
    /// CCarnageElectrified::Move (0x41B910) births one CSkinGoo per tick through the checksum
    /// constructor (sources 0x548CC8, params 0x548DB0). Present creates that spawner; absent
    /// deletes it. Quads already born keep moving until they die.
    /// </summary>
    public void SetElectrified(bool present)
    {
        if (!present)
        {
            if (electrified is not null) electrified.Spawning = false;
            return;
        }
        if (electrified is null)
        {
            electrified = new SkinGooEmitter(CarnageSkinGoo.Sources, CarnageSkinGoo.Parameters);
            goo = GodotSkinGoo.Create("Electrified", configuration.GooTexture);
            AddChild(goo);
        }
        electrified.Spawning = true;
    }

    /// <summary>Runs after AI so a spawner created this tick births its first quad on the current pose.</summary>
    private void TickElectrified()
    {
        if (electrified is null || goo is null) return;
        if (!electrified.Spawning && electrified.Particles.Count == 0)
        {
            goo.Clear();
            return;
        }
        // CItem mFlags bit 0x800 and the low byte of mRGB at 0x24. A wider colour still tints from that low byte.
        bool tinted = (ItemFlags & 0x800) != 0;
        byte tint = (byte)State.TintColor;
        electrified.Tick(Random, SourceVertex, Body.Position, tinted, tint, particle =>
        {
            FixedVector3 a = GetDynamicHookPosition(new ActorHook(particle.LocalA.X, particle.LocalA.Y, particle.LocalA.Z, particle.Part));
            FixedVector3 b = GetDynamicHookPosition(new ActorHook(particle.LocalB.X, particle.LocalB.Y, particle.LocalB.Z, particle.Part));
            return (a, b);
        });
    }

    private SkinGooVertex SourceVertex(int part, int index)
    {
        var vertices = Model.SourceScene.Models[part].Vertices;
        if ((uint)index >= (uint)vertices.Count)
            throw new InvalidDataException($"Carnage part {part} has no vertex {index} for CSkinGoo.");
        var position = vertices[index].Position;
        return new((short)position.X, (short)position.Y, (short)position.Z);
    }

    /// <summary>CCarnage::DoMGSShadow (0x420010): hooks 3, 6, 17 and 13 on field_364, one subtractive Shadow2 quad. Null deletes it.</summary>
    public void UpdateShadow(int? groundY)
    {
        if (groundY is not int y)
        {
            ReleaseShadow();
            return;
        }
        Span<FixedVector3> hooks = stackalloc FixedVector3[CarnageShadow.HookParts.Length];
        for (int index = 0; index < hooks.Length; index++)
            hooks[index] = GetDynamicHookPosition(new ActorHook(0, 0, 0, CarnageShadow.HookParts[index]));
        FixedVector3[] corners = CarnageShadow.Corners(Body.Position, SourceTransformBasis, y, hooks);
        if (shadow is null)
        {
            shadow = GodotCinematicFootprintShadow.Create(configuration.ShadowTexture);
            AddChild(shadow);
            GodotCinematicFootprintShadow captured = shadow;
            configuration.SourceShadowCreated(new(captured, _ => { }, () => captured.IsAlive, captured.DestroySourceBit));
        }
        shadow.SetCorners(corners);
    }

    private void ReleaseShadow()
    {
        if (shadow is not { } quad) return;
        quad.DestroySourceBit();
        configuration.SourceShadowRemoved(quad);
        shadow = null;
        if (!destroyed) quad.QueueFree();
    }

    // CAIProc_MonitorAttack hooks against the player.
    public int DomeCount => configuration.PlayerBinding().Web.Domes?.DomeCount ?? 0;
    public ushort AttackDamage => Variables.Damage;
    public FixedVector3 GetActorHookPosition(ActorHook hook) => GetHookPosition(hook);
    public bool CollideWithPlayer(FixedVector3 from, FixedVector3 to, int collisionScale, out ActorHook hitHook) =>
        RequirePlayer().Combat.CollideWithPlayer(from, to, collisionScale, out hitHook);
    // CCarnage::CreateCombatImpactEffect (0x41FFA0) spawns sixteen CCarnageHitSpark particles, which are not rendered yet.
    public void CreateCombatImpactEffect(FixedVector3 position, int flags) { }
    public void PlayPositionSound(ushort sound, FixedVector3 position, int volume) =>
        registry.Sounds?.PlayAt(sound, position, registry.SoundListener());
    // CCarnage inherits the empty CBaddy::Victorious.
    public void Victorious() { }

    /// <summary>CCarnage::Hit (0x41BD50); the slide fields it writes back into the caller's SHitInfo stay local here.</summary>
    public bool Hit(ActorHit hit)
    {
        bool accepted = brain.Hit(ref hit) != 0;
        SyncScriptStorage();
        return accepted;
    }
    /// <summary>CCarnage::Grab (0x41C3B0), vtable slot 10.</summary>
    public bool Grab() => brain.Grab();
    /// <summary>CCarnage_TugImpulse (0x41F5A0), vtable slot 7.</summary>
    public bool TugImpulse(FixedVector3 direction, IReadOnlyList<FixedVector3>? path) =>
        brain.TugImpulse(ref direction, path?.ToArray());
    public void MarkSourceBodyDead() => State.BodyFlags |= 0x40;
    public void ReceiveMessage(int code, object? sender, FixedVector3 vector = default) =>
        Messages.Enqueue(new ThugMessage(code, sender) { Vector0 = vector });

    private void SyncScriptStorage()
    {
        Variables.Position = Body.Position;
        Variables.Health = State.Health;
        Variables.CollisionRadius = State.MinorRadius;
        Variables.GroundOffset = State.Field21E;
    }
    public short ReadVariable(ushort variable, ActorScriptCursor operands) { SyncScriptStorage(); return Variables.Read(variable, operands); }
    public void WriteVariable(ushort variable, ActorScriptCursor operands)
    {
        SyncScriptStorage();
        Variables.Write(variable, operands);
        Body.Position = Variables.Position;
        State.Health = Variables.Health;
        State.MinorRadius = Variables.CollisionRadius;
    }
    public bool ExecuteCommand(ushort opcode, ActorScriptCursor operands, ActorScriptEnvironment environment) =>
        throw new InvalidOperationException(
            $"Carnage{Definition.NodeId}: CCarnage::CCarnage (0x41BB10) never parses a script, so command 0x{opcode:X4} cannot reach it.");
    public ActorScriptCursor ScriptAtNode(ushort nodeId) => registry.ScriptAtNode(nodeId);
    public bool PlayerCeilingCheck(short x, short z) => registry.PlayerCeilingCheck(x, z);
    public void FlashCompass() => registry.FlashCompass();
    public void SendDeathPulse() { foreach (ushort link in Definition.Links) registry.ReceivePulse(link); }
    public void Retire() { SendDeathPulse(); MarkSourceBodyDead(); ItemFlags |= 1; Lifecycle.Kill(); }

    private GodotPlayer RequirePlayer() => registry.Player ?? throw new InvalidOperationException("CCarnage needs the live player (MechList).");
    private void OnSourceRemoved(GodotScriptActor actor) { if (ReferenceEquals(actor, this)) DestroySourceOwnedState(); }
    /// <summary>CCarnage::~CCarnage frees its electrified wrap and yank path; the sonic bubble and thrown blades outlive it.</summary>
    private void DestroySourceOwnedState()
    {
        if (destroyed) return;
        destroyed = true;
        registry.ActorRemoved -= OnSourceRemoved;
        if (sonicBubble is { } bubble && GodotObject.IsInstanceValid(bubble)) bubble.ContinueAfterActor();
        ReleaseShadow();
        // The original leaves gBossRelated dangling; release it rather than publishing a freed body.
        if (publishedBoss) configuration.SetGlobalBoss(null);
        State.Field344 = null;
        Messages.Cleanup(all: true);
    }
}
