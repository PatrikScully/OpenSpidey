using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Scorpion;
using OpenSpidey.Core.Animation;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Player;

internal static class ScorpionFireTailLaserTests
{
    private static readonly string[] Fields =
    [
        "state", "substate", "completion", "behavior", "vx", "vy", "vz", "sweep", "baseX", "baseY", "baseZ", "stepX", "stepY", "stepZ",
        "updates", "kind", "jonah", "target", "targetValidation", "laser", "laserValidation", "life",
        "c0", "c1", "c2", "c3", "c4", "c5", "c6", "c7", "c8", "c9", "c10", "c11"
    ];

    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(ScorpionFireTailLaserTests).Assembly.GetManifestResourceStream(
            "OpenSpidey.Tests.Fixtures.scorpion-fire-tail-laser.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int index = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            var host = new Host(test);
            JsonElement expected = test.GetProperty("expected");
            ScorpionBehavior.FireTailLaser(host.State, host, host.Random);
            long[] actual = host.Snapshot(), original = Numbers(expected.GetProperty("snapshot"));
            int mismatch = Enumerable.Range(0, Math.Min(actual.Length, original.Length)).FirstOrDefault(field => actual[field] != original[field], -1);
            string field = (uint)mismatch < (uint)Fields.Length ? Fields[mismatch] : "length";
            assert(actual.SequenceEqual(original),
                $"PC Scorpion FireTailLaser case {index}, substate {host.Read("substate")}, field {mismatch} {field}: {Value(actual, mismatch)} != {Value(original, mismatch)}.");
            JsonElement events = expected.GetProperty("events");
            int eventMismatch = Enumerable.Range(0, Math.Min(host.Events.Count, events.GetArrayLength())).FirstOrDefault(
                item => !host.Events[item].SequenceEqual(Numbers(events[item])), -1);
            assert(host.Events.Count == events.GetArrayLength() && eventMismatch == -1,
                $"PC Scorpion FireTailLaser case {index}, callback {eventMismatch} of {host.Events.Count}/{events.GetArrayLength()}: aim, sweep, hit and beam order match.");
            index++;
        }
        assert(index > 500, "FireTailLaser covers the aim, the 61-frame sweep, the player hit and the beam handle.");
    }

    private static long[] Numbers(JsonElement values) => values.EnumerateArray().Select(value => value.GetInt64()).ToArray();
    private static string Value(long[] values, int index) => (uint)index < (uint)values.Length ? values[index].ToString() : "missing";

    private sealed class Body(int identity, FixedVector3 position)
    {
        public int Identity { get; } = identity;
        public FixedVector3 Position { get; } = position;
    }

    private sealed class Host : IScorpionBehaviorHost
    {
        private readonly JsonElement input;
        private readonly Body player;
        private readonly Body jonah = new(2, default);
        private ScorpionTailLaser? laser;
        public ScorpionTargetState State { get; }
        public List<long[]> Events { get; } = [];
        public int Read(string name) => unchecked((int)input.GetProperty(name).GetInt64());
        private uint Unsigned(string name) => unchecked((uint)input.GetProperty(name).GetInt64());

        public Host(JsonElement test)
        {
            input = test.GetProperty("input");
            player = new(1, new(Read("playerX"), Read("playerY"), Read("playerZ")));
            if (Read("laserPointer") != 0)
            {
                laser = new() { Lifetime = Read("beamLife") };
                for (int index = 0; index < laser.Color.Length; index++) laser.Color[index] = unchecked((byte)Read($"c{index}"));
            }
            var scorpion = new ScorpionState(0)
            {
                State = Read("state"), Substate = Read("substate"),
                Animation = AnimationPlaybackState.Initial with { Finished = unchecked((byte)Read("finished")) }
            };
            scorpion.BehaviorFlags = Unsigned("behavior");
            var actor = new ActorProcedureState(new()
            {
                Position = new(Read("px"), Read("py"), Read("pz")), Velocity = new(Read("vx"), Read("vy"), Read("vz")),
                Angles = new(0, unchecked((short)Read("angleY")), 0)
            }) { CompletionFlags = Unsigned("completion") };
            var damage = new ScorpionDamageState(scorpion, actor, new())
            {
                CachedJonah = Read("cachedJonah") != 0 ? jonah : null, TargetKind = Read("kind"),
                PlayerTargetUpdates = Read("updates"), FireQuipSuppressionUpdates = Read("quip"),
                CurrentTargetHandle = new ScorpionTargetHandle(new(Read("targetPointer") != 0 ? jonah : null, Unsigned("targetValidation")))
            };
            var brain = new ScorpionBrainState(damage, new())
            {
                LaserSweep = Read("sweep"), LaserBase = new(Read("baseX"), Read("baseY"), Read("baseZ")),
                LaserStep = new(Read("stepX"), Read("stepY"), Read("stepZ")),
                LaserEffect = new(laser, Unsigned("laserValidation"))
            };
            State = new(brain);
        }

        public int Random(int bound)
        {
            Event(1, bound, Read("roll"));
            return Read("roll");
        }
        public void TryAttachTargetLookAt(object? target, uint completionMask, int rate, int tolerance)
        {
            if (Read("lookAlloc") == 0) { Event(2, 64); return; }
            Event(3, ReferenceEquals(target, player) ? 1 : 0, 0, 0, 0, 0, completionMask, rate, tolerance);
        }
        public void RunAnimation(ushort clip, int from, int to) => Event(5, clip, from, to);
        public void CycleAnimation(ushort clip, sbyte direction) => Event(6, clip, direction);
        public bool PlayPositionSpeech(int bank, int slot, FixedVector3 position, int priority)
        {
            if (position != State.Brain.Damage.Actor.Body.Position) throw new InvalidDataException("Speech uses the Scorpion position.");
            Event(8, bank, slot, priority);
            return true;
        }
        public int GroundHeight(FixedVector3 position, int above, int below, int flags)
        {
            Event(40, position.X, position.Y, position.Z, above, below, flags);
            return Read("groundY");
        }
        public FixedVector3 TailHookPosition()
        {
            Event(41);
            return new(Read("hookX"), Read("hookY"), Read("hookZ"));
        }
        public ScorpionLaserTrace TraceTailLaser(FixedVector3 start, FixedVector3 end)
        {
            Event(29, start.X, start.Y, start.Z, end.X, end.Y, end.Z);
            object? item = Read("lineItem") switch { 1 => player, 2 => jonah, 5 => State.Brain.Body, _ => null };
            return new(item, new(Read("lineX"), Read("lineY"), Read("lineZ")));
        }
        public bool CheckTailLaserCollision(FixedVector3 start, FixedVector3 end)
        {
            Event(43, start.X, start.Y, start.Z, end.X, end.Y, end.Z);
            return Read("hitsPlayer") != 0;
        }
        public void HitPlayer(ActorHit hit) => Event(44, hit.Flags, hit.AttackKind, hit.Damage, hit.Direction.X, hit.Direction.Y, hit.Direction.Z);
        public object? FindJonah() => Read("hasJonah") != 0 ? jonah : null;
        public PlayerKickHandle MakeHandle(object identity)
        {
            Event(30, ReferenceEquals(identity, jonah) ? 2 : 9);
            return new(identity, 0x9999);
        }
        public object? RecoverTailLaser()
        {
            Event(11);
            if (Read("laserValid") == 0)
            {
                State.Brain.LaserEffect = State.Brain.LaserEffect with { Target = null };
                return null;
            }
            return State.Brain.LaserEffect.Target;
        }
        public object? TryCreateTailLaser()
        {
            if (Read("laserAlloc") == 0) { Event(2, 100); return null; }
            Event(39);
            return laser ??= new ScorpionTailLaser();
        }
        public PlayerKickHandle MakeTailLaserHandle(object? created)
        {
            Event(30, created is null ? 0 : 6);
            return created is null ? default : new(created, 0x9999);
        }
        public void PlayPositionSound(uint sound, FixedVector3 position, int pitch)
        {
            if (position != State.Brain.Damage.Actor.Body.Position) throw new InvalidDataException("Sound uses the Scorpion position.");
            Event(7, sound, pitch);
        }
        public void UpdateTailLaser(object? created, FixedVector3 origin, FixedVector3 end, int struck) =>
            Event(42, created is null ? 0 : 6, origin.X, origin.Y, origin.Z, end.X, end.Y, end.Z, struck);
        public Memory<FixedVector3> TailTrail => throw Unused();
        public void TryAttachYawLookAt(int yaw, uint completionMask, int rate, int tolerance) => throw Unused();
        public void TryAttachMonitorAttack(int startFrame, uint hookMask, int frameCount, uint completionMask) => throw Unused();
        public void OrBodySignalFlags(object body, uint bits) => throw Unused();
        public ushort BodyItemFlags(object body) => throw Unused();
        public short BodyHealth(object body) => throw Unused();
        public void HitBody(object body, ActorHit hit) => throw Unused();
        public void KnockPlayer(FixedVector3 position) => throw Unused();
        public object? PlayerHeldItemIdentity => throw Unused();
        public void DestroyEnvironment(object body) => throw Unused();
        public uint CallJonahRelocate(object jonah) => throw Unused();
        public bool CollideTail(object body, FixedVector3 from, FixedVector3 to, int scale, out ScorpionTailContact contact)
        { contact = default; throw Unused(); }
        public object? LineStrikeItem(object body, FixedVector3 from, FixedVector3 to) => throw Unused();

        public FixedVector3 WaypointPosition(int node) => throw Unused();
        public void RunAppropriateAnimation() => throw Unused();
        public void TryAttachPointLookAt(FixedVector3 point, uint completionMask, int rate, int tolerance) => throw Unused();
        public void TryAttachStateSwitchMessage(int code) => throw Unused();
        public void AttachSpeech(int bank, int slot) => throw Unused();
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
        public int AttackClock => throw Unused();
        public int BaddyCollisionCheck { get => throw Unused(); set => throw Unused(); }
        public uint BodySignalFlags(object body) => throw Unused();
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
        public FixedVector3 PlayerPosition => player.Position;
        public object? MakePlayerHandle() => throw Unused();
        public void TrySendJonahMessage(object identity, int code) => throw Unused();
        public void AttachPlayerSpeech(int bank, int slot) => throw Unused();
        public int PathCheckWithHit(FixedVector3 from, FixedVector3 to, int clearance, out FixedVector3 hit) => throw Unused();
        public void TryAttachPlayerLookAt(uint completionMask, int rate, int tolerance) => throw Unused();
        public void ReportUnknownRecoverySubstate(int substate) => throw Unused();
        public object PlayerIdentity => player;
        public uint CallJonahDecisionModule(object identity) => throw Unused();
        public PlayerKickHandle JonahHidingPlace(object identity) => throw Unused();
        public object? RecoverHandle(ref PlayerKickHandle handle) => throw Unused();
        public object? FirstEnvironment => throw Unused();
        public object? NextEnvironment(object identity) => throw Unused();
        public ushort BodyType(object identity) => throw Unused();
        public FixedVector3 BodyPosition(object identity) => throw Unused();
        public bool LineOfSight(FixedVector3 from, FixedVector3 to, int flags, int argument) => throw Unused();
        public bool PlayerIsCrawling => Read("crawling") != 0;
        public void DetermineTarget() => throw Unused();
        public FixedVector3 JonahPosition(object identity) => throw Unused();
        public ushort JonahRadius(object identity) => throw Unused();
        public void StorePathDestination(FixedVector3 point) => throw Unused();
        public void SourceDiagnostic(string message) => throw Unused();

        private void Event(int kind, params long[] arguments) => Events.Add([.. new long[] { kind }.Concat(arguments).Concat(Snapshot())]);
        public long[] Snapshot()
        {
            ScorpionBrainState brain = State.Brain;
            ScorpionDamageState damage = brain.Damage;
            ScorpionState body = damage.Body;
            FixedVector3 velocity = damage.Actor.Body.Velocity;
            PlayerKickHandle target = ((ScorpionTargetHandle)damage.CurrentTargetHandle!).Value;
            ScorpionTailLaser? beam = brain.LaserEffect.Target as ScorpionTailLaser;
            long[] values =
            [
                body.State, body.Substate, damage.Actor.CompletionFlags, body.BehaviorFlags, velocity.X, velocity.Y, velocity.Z,
                brain.LaserSweep, brain.LaserBase.X, brain.LaserBase.Y, brain.LaserBase.Z, brain.LaserStep.X, brain.LaserStep.Y, brain.LaserStep.Z,
                damage.PlayerTargetUpdates, damage.TargetKind, ReferenceEquals(damage.CachedJonah, jonah) ? 2 : 0,
                ReferenceEquals(target.Target, jonah) ? 2 : 0, target.Validation, beam is null ? 0 : 6, brain.LaserEffect.Validation, beam?.Lifetime ?? 0
            ];
            return [.. values, .. Enumerable.Range(0, 12).Select(index => (long)(beam?.Color[index] ?? 0))];
        }
        private static InvalidOperationException Unused() => new("FireTailLaser does not use this service.");
    }
}
