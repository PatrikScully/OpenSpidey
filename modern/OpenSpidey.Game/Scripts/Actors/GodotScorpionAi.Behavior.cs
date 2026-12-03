using Godot;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Actors.Scorpion;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Audio;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Missions;
using OpenSpidey.Core.Player;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.Player;
using OpenSpidey.Game.World;

namespace OpenSpidey.Game.Actors;

partial class GodotScorpionAi
{
    void IScorpionBrainHost.StepBehavior(ScorpionBehaviorRoutine routine, object? target) => StepBehavior(routine, target);
    private ActorWaypointRoute? route;
    public int BaddyCollisionCheck { get; set; } = 1;
    public int AttackClock => Encounter.AttackClock;

    public void StepBehavior(ScorpionBehaviorRoutine routine, object? target = null)
    {
        switch (routine)
        {
            case ScorpionBehaviorRoutine.GetTugged: ScorpionBehavior.GetTugged(targets, this); break;
            case ScorpionBehaviorRoutine.WindUpEnvironmentalAttack: ScorpionBehavior.WindUpEnvironmentalAttack(targets, this, Encounter.Registry.RandomSource); break;
            case ScorpionBehaviorRoutine.ReactToJonah: ScorpionBehavior.ReactToJonah(targets, this); break;
            case ScorpionBehaviorRoutine.AvoidObstacle: ScorpionBehavior.AvoidObstacle(targets, this); break;
            case ScorpionBehaviorRoutine.Die: ScorpionBehavior.Die(targets, this, actor.FrameTiming.ElapsedTicks); break;
            case ScorpionBehaviorRoutine.PursueTarget: ScorpionBehavior.PursueTarget(targets, this, target ?? throw new InvalidOperationException("PursueTarget requires a recovered target.")); break;
            case ScorpionBehaviorRoutine.FollowWaypoints: ScorpionBehavior.FollowWaypoints(targets, this); break;
            case ScorpionBehaviorRoutine.GetTrapped: ScorpionBehavior.GetTrapped(targets, this, actor.FrameTiming.ElapsedTicks); break;
            case ScorpionBehaviorRoutine.FireTailLaser: ScorpionBehavior.FireTailLaser(targets, this, Encounter.Registry.RandomSource); break;
            case ScorpionBehaviorRoutine.AttackEnvironmentalObject:
                ScorpionBehavior.AttackEnvironmentalObject(targets, this, target ?? throw new InvalidOperationException("AttackEnvironmentalObject requires a recovered target."), actor.FrameTiming.ElapsedTicks, Encounter.Registry.RandomSource);
                break;
            case ScorpionBehaviorRoutine.Gloat:
                throw new NotSupportedException($"CScorpion behavior leaf {routine} (0x{(int)routine:X6}) is not ported.");
            default:
                throw new NotSupportedException($"CScorpion behavior leaf {routine} (0x{(int)routine:X6}) is not dispatched.");
        }
    }

    public FixedVector3 WaypointPosition(int node) => World.WaypointPosition(node);
    public void RunAppropriateAnimation()
    {
        ScorpionState body = Body;
        ushort first = (byte)body.MovementAnimations, second = (byte)(body.MovementAnimations >> 8);
        if (body.Animation.ClipId == first && body.Animation.Finished == 0) return;
        if (body.Animation.ClipId == second && body.Animation.Finished == 0) return;
        if (body.Animation.ClipId != first) { actor.RunAnimation(first, 0, -1); return; }
        actor.RunAnimation(second, 0, -1);
    }

