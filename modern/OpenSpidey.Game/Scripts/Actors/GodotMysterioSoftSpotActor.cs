using Godot;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Mysterio;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Core.Missions;
using OpenSpidey.Game.Import;

namespace OpenSpidey.Game.Actors;

/// <summary>Source type329 CSoftSpot: Mysterio's damageable softspot/softeyes item, placed every frame by CMysterio::AI.</summary>
public partial class GodotMysterioSoftSpotActor : GodotScriptActor, IMysterioSoftSpotHost, IActorScriptHost, IGodotSourceBaddyBody
{
    private GodotActorRegistry registry = null!;
    private GodotMysterioConfiguration configuration = null!;
    private GodotMysterioActor? owner;
    private MysterioSoftSpotBrain brain = null!;
    private bool begun, destroyed, deathPulseSent;
    public MysterioSoftSpotState State { get; private set; } = null!;
    public ActorBodyMotion Body { get; } = new();
    public ImportedAnimatedModel Model { get; private set; } = null!;
    public ThugMessageQueue Messages { get; } = new();
    public ActorFrameTiming FrameTiming { get; } = new();
    public FixedJointTransform SourceTransformBasis { get; private set; }
    public override ActorUpdateGroup UpdateGroup => ActorUpdateGroup.Enemy;
    public override ushort SourceNodeId => State.Node;
    public override FixedVector3 SourcePosition => State.Position;
    public ushort ItemFlags { get => State.ItemFlags; set => State.ItemFlags = value; }
    public ushort MinorRadius => unchecked((ushort)State.MinorRadius);
    public ushort BodyFlags => unchecked((ushort)State.BodyFlags);
    public uint BehaviorFlags => State.BehaviorFlags;
    public short Health => State.Health;
    public int ElapsedTicks => FrameTiming.ElapsedTicks;
    public int Difficulty => registry.Difficulty;

    internal static GodotMysterioSoftSpotActor Create(GodotMysterioActor owner, short health, ushort node, int index,
        GodotActorRegistry registry, GodotMysterioConfiguration configuration)
    {
        var actor = new GodotMysterioSoftSpotActor
        {
            Name = $"SoftSpot{index}_{node}", registry = registry, configuration = configuration, owner = owner,
            Definition = owner.Definition with { ActorType = MysterioSoftSpotState.Type, NodeId = node, Links = [] }
        };
        try
        {
            actor.State = new(owner.State, health, node, index) { BodyFlags = 0x216 };
            actor.ScriptState = new() { ActorType = MysterioSoftSpotState.Type, NodeId = node };
            actor.Variables = new(actor.ScriptState, registry) { ItemFlags = 2, AnimationSpeed = 0x10000, Health = health };
            actor.Lifecycle = new(distanceSuspension: false, startsSuspended: false);
            actor.brain = new(actor.State, actor);
            actor.AddChild(new GodotNativeDestructionObserver { Name = "SoftSpotDestructor", Destroyed = actor.DestroySourceOwnedState });
            MysterioSoftSpotBrain.Construct(actor.State, actor);
            actor.Variables.ItemFlags = actor.State.ItemFlags;
            return actor;
        }
        catch { actor.Free(); throw; }
    }

    public void InitializeModel(string name)
    {
        Model = configuration.SoftSpotModelFactory(name);
        Model.AdvanceAutomatically = false;
        AddChild(Model);
    }

    internal override void Begin()
    {
        begun = true;
        registry.ActorRemoved += OnSourceRemoved;
        BuildTransform();
    }

    internal override void Advance()
    {
        SourceUpdates++;
        State.BodyFlags = FrameTiming.Prepare(configuration.Clock(), unchecked((ushort)State.BodyFlags), ItemFlags,
            new(Model.Playback.Frame, Model.Playback.ClipId, Model.Playback.Direction));
        if ((ItemFlags & 2) != 0) FrameTiming.RecordAnimationElapsed(Model.AdvanceSourceTicks(FrameTiming.ElapsedTicks));
        brain.Advance();
        Variables.Position = State.Position;
        Variables.Health = State.Health;
        Variables.ItemFlags = State.ItemFlags;
        Model.Visible = (ItemFlags & 0x8001) == 0;
    }

