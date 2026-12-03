using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Scorpion;
using OpenSpidey.Core.Animation;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Player;

internal static class ScorpionGetTrappedTests
{
    private static readonly string[] Fields =
    [
        "state", "substate", "counter", "reaction", "segments", "struggle", "trap", "validation", "behavior", "signals",
        "field310", "finished", "frame", "clip", "px", "py", "pz", "bodyFlags", "completion"
    ];

    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(ScorpionGetTrappedTests).Assembly.GetManifestResourceStream(
            "OpenSpidey.Tests.Fixtures.scorpion-get-trapped.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int index = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            var host = new Host(test);
            JsonElement expected = test.GetProperty("expected");
            ScorpionBehavior.GetTrapped(host.State, host, host.Read("elapsed"));
            long[] actual = host.Snapshot(), original = Numbers(expected.GetProperty("snapshot"));
            int mismatch = Enumerable.Range(0, Math.Min(actual.Length, original.Length)).FirstOrDefault(field => actual[field] != original[field], -1);
            string field = (uint)mismatch < (uint)Fields.Length ? Fields[mismatch] : "length";
            assert(actual.SequenceEqual(original),
                $"PC Scorpion GetTrapped case {index}, substate {host.Read("substate")}, field {mismatch} {field}: hang state, hook latch and trap handle match.");
            JsonElement events = expected.GetProperty("events");
            int eventMismatch = Enumerable.Range(0, Math.Min(host.Events.Count, events.GetArrayLength())).FirstOrDefault(
                item => !host.Events[item].SequenceEqual(Numbers(events[item])), -1);
            assert(host.Events.Count == events.GetArrayLength() && eventMismatch == -1,
                $"PC Scorpion GetTrapped case {index}, callback {eventMismatch} of {host.Events.Count}/{events.GetArrayLength()}: message, animation, recovery, sound and burst order match.");
            index++;
        }
        assert(index > 1000, "GetTrapped covers the poll, struggle timer, break-clip burst and unknown substate.");
    }

    private static long[] Numbers(JsonElement values) => values.EnumerateArray().Select(value => value.GetInt64()).ToArray();

    private sealed class Web(int identity)
    {
        public int Identity { get; } = identity;
    }

    private sealed class Host : IScorpionBehaviorHost
    {
        private readonly JsonElement input;
        private readonly Web web = new(4);
        public ScorpionTargetState State { get; }
        public List<long[]> Events { get; } = [];
        public int Read(string name) => unchecked((int)input.GetProperty(name).GetInt64());
        private uint Unsigned(string name) => unchecked((uint)input.GetProperty(name).GetInt64());

        public Host(JsonElement test)
        {
            input = test.GetProperty("input");
            var scorpion = new ScorpionState(0)
            {
                State = Read("state"), Substate = Read("substate"), BodyFlags = unchecked((ushort)Read("bodyFlags")),
                Animation = AnimationPlaybackState.Initial with
                {
                    ClipId = unchecked((ushort)Read("clip")), Frame = unchecked((short)Read("frame")), Finished = unchecked((byte)Read("finished"))
                }
            };
            scorpion.BehaviorFlags = Unsigned("behavior");
            var actor = new ActorProcedureState(new() { Position = new(Read("px"), Read("py"), Read("pz")) })
            { CompletionFlags = Unsigned("completion") };
            var damage = new ScorpionDamageState(scorpion, actor, new())
            {
                SlideUpdates = Read("counter"), ReactionFlags = Unsigned("reaction"), Field310 = Read("field310")
            };
            var brain = new ScorpionBrainState(damage, new())
            {
                SignalFlags = Unsigned("signals"), TrapWebSegments = Read("segments"), TrapStruggleTicks = Read("struggle"),
                TrapWeb = new(Read("trapPointer") != 0 ? web : null, Unsigned("trapValidation"))
            };
            State = new(brain);
        }

        public void TryAttachStateSwitchMessage(int code)
        {
            if (Read("allocAccepted") == 0) { Event(2, 40); return; }
            Event(4, code);
        }
        public void CycleAnimation(ushort clip, sbyte direction) => Event(6, clip, direction);
        public void RunAnimation(ushort clip, int from, int to) => Event(5, clip, from, to);
        public object? RecoverWeb(PlayerKickHandle handle)
        {
            Event(11);
            if (Read("trapValid") == 0)
            {
                State.Brain.TrapWeb = State.Brain.TrapWeb with { Target = null };
                return null;
            }
            return handle.Target;
        }
        public int TrapWebHookCount(object identity)
        {
            if (!ReferenceEquals(identity, web)) throw new InvalidDataException("Hook count is read from the recovered trap web.");
            return Read("hooks");
        }
        public void PlayPositionSound(uint sound, FixedVector3 position, int pitch)
        {
            if (position != State.Brain.Damage.Actor.Body.Position) throw new InvalidDataException("Sound must use the Scorpion position.");
            Event(7, sound, pitch);
        }
        public void BurstWeb(object identity) => Event(12, ((Web)identity).Identity);
        public void SourceDiagnostic(string message) => Event(25, message switch
        {
            "Unknown substate!" => 1,
            _ => throw new InvalidDataException(message)
        });

        public FixedVector3 WaypointPosition(int node) => throw Unused();
        public void RunAppropriateAnimation() => throw Unused();
        public void TryAttachPointLookAt(FixedVector3 point, uint completionMask, int rate, int tolerance) => throw Unused();
        public void AttachSpeech(int bank, int slot) => throw Unused();
        public void StopSpeech() => throw Unused();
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
        public FixedVector3 PlayerPosition => throw Unused();
        public object? MakePlayerHandle() => throw Unused();
        public object? FindJonah() => throw Unused();
        public void TrySendJonahMessage(object jonah, int code) => throw Unused();
        public bool PlayPositionSpeech(int bank, int slot, FixedVector3 position, int priority) => throw Unused();
        public void AttachPlayerSpeech(int bank, int slot) => throw Unused();
        public int PathCheckWithHit(FixedVector3 from, FixedVector3 to, int clearance, out FixedVector3 hit) => throw Unused();
        public void TryAttachPlayerLookAt(uint completionMask, int rate, int tolerance) => throw Unused();
        public void ReportUnknownRecoverySubstate(int substate) => throw Unused();
        public object PlayerIdentity => throw Unused();
        public uint CallJonahDecisionModule(object jonah) => throw Unused();
        public PlayerKickHandle JonahHidingPlace(object jonah) => throw Unused();
        public PlayerKickHandle MakeHandle(object identity) => throw Unused();
        public object? RecoverHandle(ref PlayerKickHandle handle) => throw Unused();
        public object? FirstEnvironment => throw Unused();
        public object? NextEnvironment(object identity) => throw Unused();
        public ushort BodyType(object identity) => throw Unused();
        public FixedVector3 BodyPosition(object identity) => throw Unused();
        public bool LineOfSight(FixedVector3 from, FixedVector3 to, int flags, int argument) => throw Unused();
        public void TryAttachTargetLookAt(object? target, uint completionMask, int rate, int tolerance) => throw Unused();
        public bool PlayerIsCrawling => throw Unused();
        public void DetermineTarget() => throw Unused();
        public FixedVector3 JonahPosition(object jonah) => throw Unused();
        public ushort JonahRadius(object jonah) => throw Unused();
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

        private void Event(int kind, params long[] arguments) => Events.Add([.. new long[] { kind }.Concat(arguments).Concat(Snapshot())]);
        public long[] Snapshot()
        {
            ScorpionBrainState brain = State.Brain;
            ScorpionDamageState damage = brain.Damage;
            ScorpionState body = damage.Body;
            FixedVector3 position = damage.Actor.Body.Position;
            return
            [
                body.State, body.Substate, damage.SlideUpdates, damage.ReactionFlags, brain.TrapWebSegments, brain.TrapStruggleTicks,
                (brain.TrapWeb.Target as Web)?.Identity ?? 0, brain.TrapWeb.Validation, body.BehaviorFlags, brain.SignalFlags, damage.Field310,
                body.Animation.Finished, body.Animation.Frame, body.Animation.ClipId, position.X, position.Y, position.Z,
                body.BodyFlags, damage.Actor.CompletionFlags
            ];
        }
        private static InvalidOperationException Unused() => new("GetTrapped does not use this service.");
    }
}