    public void TryAttachPointLookAt(FixedVector3 point, uint completionMask, int rate, int tolerance) =>
        actor.Procedures.Attach(ActorLookAtProcedure.ForPoint(actor.Motion, point, completionMask, rate, tolerance));
    public void TryAttachStateSwitchMessage(int code) =>
        actor.Procedures.Attach(new ScorpionStateSwitchMessageProcedure(Body, code, message => actor.ReceiveMessage(new ThugMessage(message, actor))));
    public void AttachSpeech(int bank, int slot) => actor.SpeechAttachment.Attach(Encounter.Clock, bank, slot);
    public void StopSpeech() { }
    public void SuppressPlayerInput(int ticks) => Encounter.Player.Controller.SetIgnoreInputTimer(ticks);
    /// <summary>Trig_SendPulse(Trig_GetLinksPointer(node)): the links are pulsed, never the scorpion's own node.</summary>
    public void SendPulse(ushort node)
    {
        // ScorpionBrainState.DeathPulseSent and the script fast-forward's ScriptState byte are the one source 0x211.
        if (node == actor.SourceNodeId && !actor.ScriptState.TryMarkDeathPulseSent()) return;
        foreach (ushort link in MissionRuntime.ReadLinks(Encounter.Registry.Triggers.Nodes[node])) Encounter.Registry.ReceivePulse(link);
    }
    public bool HasCamera => Encounter.BossCamera is not null;
    public short CameraAngle => Encounter.EncounterCamera.Angle;
    public void SetCameraMode(int mode) => Encounter.EncounterCamera.SetMode(unchecked((uint)mode));
    public void TrackScorpionPositionAndOrientation(ScorpionState scorpion)
    {
        if (!ReferenceEquals(scorpion, Body)) throw new InvalidOperationException("The death camera must track the live CScorpion body.");
        Encounter.BoundCamera?.TrackScorpionDeathView(actor.Motion.Body.Position, actor.Motion.Body.Angles);
    }
    public void SetCameraAngle(short angle, ushort ticks) => Encounter.EncounterCamera.SetAngle(angle, ticks);
    public void SetCameraXOffset(short offset, ushort ticks) => Encounter.EncounterCamera.SetXOffset(offset, ticks);
    public void SetCameraYOffset(short offset, ushort ticks) => Encounter.EncounterCamera.SetYOffset(offset, ticks);
    public void SetCameraZOffset(short offset, ushort ticks) => Encounter.EncounterCamera.SetZOffset(offset, ticks);
    public void SetCameraHorizontalDistance(ushort distance, ushort ticks) => Encounter.EncounterCamera.SetHorizontalDistance(distance, ticks);
    public void SetCameraVerticalDistance(short distance, ushort ticks) => Encounter.EncounterCamera.SetVerticalDistance(distance, ticks);
    public uint BodySignalFlags(object identity) => identity switch
    {
        GodotScorpionEncounterActor { State: JonahState jonah } => jonah.SignalFlags,
        GodotScriptActor script => script.ScriptState.BehaviorFlags,
        _ => 0
    };
    public ScorpionLineHit LineToItem(FixedVector3 initialStart, FixedVector3 initialEnd, FixedVector3 start, FixedVector3 end)
    {
        if (BaddyCollisionCheck == 0) SourceDiagnostic("Not detecting baddy polys!");
        int saved = World.CollisionCheckMode;
        try
        {
            World.CollisionCheckMode = 1;
            GodotActorWorldHit? hit = World.Trace(start, end);
            if (hit is null) return new(null, false);
            object? item = ResolveLineItem(hit);
            bool face = item is null;
            return new(item, face);
        }
        finally { World.CollisionCheckMode = saved; }
    }
    public void TryAttachYawRotation(int angle, int rate, uint completionMask) =>
        actor.Procedures.Attach(new ActorYawRotationProcedure(actor.Motion, angle, rate, completionMask));
    public void TryAttachAcceleration(int acceleration, int start, int completionMask) =>
        actor.Procedures.Attach(new ActorAccelerationProcedure(actor.Motion, acceleration, start, unchecked((uint)completionMask)));
    public void TryMoveToPoint(FixedVector3 destination, int speed, int turnRate, int facingTolerance, uint completionMask) =>
        actor.Procedures.AttachMove(new(actor.Motion, destination, speed, turnRate, facingTolerance, completionMask));
    public int PathPointCount { get => path.PathCount; set => path.PathCount = value; }
    public FixedVector3 PathPoint(int index) => path.GetPoint(index);
    public void RunCurrentScript() => actor.RunWaypointScript();
    public bool GetNextWaypoint()
    {
        bool advanced = RequireRoute().Advance();
        Body.CurrentWaypoint = RequireRoute().CurrentNode;
        return advanced;
    }
    public IReadOnlyList<JonahWaypointLink> ReadWaypointLinks(int node, int maximumCount)
    {
        TriggerFile triggers = Encounter.Registry.Triggers;
        IReadOnlyList<ushort> links = MissionRuntime.ReadLinks(triggers.Nodes[node]);
        var result = new List<JonahWaypointLink>(Math.Min(links.Count, maximumCount));
        foreach (ushort link in links.Take(maximumCount))
        {
            TriggerNode linked = triggers.Nodes[link];
            short type = unchecked((short)linked.TypeCode);
            int role = type == 1002 ? System.Buffers.Binary.BinaryPrimitives.ReadInt16LittleEndian(linked.Data.Span[2..]) : 0;
            result.Add(new(link, type, role, 0));
        }
        return result;
    }
    public ScorpionBreakWall? ReadBreakWall(int node)
    {
        TriggerFile triggers = Encounter.Registry.Triggers;
        if ((uint)node >= triggers.Nodes.Count) return null;
        TriggerNode trigger = triggers.Nodes[node];
        if (trigger.TypeCode is not (1002 or 5)) return null;
        TriggerScriptFragment fragment = TriggerPlacement.Read(trigger).ReadScriptAfterAngles(trigger);
        ReadOnlySpan<byte> data = fragment.Data.Span;
        if (data.Length < 8) return null;
        int wordOffset = 0;
        ushort tag = System.Buffers.Binary.BinaryPrimitives.ReadUInt16LittleEndian(data[wordOffset..]);
        int aligned = (wordOffset + 2 + 1) & ~1;
        if (aligned + 4 > data.Length) return null;
        uint checksum = System.Buffers.Binary.BinaryPrimitives.ReadUInt32LittleEndian(data[aligned..]);
        return new(tag, checksum);
    }
    public void ChunkItemByChecksum(uint checksum) => (Encounter.Registry.EnvironmentChunks ?? throw new NotSupportedException(
        "Chunk_ChunkItemByChecksum requires the scene environment-chunk host.")).ChunkEnvironment(checksum);