    public override void _Process(double delta)
    {
        if (!begun || destroyed || registry.Player is null) return;
        ItemFlags = configuration.IsSoftSpotCulled(this) ? (ushort)(ItemFlags | 0x8000) : (ushort)(ItemFlags & 0x7FFF);
        Model.Visible = (ItemFlags & 0x8001) == 0;
    }

    public int Random(int bound) => configuration.Random(bound);
    /// <summary>M3d_BuildTransform from the mount CMysterio::AI wrote into 0x08/0x14; 0x24 colour is not applied to the mesh yet.</summary>
    public void BuildTransform()
    {
        Body.Position = State.Position;
        Body.Angles = State.Angles;
        ActorAngles angles = State.Angles;
        SourceTransformBasis = FixedJointTransform.FromJoint(new(angles.X, angles.Y, angles.Z, 0, 0, 0));
        Transform3D transform = PsxCoordinates.CharacterTransform(SourceTransformBasis);
        transform.Origin = PsxCoordinates.FixedWorldPosition((State.Position >> 12) << 12);
        Transform = transform;
    }
    // CDamagedSoftSpotEffect (0x45AFD0 vtable) and its CSmokeGenerator are not rendered.
    public void CreateDamageEffect() { }
    /// <summary>CBaddy::Die(0) (0x404320): one death pulse through the waypoint node's links.</summary>
    public void Die()
    {
        if (State.IsDead) return;
        if ((State.BehaviorFlags & 0x4000) == 0 && !deathPulseSent && State.Node != ushort.MaxValue)
        {
            deathPulseSent = true;
            SendDeathPulse();
        }
        State.BodyFlags |= 0x40;
        ItemFlags |= 1;
        Lifecycle.Kill();
    }
    public bool Hit(ActorHit hit) => brain.Hit(hit) != 0;
    public void MarkSourceBodyDead() => State.BodyFlags |= 0x40;
    public void ReceiveMessage(int code, object? sender, FixedVector3 vector = default) =>
        Messages.Enqueue(new ThugMessage(code, sender) { Vector0 = vector });
    public void SendDeathPulse()
    {
        if (State.Node >= registry.Triggers.Nodes.Count) return;
        foreach (ushort link in MissionRuntime.ReadLinks(registry.Triggers.Nodes[State.Node])) registry.ReceivePulse(link);
    }
    public void Retire() { Die(); }
    public short ReadVariable(ushort variable, ActorScriptCursor operands) => Variables.Read(variable, operands);
    public void WriteVariable(ushort variable, ActorScriptCursor operands) => Variables.Write(variable, operands);
    public ActorScriptCursor ScriptAtNode(ushort nodeId) => registry.ScriptAtNode(nodeId);
    public bool PlayerCeilingCheck(short x, short z) => registry.PlayerCeilingCheck(x, z);
    public void FlashCompass() => registry.FlashCompass();
    public bool ExecuteCommand(ushort opcode, ActorScriptCursor operands, ActorScriptEnvironment environment) =>
        throw new NotSupportedException($"CSoftSpot{State.Index} has no actor script (command 0x{opcode:X4}).");
    private void OnSourceRemoved(GodotScriptActor actor) { if (ReferenceEquals(actor, this)) DestroySourceOwnedState(); }
    /// <summary>~CSoftSpot (0x45F8C0).</summary>
    private void DestroySourceOwnedState()
    {
        if (destroyed) return;
        destroyed = true;
        if (begun) registry.ActorRemoved -= OnSourceRemoved;
        MysterioSoftSpotBrain.Destroy(State);
        owner?.ForgetSoftSpot(this);
        Messages.Cleanup(all: true);
    }
}
