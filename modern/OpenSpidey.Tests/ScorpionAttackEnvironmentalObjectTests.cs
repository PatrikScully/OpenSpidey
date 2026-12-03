using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Scorpion;
using OpenSpidey.Core.Animation;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Player;

internal static class ScorpionAttackEnvironmentalObjectTests
{
    private static readonly string[] Fields =
    [
        "state", "substate", "completion", "behavior", "vx", "vy", "vz", "signals", "reaction", "field310", "slide", "attackIndex", "kind",
        "distance", "distClock", "quip", "quipSuppression", "envSuppression", "playerUpdates",
        "obsX", "obsY", "obsZ", "wayX", "wayY", "wayZ", "clip", "frame", "finished", "angleY",
        "target", "targetValidation", "jonah", "jonahSignals",
        "s0", "s0v", "s0s", "s1", "s1v", "s1s", "s2", "s2v", "s2s", "s3", "s3v", "s3s", "s4", "s4v", "s4s",
        "px", "py", "pz"
    ];

    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(ScorpionAttackEnvironmentalObjectTests).Assembly.GetManifestResourceStream(
            "OpenSpidey.Tests.Fixtures.scorpion-attack-environmental-object.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int index = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            var host = new Host(test);
            JsonElement expected = test.GetProperty("expected");
            ScorpionBehavior.AttackEnvironmentalObject(host.State, host, host.Target, host.Read("elapsed"), host.Random);
            long[] actual = host.Snapshot(), original = Numbers(expected.GetProperty("snapshot"));
            int mismatch = Enumerable.Range(0, Math.Min(actual.Length, original.Length)).FirstOrDefault(field => actual[field] != original[field], -1);
            string field = (uint)mismatch < (uint)Fields.Length ? Fields[mismatch] : "length";
            assert(actual.SequenceEqual(original),
                $"PC Scorpion AttackEnvironmentalObject case {index}, substate {host.Read("substate")}, field {mismatch} {field}: {Value(actual, mismatch)} != {Value(original, mismatch)}.");
            JsonElement events = expected.GetProperty("events");
            int eventMismatch = Enumerable.Range(0, Math.Min(host.Events.Count, events.GetArrayLength())).FirstOrDefault(
                item => !host.Events[item].SequenceEqual(Numbers(events[item])), -1);
            assert(host.Events.Count == events.GetArrayLength() && eventMismatch == -1,
                $"PC Scorpion AttackEnvironmentalObject case {index}, callback {eventMismatch} of {host.Events.Count}/{events.GetArrayLength()}.");
            index++;
        }
        assert(index > 40, "AttackEnvironmentalObject covers the swing, the strike slots and the player reaction.");
    }

    private static long[] Numbers(JsonElement values) => values.EnumerateArray().Select(value => value.GetInt64()).ToArray();
    private static string Value(long[] values, int index) => (uint)index < (uint)values.Length ? values[index].ToString() : "missing";

    private sealed class Body(int identity, ushort type, FixedVector3 position, ushort flags, short health)
    {
        public int Identity { get; } = identity;
        public ushort Type { get; } = type;
        public FixedVector3 Position { get; } = position;
        public ushort Flags { get; } = flags;
        public short Health { get; } = health;
        public uint Signals { get; set; }
        public object? Hiding { get; set; }
    }

    private sealed class Host : IScorpionBehaviorHost
    {
        private readonly JsonElement input;
        private readonly Body player;
        private readonly Body jonah;
        private readonly Body env;
        private readonly Body env2;
        private readonly FixedVector3[] trail = new FixedVector3[6];
        private int rolls;
        public ScorpionTargetState State { get; }
        public object Target { get; }
        public List<long[]> Events { get; } = [];
        public int Read(string name) => unchecked((int)input.GetProperty(name).GetInt64());
        private uint Unsigned(string name) => unchecked((uint)input.GetProperty(name).GetInt64());

        public Host(JsonElement test)
        {
            input = test.GetProperty("input");
            player = new(1, 50, new(Read("playerX"), Read("playerY"), Read("playerZ")), unchecked((ushort)Read("playerFlags")), 100);
            jonah = new(2, 316, new(Read("jonahX"), Read("jonahY"), Read("jonahZ")), unchecked((ushort)Read("jonahFlags")), (short)Read("jonahHealth"))
            { Signals = Unsigned("jonahSignals") };
            env = new(3, 401, new(Read("envX"), Read("envY"), Read("envZ")), unchecked((ushort)Read("envFlags")), 20);
            env2 = new(4, 401, new(Read("env2X"), Read("env2Y"), Read("env2Z")), unchecked((ushort)Read("env2Flags")), 20);
            if (Read("hiding") != 0) jonah.Hiding = env;
            for (int sample = 0; sample < trail.Length; sample++)
                trail[sample] = new(Read("trailX") + (sample * 4096), Read("trailY"), Read("trailZ"));
            var scorpion = new ScorpionState(0)
            {
                State = Read("state"), Substate = Read("substate"), SurfaceClearance = (short)Read("clearance"), PushValue = Read("push"),
                Animation = AnimationPlaybackState.Initial with
                {
                    ClipId = unchecked((ushort)Read("clip")), Frame = (short)Read("frame"), Finished = unchecked((byte)Read("finished"))
                }
            };
            typeof(ScorpionEncounterBodyState).GetProperty(nameof(ScorpionEncounterBodyState.MovementAnimations))!
                .SetValue(scorpion, Unsigned("movement"));
            for (int sample = 0; sample < 6; sample++)
                scorpion.TailNodes[2 + (4 * sample)] = new(Read("nodeX") + (sample * 4096), Read("nodeY"), Read("nodeZ"));
            var actor = new ActorProcedureState(new()
            {
                Position = new(Read("px"), Read("py"), Read("pz")), Velocity = new(Read("vx"), Read("vy"), Read("vz")),
                Angles = new(0, (short)Read("angleY"), 0)
            }) { CompletionFlags = Unsigned("completion") };
            object? initialTarget = BodyFor(Read("targetId"));
            var damage = new ScorpionDamageState(scorpion, actor, new())
            {
                Field310 = Read("field310"), ReactionFlags = Unsigned("reaction"), SlideUpdates = Read("slide"), TargetKind = Read("kind"),
                CachedPlayerDistance = Read("distance"), DistanceSampleClock = Read("distClock"), FireQuipSuppressionUpdates = Read("quipSuppression"),
                PlayerTargetUpdates = Read("playerUpdates"), CachedJonah = Read("cachedJonah") != 0 ? jonah : null,
                CurrentTargetHandle = new ScorpionTargetHandle(new(initialTarget, Unsigned("targetValidation")))
            };
            scorpion.BehaviorFlags = Unsigned("behavior");
            var brain = new ScorpionBrainState(damage, new())
            {
                SignalFlags = Unsigned("signals"), LastEnvironmentQuip = Read("quip"),
                EnvironmentalTargetSuppressionUpdates = Read("envSuppression"), EnvironmentAttackIndex = Read("attackIndex"),
                ObstaclePosition = new(Read("obsX"), Read("obsY"), Read("obsZ")), ObstacleWaypoint = new(Read("wayX"), Read("wayY"), Read("wayZ"))
            };
            for (int slot = 0; slot < brain.EnvironmentStrikes.Length; slot++)
            {
                int identity = Read($"s{slot}");
                brain.EnvironmentStrikes[slot].Target = new(identity == 0 ? null : BodyFor(identity), identity == 0 ? 0u : 0x1111);
                brain.EnvironmentStrikes[slot].Status = Read($"s{slot}s");
            }
            State = new(brain);
            Target = BodyFor(Read("targetId")) ?? player;
        }

        public int Random(int bound)
        {
            int result = rolls < 4 ? Read($"rand{rolls}") : 0;
            rolls++;
            Event(1, bound, result);
            return result;
        }

        public object PlayerIdentity => player;
        public FixedVector3 PlayerPosition => player.Position;
        public int AttackClock => Read("attackClock");
        public object? PlayerHeldItemIdentity => Read("held") != 0 ? env : null;
        public Memory<FixedVector3> TailTrail => trail;
        public object? FindJonah() => Read("hasJonah") != 0 ? jonah : null;
        public object? FirstEnvironment => Read("envCount") > 0 ? env : null;
        public object? NextEnvironment(object identity) => ReferenceEquals(identity, env) && Read("envCount") > 1 ? env2 : null;
        public ushort BodyType(object identity) => ((Body)identity).Type;
        public FixedVector3 BodyPosition(object identity) => ((Body)identity).Position;
        public ushort BodyItemFlags(object identity) => ((Body)identity).Flags;
        public short BodyHealth(object identity) => ((Body)identity).Health;
        public void OrBodySignalFlags(object identity, uint bits) => ((Body)identity).Signals |= bits;
        public uint BodySignalFlags(object identity) => ((Body)identity).Signals;
        public PlayerKickHandle JonahHidingPlace(object identity) => new(((Body)identity).Hiding, 1);
        public PlayerKickHandle MakeHandle(object identity)
        {
            Event(30, ((Body)identity).Identity);
            return new(identity, 0x9999);
        }
        public object? RecoverHandle(ref PlayerKickHandle handle)
        {
            Event(11, handle.Target is Body body ? body.Identity : 0);
            return handle.Target;
        }
        public bool LineOfSight(FixedVector3 from, FixedVector3 to, int flags, int argument)
        {
            Event(27, from.X, from.Y, from.Z, to.X, to.Y, to.Z, flags, argument);
            return Read("los") != 0;
        }
        public bool CollideTail(object body, FixedVector3 from, FixedVector3 to, int scale, out ScorpionTailContact contact)
        {
            Event(41, ((Body)body).Identity, from.X, from.Y, from.Z, to.X, to.Y, to.Z, scale);
            contact = new((short)Read("collideX"), (short)Read("collideY"), (short)Read("collideZ"), unchecked((byte)Read("collidePart")));
            return Read("collide") != 0;
        }
        public object? LineStrikeItem(object body, FixedVector3 from, FixedVector3 to)
        {
            Event(43, ((Body)body).Identity, from.X, from.Y, from.Z, to.X, to.Y, to.Z, Read("lineItem"));
            return BodyFor(Read("lineItem"));
        }
        public void KnockPlayer(FixedVector3 position) => Event(45, 1, position.X, position.Y, position.Z, 0);
        public void HitBody(object body, ActorHit hit) =>
            Event(47, ((Body)body).Identity, hit.Flags, hit.Flags == 15 ? hit.PartIndex : 0, hit.AttackKind, hit.Damage, hit.Direction.X, hit.Direction.Y, hit.Direction.Z);
        public void DestroyEnvironment(object body) => Event(48, ((Body)body).Identity);
        public uint CallJonahRelocate(object identity)
        {
            Event(46, 2, ((Body)identity).Identity);
            return 0;
        }
        public void RunAnimation(ushort clip, int from, int to)
        {
            Event(5, clip, from, to);
            State.Brain.Body.Animation = State.Brain.Body.Animation with { ClipId = clip, Frame = (short)from, Finished = 0 };
        }
        public void CycleAnimation(ushort clip, sbyte direction)
        {
            Event(6, clip, direction);
            AnimationPlaybackState animation = State.Brain.Body.Animation;
            if (animation.ClipId != clip) animation = animation with { ClipId = clip, Frame = 0 };
            State.Brain.Body.Animation = animation with { Finished = 0 };
        }
        public void RunAppropriateAnimation() => Event(13);
        public bool PlayPositionSpeech(int bank, int slot, FixedVector3 position, int priority)
        {
            Event(8, bank, slot, position.X, position.Y, position.Z, priority);
            return Read("speechOk") != 0;
        }
        public void AttachSpeech(int bank, int slot) => Event(9, bank, slot);
        public void PlayPositionSound(uint sound, FixedVector3 position, int pitch) => Event(7, sound, pitch, position.X, position.Y, position.Z);
        public void TryAttachYawLookAt(int yaw, uint completionMask, int rate, int tolerance)
        {
            if (Read("alloc") == 0) { Event(2, 64); return; }
            Event(31, yaw, completionMask, rate, tolerance);
        }
        public void TryAttachTargetLookAt(object? target, uint completionMask, int rate, int tolerance)
        {
            if (Read("alloc") == 0) { Event(2, 64); return; }
            Event(3, target is Body body ? body.Identity : 0, 0, completionMask, rate, tolerance);
        }
        public void TryAttachMonitorAttack(int startFrame, uint hookMask, int frameCount, uint completionMask)
        {
            if (Read("alloc") == 0) { Event(2, 56); return; }
            Event(32, startFrame, hookMask, frameCount, completionMask);
        }
        public void DetermineTarget() => Event(26);
        public void SourceDiagnostic(string message)
        {
            int id = message switch
            {
                "Unknown substate!" => 1, "No target mode!" => 10,
                "Just how in the name of Jeezus did zis happen?" => 11, "Unknown object type in MonitorTail( )." => 12,
                _ => 99
            };
            Event(25, id);
        }

        public FixedVector3 WaypointPosition(int node) => throw Unused();
        public void TryAttachPointLookAt(FixedVector3 point, uint completionMask, int rate, int tolerance) => throw Unused();
        public void TryAttachStateSwitchMessage(int code) => throw Unused();
        public void StopSpeech() => throw Unused();
        public object? RecoverWeb(PlayerKickHandle handle) => throw Unused();
        public void BurstWeb(object web) => throw Unused();
        public int TrapWebHookCount(object web) => throw Unused();
        public void SuppressPlayerInput(int ticks) => throw Unused();
        public void SendPulse(ushort node) => throw Unused();
        public bool HasCamera => throw Unused();
        public short CameraAngle => throw Unused();
        public void SetCameraMode(int mode) => throw Unused();
        public void TrackScorpionPositionAndOrientation(ScorpionState scorpion) => throw Unused();
        public void SetCameraAngle(short angle, ushort ticks) => throw Unused();
        public void SetCameraXOffset(short offset, ushort ticks) => throw Unused();
        public void SetCameraYOffset(short offset, ushort ticks) => throw Unused();
        public void SetCameraZOffset(short offset, ushort ticks) => throw Unused();
        public void SetCameraHorizontalDistance(ushort distance, ushort ticks) => throw Unused();
        public void SetCameraVerticalDistance(short distance, ushort ticks) => throw Unused();
        public int BaddyCollisionCheck { get => throw Unused(); set => throw Unused(); }
        public void DoPhysics(int limitElapsed) => throw Unused();
        public ScorpionLineHit LineToItem(FixedVector3 initialStart, FixedVector3 initialEnd, FixedVector3 start, FixedVector3 end) => throw Unused();
        public void TryAttachYawRotation(int angle, int rate, uint completionMask) => throw Unused();
        public void TryAttachAcceleration(int acceleration, int start, int completionMask) => throw Unused();
        public void TryMoveToPoint(FixedVector3 destination, int speed, int turnRate, int facingTolerance, uint completionMask) => throw Unused();
        public int PathPointCount { get => throw Unused(); set => throw Unused(); }
        public FixedVector3 PathPoint(int index) => throw Unused();
        public void RunCurrentScript() => throw Unused();
        public bool GetNextWaypoint() => throw Unused();
        public IReadOnlyList<JonahWaypointLink> ReadWaypointLinks(int node, int maximumCount) => throw Unused();
        public ScorpionBreakWall? ReadBreakWall(int node) => throw Unused();
        public void ChunkItemByChecksum(uint checksum) => throw Unused();
        public int Difficulty => throw Unused();
        public uint PlayerFlags => throw Unused();
        public object? MakePlayerHandle() => throw Unused();
        public void TrySendJonahMessage(object identity, int code) => throw Unused();
        public void AttachPlayerSpeech(int bank, int slot) => throw Unused();
        public int PathCheckWithHit(FixedVector3 from, FixedVector3 to, int clearance, out FixedVector3 hit) { hit = default; throw Unused(); }
        public void TryAttachPlayerLookAt(uint completionMask, int rate, int tolerance) => throw Unused();
        public void ReportUnknownRecoverySubstate(int substate) => throw Unused();
        public uint CallJonahDecisionModule(object identity) => throw Unused();
        public bool PlayerIsCrawling => throw Unused();
        public FixedVector3 JonahPosition(object identity) => throw Unused();
        public ushort JonahRadius(object identity) => throw Unused();
        public void StorePathDestination(FixedVector3 point) => throw Unused();
        public int GroundHeight(FixedVector3 position, int above, int below, int flags) => throw Unused();
        public FixedVector3 TailHookPosition() => throw Unused();
        public ScorpionLaserTrace TraceTailLaser(FixedVector3 start, FixedVector3 end) => throw Unused();
        public bool CheckTailLaserCollision(FixedVector3 start, FixedVector3 end) => throw Unused();
        public void HitPlayer(ActorHit hit) => throw Unused();
        public object? RecoverTailLaser() => throw Unused();
        public object? TryCreateTailLaser() => throw Unused();
        public PlayerKickHandle MakeTailLaserHandle(object? laser) => throw Unused();
        public void UpdateTailLaser(object? laser, FixedVector3 origin, FixedVector3 end, int struck) => throw Unused();

        private object? BodyFor(int identity) => identity switch { 1 => player, 2 => jonah, 3 => env, 4 => env2, _ => null };
        private static InvalidOperationException Unused() => new("Unused environmental-attack service.");
        private void Event(int kind, params long[] arguments) => Events.Add([.. new long[] { kind }.Concat(arguments).Concat(Snapshot())]);
        public long[] Snapshot()
        {
            ScorpionBrainState brain = State.Brain;
            ScorpionDamageState damage = brain.Damage;
            ScorpionState body = damage.Body;
            FixedVector3 velocity = damage.Actor.Body.Velocity, position = damage.Actor.Body.Position;
            PlayerKickHandle target = ((ScorpionTargetHandle)damage.CurrentTargetHandle!).Value;
            long Slot(int index) => brain.EnvironmentStrikes[index].Target.Target is Body owner ? owner.Identity : 0;
            uint SlotValidation(int index) => brain.EnvironmentStrikes[index].Target.Validation;
            int SlotStatus(int index) => brain.EnvironmentStrikes[index].Status;
            return
            [
                body.State, body.Substate, damage.Actor.CompletionFlags, body.BehaviorFlags, velocity.X, velocity.Y, velocity.Z,
                brain.SignalFlags, damage.ReactionFlags, damage.Field310, damage.SlideUpdates, brain.EnvironmentAttackIndex, damage.TargetKind,
                damage.CachedPlayerDistance, damage.DistanceSampleClock, brain.LastEnvironmentQuip, damage.FireQuipSuppressionUpdates,
                brain.EnvironmentalTargetSuppressionUpdates, damage.PlayerTargetUpdates,
                brain.ObstaclePosition.X, brain.ObstaclePosition.Y, brain.ObstaclePosition.Z,
                brain.ObstacleWaypoint.X, brain.ObstacleWaypoint.Y, brain.ObstacleWaypoint.Z,
                body.Animation.ClipId, body.Animation.Frame, body.Animation.Finished, damage.Actor.Body.Angles.Y,
                target.Target is Body current ? current.Identity : 0, target.Validation, ReferenceEquals(damage.CachedJonah, jonah) ? 2 : 0, jonah.Signals,
                Slot(0), SlotValidation(0), SlotStatus(0), Slot(1), SlotValidation(1), SlotStatus(1), Slot(2), SlotValidation(2), SlotStatus(2),
                Slot(3), SlotValidation(3), SlotStatus(3), Slot(4), SlotValidation(4), SlotStatus(4),
                position.X, position.Y, position.Z
            ];
        }
    }
}