    private ActorWaypointRoute RequireRoute() => route ??= new(Encounter.Registry.Triggers, Body.CurrentWaypoint, actor.ParseWaypointScript);
    private object? ResolveLineItem(GodotActorWorldHit hit)
    {
        if (hit.Collider is not Node collider) return null;
        foreach (object identity in Encounter.Registry.SourceList(ActorUpdateGroup.Environment).SourceOrder)
        {
            if (identity is not Node3D body) continue;
            if (body == collider || body.IsAncestorOf(collider) || collider.IsAncestorOf(body)) return identity;
        }
        return null;
    }

    public FixedVector3 TailHookPosition() => actor.DynamicHookPosition(new ActorHook(0, 0, 0, 23));
    public ScorpionLaserTrace TraceTailLaser(FixedVector3 start, FixedVector3 end)
    {
        int saved = World.CollisionCheckMode;
        try
        {
            World.CollisionCheckMode = 1;
            GodotActorWorldHit? hit = World.Trace(start, end);
            if (hit is null) return new(null, default);
            if (Owns(hit.Collider, Encounter.Player)) return new(Encounter.Player, hit.Position);
            if (Owns(hit.Collider, actor)) return new(Body, hit.Position);
            return new(ResolveLineItem(hit), hit.Position);
        }
        finally { World.CollisionCheckMode = saved; }
    }
    public bool CheckTailLaserCollision(FixedVector3 start, FixedVector3 end)
    {
        GodotPlayer player = Encounter.Player;
        var body = new ActorLaserBody(player, player.Controller.Position, player.ActorState.MinorRadius, player.ActorState.BodyFlags);
        if (ActorLaserCollision.CheckBodies(start, end, [body], null, 4096, IgnorePlayerSphereRadius()) is not null) return true;
        bool saved = World.LineOfSightCheck;
        World.LineOfSightCheck = true;
        try { return World.TraceEnvironmental(start, end) is not null; }
        finally { World.LineOfSightCheck = saved; }
    }
    public void HitPlayer(ActorHit hit) => Encounter.Player.Combat.Hit(hit);
    public object? RecoverTailLaser() => targets.Brain.LaserEffect.Target as ScorpionTailLaser;
    public object? TryCreateTailLaser() => new ScorpionTailLaser();
    public PlayerKickHandle MakeTailLaserHandle(object? laser) => laser is null ? default : new(laser, 1);
    public void UpdateTailLaser(object? laser, FixedVector3 origin, FixedVector3 end, int struck) { }
    public void TryAttachYawLookAt(int yaw, uint completionMask, int rate, int tolerance) =>
        actor.Procedures.Attach(ActorLookAtProcedure.ForYaw(actor.Motion, yaw, completionMask, rate, tolerance));
    public void TryAttachMonitorAttack(int startFrame, uint hookMask, int frameCount, uint completionMask) =>
        actor.Procedures.Attach(new ActorAttackMonitorProcedure(actor.Motion, new EnvironmentalAttackMonitor(this), startFrame, hookMask, frameCount, completionMask));
    public void OrBodySignalFlags(object body, uint bits)
    {
        if (body is not GodotScorpionEncounterActor { State: JonahState jonah })
            throw new NotSupportedException($"CScorpion signal flag update has no adapter for {body.GetType().Name}.");
        jonah.SignalFlags |= bits;
    }
    public ushort BodyItemFlags(object body) => body switch
    {
        GodotPlayer player => player.ActorState.ItemFlags,
        GodotScorpionEncounterActor encounter => encounter.State.ItemFlags,
        GodotScriptActor script => script.Variables.ItemFlags,
        _ => throw new NotSupportedException($"Source item flags have no adapter for {body.GetType().Name}.")
    };
    public short BodyHealth(object body) => body switch
    {
        GodotPlayer player => player.Combat.State.Health,
        GodotScorpionEncounterActor encounter => encounter.State.Health,
        GodotScriptActor script => script.Variables.Health,
        _ => throw new NotSupportedException($"Source body health has no adapter for {body.GetType().Name}.")
    };
    public void HitBody(object body, ActorHit hit)
    {
        switch (body)
        {
            case GodotPlayer:
                Encounter.Player.Combat.Hit(hit);
                return;
            case GodotScorpionEncounterActor encounter:
                encounter.Hit(hit);
                return;
            case GodotScriptActor script:
                script.Variables.Health = (short)Math.Max(0, script.Variables.Health - hit.Damage);
                return;
            default:
                throw new NotSupportedException($"Source body hit has no adapter for {body.GetType().Name}.");
        }
    }
    public void KnockPlayer(FixedVector3 position) => Encounter.Player.Controller.SetScriptPosition(position);
    public void DestroyEnvironment(object body)
    {
        if (body is not GodotScriptActor script)
            throw new NotSupportedException($"Source environment destruction has no adapter for {body.GetType().Name}.");
        script.Lifecycle.Kill();
    }
    public uint CallJonahRelocate(object jonah) =>
        Encounter.Modules.CallTypedUserFunction<GodotScorpionEncounterActor, uint>("jonah", 2, RequireJonah(jonah));
    public bool CollideTail(object body, FixedVector3 from, FixedVector3 to, int scale, out ScorpionTailContact contact)
    {
        contact = default;
        bool struck = body switch
        {
            GodotPlayer => Encounter.Player.Combat.CollideWithPlayer(from, to, scale, out ActorHook playerHit) && Taken(playerHit, ref contact),
            GodotScorpionEncounterActor encounter => encounter.CollideWithPartBoxes(from, to, scale, out ActorHook hook) && Taken(hook, ref contact),
            _ => false
        };
        return struck;
    }
    public object? LineStrikeItem(object body, FixedVector3 from, FixedVector3 to)
    {
        int saved = World.CollisionCheckMode;
        try
        {
            World.CollisionCheckMode = 1;
            GodotActorWorldHit? hit = World.Trace(from, to);
            if (hit is null) return null;
            if (body is Node node && Owns(hit.Collider, node)) return body;
            return ResolveLineItem(hit);
        }
        finally { World.CollisionCheckMode = saved; }
    }

