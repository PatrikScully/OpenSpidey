using Godot;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Choppers;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Missions;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.World;

namespace OpenSpidey.Game.Actors;

/// <summary>CChopper type 318. AI state 4 approaches a waypoint and fires along type-1002 links.</summary>
public partial class GodotChopperActor : GodotScriptActor, IMissionChopper, IGodotSourceBaddyBody, IActorScriptHost
{
    private GodotActorRegistry registry = null!;
    private GodotChopperConfiguration configuration = null!;
    private bool begun;
    private bool destroyed;
    public ActorFrameTiming FrameTiming { get; } = new();
    public ActorBodyMotion Body { get; private set; } = null!;
    public ImportedAnimatedModel Model { get; private set; } = null!;
    public override ActorUpdateGroup UpdateGroup => ActorUpdateGroup.Enemy;
    public override FixedVector3 SourcePosition => Body.Position;
    public ushort ItemFlags { get => Variables.ItemFlags; set => Variables.ItemFlags = value; }
    public ushort MinorRadius { get; private set; } = 200;
    public ushort BodyFlags { get; private set; }
    public uint BehaviorFlags => ScriptState.BehaviorFlags;
    public short Health { get; private set; } = 100;
    public int Flags218 { get; set; }
    public int Waypoint1F4 { get; set; }
    public int Velocity348 { get; set; }
    public int MinimumHeight350 { get; set; }
    public int TargetAngle358 { get; set; }
    /// <summary>CChopper::field_380; written by SetFlag when selector is zero.</summary>
    public bool Flag380 { get; private set; } = true;
    /// <summary>CChopper::field_3B4; cycles 2..9 for M3dUtils_GetHookPosition missile launches.</summary>
    public int MissileLaunchIndex { get; private set; } = 2;
    /// <summary>field_33C, realRegisterArr, field_31C and dumbAssPad for FireMachineGunAtWaypoint and AI state 4.</summary>
    private readonly ChopperMachineGunOrder machineGunOrder = new();
    private readonly ImmediateMesh gunMesh = new();
    private readonly StandardMaterial3D gunMaterial = new()
    {
        ShadingMode = BaseMaterial3D.ShadingModeEnum.Unshaded,
        CullMode = BaseMaterial3D.CullModeEnum.Disabled,
        Transparency = BaseMaterial3D.TransparencyEnum.Alpha,
        BlendMode = BaseMaterial3D.BlendModeEnum.Add,
        DepthDrawMode = BaseMaterial3D.DepthDrawModeEnum.Disabled,
        VertexColorUseAsAlbedo = true,
        VertexColorIsSrgb = true
    };
    private readonly List<GunTracer> gunTracers = [];
    private readonly ActorFrameTiming flightTiming = new();
    private ushort flightClockFlags = 4;
    private uint gunSound;
    private FixedVector3 sourceTransformTranslation;
    private FixedJointTransform sourceTransformBasis;
    private const int GunTracerFrames = 12;

    public static GodotChopperActor Create(TriggerNode node, GodotActorRegistry registry, GodotChopperConfiguration configuration)
    {
        ArgumentNullException.ThrowIfNull(registry); ArgumentNullException.ThrowIfNull(configuration);
        TriggerActorDefinition definition = TriggerActorDefinition.Read(node);
        if (definition.ActorType != ChopperState.ChopperType)
            throw new NotSupportedException("Chopper factory user0 requires type318.");
        var actor = new GodotChopperActor { Name = $"Chopper{node.Id}", registry = registry, configuration = configuration, Definition = definition };
        try
        {
            actor.Body = new()
            {
                Position = new FixedVector3(definition.Position.X, definition.Position.Y, definition.Position.Z) << 12,
                Angles = new(definition.Orientation.X, definition.Orientation.Y, definition.Orientation.Z), UseLocalVelocity = true
            };
            actor.ScriptState = new() { ActorType = definition.ActorType, NodeId = node.Id, BehaviorFlags = 1 };
            actor.Variables = new(actor.ScriptState, registry) { Position = actor.Body.Position, Health = actor.Health,
                CollisionRadius = actor.MinorRadius, ItemFlags = 2, AnimationSpeed = 0x10000 };
            actor.Lifecycle = new(!definition.ClearsBodyFlag2, false);
            actor.Runtime = new(new ActorScriptCursor(definition.BehaviorData, checked(node.SourceOffset + definition.ObjectDataOffset + 18)), actor);
            actor.Model = configuration.ModelFactory();
            actor.Model.AdvanceAutomatically = false; actor.AddChild(actor.Model);
            actor.AddChild(new GodotNativeDestructionObserver { Name = "SourceChopperDestructor", Destroyed = actor.DestroySourceOwnedState });
            actor.AddChild(new MeshInstance3D
            {
                Name = "MachineGunTracers", Mesh = actor.gunMesh, TopLevel = true,
                CastShadow = GeometryInstance3D.ShadowCastingSetting.Off
            });
            registry.ActorRemoved += actor.OnSourceRemoved;
            actor.Velocity348 = ChopperMachineGun.InitialFlightSpeed;
            actor.machineGunOrder.FlightPosition = actor.Body.Position;
            actor.machineGunOrder.Speed = actor.Velocity348;
            actor.BuildTransform();
            return actor;
        }
        catch { actor.Free(); throw; }
    }

    internal override void Begin() { Runtime.Start(registry.Environment); begun = true; BuildTransform(); }
    internal override void Advance()
    {
        SourceUpdates++;
        if ((ItemFlags & 2) != 0) FrameTiming.RecordAnimationElapsed(Model.AdvanceSourceTicks(FrameTiming.ElapsedTicks));
        flightClockFlags = flightTiming.PrepareClock(configuration.Timer(), flightClockFlags);
        bool firing = machineGunOrder.AiState == ChopperMachineGun.FiringState;
        if (firing)
        {
            machineGunOrder.Speed = Velocity348;
            ChopperMachineGun.IntegrateApproach(machineGunOrder, flightTiming.ElapsedTicks);
            Body.Position = machineGunOrder.FlightPosition;
            Variables.Position = Body.Position;
            BuildTransform();
        }
        if (firing || machineGunOrder.ShootingMode != 0 || gunSound != 0) MaintainMachineGun();
        if (firing) ChopperMachineGun.Step(machineGunOrder, registry.Triggers, node => registry.ReceivePulse(checked((ushort)node)));
        AgeGunTracers();
        SyncScriptStorage();
    }
    public override void _Process(double delta)
    {
        if (!begun || destroyed || configuration.PlayerProvider() is null) return;
        ItemFlags = configuration.IsSourceCulled(this) ? (ushort)(ItemFlags | 0x8000) : (ushort)(ItemFlags & 0x7FFF);
        Model.Visible = (ItemFlags & 0x8001) == 0;
    }
    public void BuildTransform()
    {
        Transform3D transform = PsxCoordinates.CharacterTransform(FixedJointTransform.FromJoint(new(Body.Angles.X, Body.Angles.Y, Body.Angles.Z, 0, 0, 0)));
        transform.Origin = PsxCoordinates.FixedWorldPosition(Body.Position);
        Transform = transform;
        sourceTransformTranslation = Body.Position >> 12;
        sourceTransformBasis = FixedJointTransform.FromJoint(new(Body.Angles.X, Body.Angles.Y, Body.Angles.Z, 0, 0, 0));
    }
    public void FireMissileAtWaypoint(uint waypoint)
    {
        FixedVector3 spawn = GetHookPosition(MissileLaunchIndex);
        MissileLaunchIndex = ChopperMissileConstruction.AdvanceMissileLaunchIndex(MissileLaunchIndex);
        GodotChopperMissileActor.Spawn(this, waypoint, spawn, registry, configuration.Missiles);
    }
    public FixedVector3 GetHookPosition(int index)
    {
        ActorHook hook = OriginalChopperModelPackets.Hooks.Hooks[index];
        int parts = Model.SourcePartCount;
        if (hook.PartIndex >= parts) throw new InvalidDataException($"Chopper hook {index} references missing part {hook.PartIndex}.");
        var pose = new FixedJointTransform[parts];
        for (int part = 0; part < parts; part++) pose[part] = Model.GetSourcePartPose(part);
        return ActorHookPosition.Evaluate(Body.Position, sourceTransformTranslation, sourceTransformBasis, pose, hook);
    }
    public void FireMachineGunAtWaypoint(uint waypoint, uint count)
    {
        if (machineGunOrder.AiState != ChopperMachineGun.FiringState)
            machineGunOrder.FlightPosition = Body.Position;
        ChopperMachineGun.FireAtWaypoint(machineGunOrder, registry.Triggers, waypoint, count);
    }
    public void SetFlag(ushort flag, short value)
    {
        if (flag != 0) throw new InvalidOperationException("CChopper::SetFlag (0x425990) only accepts flag selector 0.");
        Flag380 = value != 0;
    }
    public void ReceiveMessage(int code, object? sender, FixedVector3 vector = default) { }
    public bool Hit(ActorHit hit) { Health = (short)Math.Max(0, Health - hit.Damage); SyncScriptStorage(); return true; }
    public void MarkSourceBodyDead() => BodyFlags |= 0x40;
    public void MarkDead() => Lifecycle.Kill();
    public bool ExecuteCommand(ushort opcode, ActorScriptCursor operands, ActorScriptEnvironment environment)
    {
        if (GodotLinkedBaddyCommands.TryExecute(registry, SourceNodeId, opcode, operands)) return true;
        throw new NotSupportedException($"Chopper {Definition.NodeId}: source script command 0x{opcode:X4} is not connected.");
    }
    public short ReadVariable(ushort variable, ActorScriptCursor operands) { SyncScriptStorage(); return Variables.Read(variable, operands); }
    public void WriteVariable(ushort variable, ActorScriptCursor operands)
    {
        SyncScriptStorage(); Variables.Write(variable, operands);
        Body.Position = Variables.Position; Health = Variables.Health; MinorRadius = Variables.CollisionRadius;
    }
    public ActorScriptCursor ScriptAtNode(ushort nodeId) => registry.ScriptAtNode(nodeId);
    public bool PlayerCeilingCheck(short x, short z) => registry.PlayerCeilingCheck(x, z);
    public void FlashCompass() => registry.FlashCompass();
    public void SendDeathPulse() { foreach (ushort link in Definition.Links) registry.ReceivePulse(link); }
    public void Retire() { SendDeathPulse(); MarkSourceBodyDead(); ItemFlags |= 1; MarkDead(); }
    private void SyncScriptStorage()
    {
        Variables.Position = Body.Position; Variables.Health = Health; Variables.CollisionRadius = MinorRadius;
    }
    private void OnSourceRemoved(GodotScriptActor actor) { if (ReferenceEquals(actor, this)) DestroySourceOwnedState(); }
    private void MaintainMachineGun()
    {
        int clock = configuration.AttackClock();
        if (machineGunOrder.ShootingMode == 0)
        {
            if (gunSound != 0 && (clock & 3) == 0)
            {
                registry.Sounds?.Stop(gunSound);
                gunSound = 0;
            }
        }
        else if (gunSound == 0)
        {
            uint started = registry.Sounds?.PlayAt(ChopperMachineGun.GunLoopSound, Body.Position, registry.SoundListener()) ?? 0;
            if (started != 0 && started != uint.MaxValue) gunSound = started;
        }
        else if ((clock & 3) == 0)
            registry.Sounds?.UpdatePosition(gunSound, Body.Position, registry.SoundListener());

        if (machineGunOrder.ShootingMode == 2 && (clock & 3) == 0)
        {
            FixedVector3 muzzle = GetHookPosition(1);
            if (ChopperMachineGun.PrepareShot(machineGunOrder, clock, out FixedVector3 aim))
                gunTracers.Add(new(muzzle, aim));
        }
        else ChopperMachineGun.PrepareShot(machineGunOrder, clock, out _);
    }