    private static bool Taken(ActorHook hook, ref ScorpionTailContact contact)
    {
        contact = new(hook.X, hook.Y, hook.Z, unchecked((byte)hook.PartIndex));
        return true;
    }

    private sealed class EnvironmentalAttackMonitor(GodotScorpionAi ai) : IActorAttackMonitorHost
    {
        public int AnimationId => ai.Body.Animation.ClipId;
        public int AnimationFrame => ai.Body.Animation.Frame;
        public int DomeCount => 0;
        public ushort AttackDamage => unchecked((ushort)ai.Body.PushValue);
        public FixedVector3 PlayerPosition => ai.PlayerPosition;
        public short PlayerHealth => ai.Encounter.Player.Combat.State.Health;
        public FixedVector3 GetActorHookPosition(ActorHook hook) => ai.actor.DynamicHookPosition(hook);
        public bool CollideWithPlayer(FixedVector3 from, FixedVector3 to, int scale, out ActorHook hit) =>
            ai.Encounter.Player.Combat.CollideWithPlayer(from, to, scale, out hit);
        public void CreateCombatImpactEffect(FixedVector3 position, int flags) { }
        public void PlayPositionSound(ushort sound, FixedVector3 position, int volume) => ai.PlayPositionSound(sound, position, volume);
        public void HitPlayer(ActorHit hit) => ai.HitPlayer(hit);
        public void Victorious() => ai.PlayPositionSound(0x8024, ai.PlayerPosition, 0);
    }

    private bool IgnorePlayerSphereRadius()
    {
        for (Node? node = actor; node is not null; node = node.GetParent())
            foreach (Node child in node.GetChildren())
                if (child is GodotPlayerCombatRuntime combat) return combat.Session.IgnoreSphereRadius;
        return false;
    }
    private static bool Owns(Node? collider, Node body) =>
        collider is not null && (collider == body || body.IsAncestorOf(collider) || collider.IsAncestorOf(body));
}