    private void AgeGunTracers()
    {
        bool occupied = gunTracers.Count > 0;
        for (int index = gunTracers.Count - 1; index >= 0; index--)
            if (++gunTracers[index].Age >= GunTracerFrames) gunTracers.RemoveAt(index);
        if (occupied || gunTracers.Count > 0) RebuildGunLines();
    }

    private void RebuildGunLines()
    {
        gunMesh.ClearSurfaces();
        if (gunTracers.Count == 0) return;
        gunMesh.SurfaceBegin(Mesh.PrimitiveType.Lines, gunMaterial);
        foreach (GunTracer tracer in gunTracers)
        {
            float fade = 1f - tracer.Age / (float)GunTracerFrames;
            var color = new Color(1f, 0.72f, 0.15f, fade);
            gunMesh.SurfaceSetColor(color);
            gunMesh.SurfaceAddVertex(PsxCoordinates.FixedWorldPosition(tracer.Muzzle));
            gunMesh.SurfaceSetColor(color);
            gunMesh.SurfaceAddVertex(PsxCoordinates.FixedWorldPosition(tracer.Aim));
        }
        gunMesh.SurfaceEnd();
    }

    private void DestroySourceOwnedState()
    {
        if (destroyed) return;
        destroyed = true;
        if (gunSound != 0) registry.Sounds?.Stop(gunSound);
        gunSound = 0;
        registry.ActorRemoved -= OnSourceRemoved;
    }

    private sealed class GunTracer(FixedVector3 muzzle, FixedVector3 aim)
    {
        public FixedVector3 Muzzle { get; } = muzzle;
        public FixedVector3 Aim { get; } = aim;
        public int Age { get; set; }
    }
}
