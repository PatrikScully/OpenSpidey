using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.LizMan;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

/// <summary>CLizMan trap, yank, whip, tug and web-message leaves recovered from SpideyPC.</summary>
internal static class LizManWebTests
{
    public static void Run(Action<bool, string> assert)
    {
        TrapBurst(assert);
        TrapRelease(assert);
        YankLanding(assert);
        YankClearLaunch(assert);
        WhipAlongPath(assert);
        MessageTrapBurst(assert);
        MessageYankClear(assert);
        BrainDispatch(assert);
        Backpedal(assert);
        Replay(assert);
    }

    private static void Backpedal(Action<bool, string> assert)
    {
        var state = Fresh(9);
        var host = new Host(state);
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        LizManFight.Backpedal(state, host);
        assert(state.Substate == 1 && host.Animation == 0xC,
            "BackpedalPlease plays anim 0xC and starts the retreat step.");
        LizManAnimationFollowOn.PendingAnimation = 12;
        LizManFight.Backpedal(state, host);
        assert(state.State == 25 && state.Substate == 0,
            "BackpedalPlease returns to the fight probe once the follow-on fires.");
    }

    private static void TrapBurst(Action<bool, string> assert)
    {
        var state = Fresh(14);
        var host = new Host(state) { TrapStrands = 4 };
        var ownership = new LizManAttackOwnership { GlobalLizMan = host.AttackIdentity };
        state.Field39C = 1;
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        LizManWeb.GetTrapped(state, ownership, host);
        assert(state.Substate == 1 && host.Animation == 0x12 && ownership.GlobalLizMan is null && host.SwitchMessage == 14,
            "GetTrapped substate 0 warns, clears ownership and plays anim 0x12.");
        LizManAnimationFollowOn.PendingAnimation = 18;
        LizManWeb.GetTrapped(state, ownership, host);
        assert(state.Substate == 2 && state.Field1F8 == 5 && state.Field378 == 0,
            "GetTrapped waits for follow-on before polling the trap web.");
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        for (int i = 0; i < 5; i++) LizManWeb.GetTrapped(state, ownership, host);
        assert(state.Substate == 2 && state.Field378 == 4 && state.Field1F8 == 5,
            "GetTrapped latches strand growth and refreshes the poll timer.");
        host.TrapStrands = 4;
        for (int i = 0; i < 5; i++) LizManWeb.GetTrapped(state, ownership, host);
        assert(state.Substate == 3, "GetTrapped advances once strand count stabilizes.");
        LizManWeb.GetTrapped(state, ownership, host);
        assert(state.State == 25 && state.Substate == 0 && host.BurstTrap,
            "GetTrapped bursts the trap web and returns to the fight probe.");
    }

    private static void TrapRelease(Action<bool, string> assert)
    {
        var state = Fresh(14);
        state.Substate = 2;
        state.Field1F8 = 1;
        state.Field378 = 0;
        var host = new Host(state) { TrapStrands = null };
        LizManWeb.GetTrapped(state, new LizManAttackOwnership(), host);
        assert(state.Substate == 3, "Missing trap web ends the struggle wait.");
    }

    private static void YankLanding(Action<bool, string> assert)
    {
        var state = Fresh(10);
        state.Health = 40;
        state.Field1F8 = 0;
        var host = new Host(state) { HeightResult = 0 };
        LizManWeb.GetYanked(state, new LizManAttackOwnership(), host);
        assert(state.Substate == 1 && host.Animation == 0x14 && host.SwitchMessage == 19,
            "GetYanked entry plays anim 0x14 and arms message 19.");
        LizManWeb.GetYanked(state, new LizManAttackOwnership(), host);
        assert(state.State == 11 && state.Substate == 2 && host.Animation == 0xE,
            "Zero yank duration lands into state 11 recovery.");
    }

    private static void YankClearLaunch(Action<bool, string> assert)
    {
        var state = Fresh(3);
        state.Health = 80;
        var host = new TugHost(state) { PathCode = 0 };
        bool ok = LizManWebTug.TugImpulse(state, host.Actor, new(100, 0, 0), null, host);
        assert(ok && state.State == 10 && state.Substate == 0 && state.Field1F8 == 666 && state.Health == 30,
            "Clear TugImpulse launches GetYanked with Field1F8=666 and subtracts 50 health.");
    }

    private static void WhipAlongPath(Action<bool, string> assert)
    {
        var state = Fresh(3);
        state.Health = 90;
        var host = new TugHost(state);
        var path = Enumerable.Range(0, 8).Select(i => new FixedVector3(i * 1000, 200, 0)).ToArray();
        bool ok = LizManWebTug.TugImpulse(state, host.Actor, new(100, 0, 0), path, host);
        assert(ok && state.State == 12 && state.Health == 40 && host.ThrowPoints is { Count: 8 },
            "Path TugImpulse enters GetWhipped and replaces throw points.");
        var webHost = new Host(state) { HeightResult = 0 };
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        LizManWeb.GetWhipped(state, webHost);
        assert(state.Substate >= 1, "GetWhipped begins dragging along the throw path.");
    }

    private static void MessageTrapBurst(Action<bool, string> assert)
    {
        var state = Fresh(3);
        state.BehaviorFlags = 0;
        var host = new Host(state) { TrapStrands = 2 };
        var queue = new ThugMessageQueue();
        queue.Enqueue(new ThugMessage(0xE));
        LizManMessages.Process(state, queue, host);
        assert(host.BurstTrap && state.State == 3, "Message 0xE bursts the trap web when BehaviorFlags bit 0x40 is clear.");
    }

    private static void MessageYankClear(Action<bool, string> assert)
    {
        var state = Fresh(10);
        state.Field33C = 5;
        state.BehaviorFlags = 0x20;
        var host = new Host(state);
        host.Body.Angles = host.Body.Angles with { X = 40 };
        host.Body.Position = new(0, 1000, 0);
        var queue = new ThugMessageQueue();
        queue.Enqueue(new ThugMessage(0x13));
        LizManMessages.Process(state, queue, host);
        assert(host.Body.Angles.X == 0 && state.Field33C == 0 && (state.BehaviorFlags & 0x20) == 0 &&
            host.Body.Position.Y == unchecked(1000 + 6144 * 5),
            "Message 0x13 clears yank bob pitch/height and BehaviorFlags bit 0x20.");
    }

    private static void BrainDispatch(Action<bool, string> assert)
    {
        var state = Fresh(14);
        var host = new Host(state);
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        var brain = new LizManBrain(state, new LizManStateFlags(), new LizManAttackOwnership(), host);
        brain.Advance();
        assert(state.State == 14 && state.Substate == 1 && (state.CombatFlags & 0x20) != 0,
            "CLizMan::AI state 14 runs GetTrapped instead of throwing.");
        state = Fresh(10);
        state.Health = 30;
        host = new Host(state);
        brain = new LizManBrain(state, new LizManStateFlags(), new LizManAttackOwnership(), host);
        brain.Advance();
        assert(state.State == 10 && state.Substate == 1,
            "CLizMan::AI state 10 runs GetYankedBySpidey instead of throwing.");
    }

    private static void Replay(Action<bool, string> assert)
    {
        using Stream stream = typeof(LizManWebTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.lizman-web.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        string[] fields = document.RootElement.GetProperty("fields").EnumerateArray().Select(field => field.GetString()!).ToArray();
        int[] random = document.RootElement.GetProperty("random").EnumerateArray().Select(value => value.GetInt32()).ToArray();
        int index = 0;
        foreach (JsonElement test in document.RootElement.GetProperty("cases").EnumerateArray())
        {
            int[] values = test.GetProperty("input").EnumerateArray().Select(value => value.GetInt32()).ToArray();
            var input = fields.Zip(values).ToDictionary(pair => pair.First, pair => pair.Second);
            int[] expected = test.GetProperty("out").EnumerateArray().Select(value => value.GetInt32()).ToArray();
            int[][] expectedEvents = test.GetProperty("events").EnumerateArray()
                .Select(row => row.EnumerateArray().Select(value => value.GetInt32()).ToArray()).ToArray();
            (int[] actual, List<int[]> events) = Execute(input, random);
            assert(actual.SequenceEqual(expected) && Same(events, expectedEvents),
                $"Actual PC CLizMan web case {index} mode {input["mode"]}: actual=[{string.Join(',', actual)}] events=[{Format(events)}] " +
                $"expected=[{string.Join(',', expected)}] events=[{Format(expectedEvents)}].");
            index++;
        }
        LizManPhysics.TrajectoryVector = default;
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        assert(index == 63, "LizMan web fixture replays trap, yank, whip, tug and message cases.");
    }

    private static (int[] State, List<int[]> Events) Execute(Dictionary<string, int> input, int[] random)
    {
        var state = new LizManState(1, 0x503, 0, 0)
        {
            Health = (short)input["health"], State = input["state"], Substate = input["sub"],
            BehaviorFlags = unchecked((uint)input["f218"]), CombatFlags = unchecked((uint)input["f2A8"]),
            Field1F8 = input["f1F8"], Field33C = input["f33C"], Field37C = input["f37C"], Field378 = input["f378"],
            Field340 = input["f340"], Field310 = input["f310"], Field394 = input["f394"],
            Field39C = (byte)input["f39C"], Field39D = (byte)input["f39D"],
            Field1F0 = input["f1F0"], Field1F4 = input["f1F4"], Field398 = 0x3C000, Field380 = 3
        };
        var host = new Host(state)
        {
            ElapsedTicks = input["elapsed"], Animation = input["anim"], AnimationFrame = input["frame"],
            AbsoluteGround = input["ground"], PathCode = input["pathCode"], AddOk = input["addOk"],
            HitPoint = new(input["hitX"], input["hitY"], input["hitZ"]),
            TrapStrands = input["trapStrands"] >= 0 ? input["trapStrands"] : null,
            TugStrands = input["tugStrands"] >= 0 ? input["tugStrands"] : null,
            StruckType = input["player"] != 0 ? input["playerType"] : null,
            HasJoints = input["hasJoints"] != 0, ItemFlags = unchecked((ushort)input["itemFlags"]),
            RandomSequence = random
        };
        host.Body.Position = new(input["px"], input["py"], input["pz"]);
        host.Body.Angles = new((short)input["angX"], (short)input["angY"], (short)input["angZ"]);
        host.Body.Velocity = new(input["vx"], input["vy"], input["vz"]);
        host.Body.Acceleration = new(input["ax"], input["ay"], input["az"]);
        host.Body.LinearDamping = new((byte)input["damp"], (byte)input["damp"], (byte)input["damp"]);
        host.Body.AngularDamping = new(1, 1, 1);
        host.Actor.BehaviorFlags = state.CombatFlags;
        if (host.HasJoints)
        {
            host.SetJointRoll(5, (short)input["joint5"]);
            host.SetJointRoll(8, (short)input["joint8"]);
        }
        FixedVector3[] points = Enumerable.Range(0, 8).Select(i => new FixedVector3(i * input["throwStep"], input["throwY"], 0)).ToArray();
        if (input["mode"] == 2) host.SeedThrowPoints(points, owned: true);
        else if (input["oldThrow"] != 0) host.SeedThrowPoints([default], owned: false);
        var ownership = new LizManAttackOwnership
        {
            GlobalLizMan = input["owner"] == 0 ? null : input["owner"] == 1 ? host.AttackIdentity : host.Other,
            AttackFlag = (byte)input["attackFlag"]
        };
        LizManAnimationFollowOn.PendingAnimation = unchecked((ushort)input["pending"]);
        LizManPhysics.TrajectoryVector = new(111, 222, 0);
        int ret = 0;
        ThugMessage? message = null;
        switch (input["mode"])
        {
            case 0: LizManWeb.GetTrapped(state, ownership, host); break;
            case 1: LizManWeb.GetYanked(state, ownership, host); break;
            case 2: LizManWeb.GetWhipped(state, host); break;
            case 3:
                message = new ThugMessage(input["msgCode"]) { Age = input["msgAge"] };
                var queue = new ThugMessageQueue();
                queue.Enqueue(message);
                LizManMessages.Process(state, queue, host);
                break;
            default:
                ret = LizManWebTug.TugImpulse(state, host.Actor, new(input["dx"], input["dy"], input["dz"]),
                    input["givePath"] != 0 ? points : null, host) ? 1 : 0;
                break;
        }
        int globalId = ownership.GlobalLizMan is null ? 0 : ReferenceEquals(ownership.GlobalLizMan, host.AttackIdentity) ? 1 : 2;
        int throwKind = host.ThrowPoints is null ? 0 : host.OwnedThrowPoints ? 2 : 1;
        int[] actual =
        [
            state.Health, state.State, state.Substate, unchecked((int)state.BehaviorFlags), unchecked((int)state.CombatFlags),
            state.Field1F8, state.Field33C, state.Field37C, state.Field378, state.Field340, state.Field310, state.Field394,
            host.Body.Position.X, host.Body.Position.Y, host.Body.Position.Z, host.Body.Angles.X,
            host.Body.Velocity.X, host.Body.Velocity.Y, host.Body.Velocity.Z, host.Body.LinearDamping.X, host.Animation,
            host.ItemFlags, host.HasJoints ? host.GetJointRoll(5) : 0, host.HasJoints ? host.GetJointRoll(8) : 0,
            input["mode"] == 3 ? message!.Flags : 0, input["mode"] == 3 ? message!.Age : 0,
            ownership.AttackFlag, globalId, ret, state.LandingY, throwKind, state.Field39C, state.Field39D
        ];
        return (actual, host.Events);
    }

    private static bool Same(List<int[]> actual, int[][] expected)
    {
        if (actual.Count != expected.Length) return false;
        for (int i = 0; i < actual.Count; i++)
            if (!actual[i].SequenceEqual(expected[i])) return false;
        return true;
    }

    private static string Format(IEnumerable<int[]> rows) =>
        string.Join(',', rows.Select(row => "[" + string.Join(',', row) + "]"));

    private static LizManState Fresh(int ai) => new(1, 0x503, 0, 0)
    {
        State = ai, Substate = 0, Health = 40, Field398 = 0x3C000, Field380 = 3
    };

    private sealed class Host : ILizManWebHost, ILizManMessageWebHost, ILizManWebTugHost
    {
        public Host(LizManState state)
        {
            State = state;
            Actor = new(new ActorBodyMotion
            {
                Position = new(100, 200, 300), Angles = default,
                LinearDamping = new(1, 1, 1), AngularDamping = new(1, 1, 1)
            });
        }

        public LizManState State { get; }
        public ActorProcedureState Actor { get; }
        public ActorProcedureList Procedures { get; } = new();
        public ActorBodyMotion Body => Actor.Body;
        public object AttackIdentity { get; } = new();
        public object Other { get; } = new();
        public List<int[]> Events { get; } = [];
        public int[]? RandomSequence { get; set; }
        public int Animation { get; set; }
        public int AnimationId => Animation;
        public int AnimationFrame { get; set; }
        public bool AnimationFinished => true;
        public ushort ItemFlags { get; set; }
        public int ElapsedTicks { get; set; } = 1;
        public int AttackClock => 20;
        public int TotalTime => 1000;
        public FixedVector3 PlayerPosition => new(0, 200, 0);
        public bool HasMessages => false;
        public bool HasLinkedClimbNode => false;
        public short PlayerHealth => 40;
        public byte PlayerUnavailable => 0;
        public bool PlayerIsDead => false;
        public int PlayerDistance => 500;
        public int PlayerActionState => 0;
        public int PlayerAnimationId => 0;
        public uint RouteFlags { get; set; }
        public int ShadowGroundY { get; set; }
        public int? TrapStrands { get; set; }
        public int? TugStrands { get; set; }
        public bool BurstTrap { get; private set; }
        public bool BurstTug { get; private set; }
        public int SwitchMessage { get; private set; } = -1;
        public int HeightResult { get; set; }
        public int? AbsoluteGround { get; set; }
        public int PathCode { get; set; }
        public int AddOk { get; set; } = 1;
        public FixedVector3 HitPoint { get; set; }
        public int? StruckType { get; set; }
        public bool HasJoints { get; set; }
        public bool OwnedThrowPoints { get; private set; }
        public List<FixedVector3>? ThrowPoints { get; private set; }
        private readonly short[] rolls = new short[19];
        private int randomUsed;
        public FixedVector3 WaypointPosition(int node) => default;
        public FixedVector3 PathPointPosition(int index) => default;
        public void EnsureMatrixFacing() { }
        public void ClearClimbFacing() { }
        public bool DetermineFightState() => false;
        public bool WaypointHasLinks(int node) => false;
        public void RunTimer(ref int ticks) { }
        public void AttachStateSwitchMessage(int message)
        {
            SwitchMessage = message;
            Events.Add([4, message]);
        }
        public IThugTrapWeb? RecoverTrapWeb(bool tug) =>
            (tug ? TugStrands : TrapStrands) is { } strands ? new Web(strands, () =>
            {
                if (tug) BurstTug = true;
                else BurstTrap = true;
                Events.Add([5, tug ? 2 : 1]);
            }) : null;
        public IThugInjuryBody? StruckPlayer() => StruckType is int type ? new Struck(type) : null;
        public void HitStruckBody(IThugInjuryBody body, ActorHit hit)
        {
            _ = body;
            Events.Add([9, hit.Flags, hit.AttackKind]);
        }
        public short GetJointRoll(int index) => rolls[index];
        public void SetJointRoll(int index, short roll) => rolls[index] = roll;
        public void ApplyWebWrapPose()
        {
            int created = HasJoints ? 0 : 1;
            if (!HasJoints)
            {
                Array.Clear(rolls);
                HasJoints = true;
            }
            Events.Add([6, created]);
        }
        public void SeedThrowPoints(IReadOnlyList<FixedVector3>? points, bool owned)
        {
            ThrowPoints = points?.ToList();
            OwnedThrowPoints = owned && ThrowPoints is not null;
        }
        public bool TryAdvanceWaypoint() => false;
        public int GroundHeight(FixedVector3 position, int above, int below, int flags)
        {
            _ = flags;
            int value = AbsoluteGround ?? (HeightResult < 0 ? -1 : unchecked(position.Y + (State.SurfaceClearance << 12)));
            Events.Add([10, above, below, value]);
            return value;
        }
        public int SetHeight(bool initial, int above, int below) => HeightResult;
        public void RunAnimation(int animation)
        {
            Events.Add([7, animation]);
            Animation = animation;
            AnimationFrame = 0;
        }
        public void CycleAnimation(int animation) => Animation = animation;
        public void Neutralize()
        {
            Events.Add([1]);
            Body.Velocity = default;
            Body.Acceleration = default;
            Body.AngularVelocity = default;
            Body.AngularAcceleration = default;
            Body.LocalVelocity = default;
            State.CombatFlags &= 0xB7FFFFFB;
            Actor.BehaviorFlags = State.CombatFlags;
        }
        public void BuildTransform() { }
        public void ProcessMessages() { }
        public void UpdateFootstepBits() { }
        public void PlaySounds() { }
        public ActorBodyMotion? RecoverPlayerBody() => null;
        public void SetAnimationFrame(int frame) { }
        public void KillShadow() => Events.Add([15]);
        public int ScanNearbyNodesForJumpTarget() => 0;
        public FixedVector3 TriggerPosition(int node) => default;
        public void PlayPositionalSound(int id) { }
        public void PlaySoundAt(int id, FixedVector3 position) =>
            Events.Add([2, id, position.X, position.Y, position.Z]);
        public int Random(int bound)
        {
            if (RandomSequence is null || bound <= 0) return 0;
            return RandomSequence[randomUsed++ & 7] % bound;
        }
        public void SendSelfMessage(int code) { }
        public void NotifyKill(int actorType) { }
        public bool RunDeathStage(int stage) => false;
        public bool LineOfSight(FixedVector3 from, FixedVector3 to) => true;
        public int PathCheck(FixedVector3 from, FixedVector3 to)
        {
            Events.Add([13, from.X, from.Y, from.Z, to.X, to.Y, to.Z, PathCode]);
            return PathCode;
        }
        public bool AddPointToPath(FixedVector3 point, int distanceLimit)
        {
            Events.Add([14, point.X, point.Y, point.Z, distanceLimit, AddOk]);
            return AddOk != 0;
        }
        public void SendSignal() { }
        public IEnumerable<LizManWarnCandidate> OtherLizMen() => [];
        public void SendMessage(object target, int code) { }
        public FixedVector3? RecoverSenderPosition(object? handle) => null;
        public ActorPathCheckResult PathCheckWithHit(FixedVector3 from, FixedVector3 to)
        {
            Events.Add([13, from.X, from.Y, from.Z, to.X, to.Y, to.Z, PathCode]);
            return new(PathCode, PathCode != 0 ? HitPoint : to);
        }
        public int PathCheckWithHit(FixedVector3 from, FixedVector3 to, int clearance, out FixedVector3 hit)
        {
            _ = clearance;
            Events.Add([13, from.X, from.Y, from.Z, to.X, to.Y, to.Z, PathCode]);
            hit = PathCode != 0 ? HitPoint : default;
            return PathCode;
        }
        public void LookAtPoint(FixedVector3 point, uint completionMask, int rate, int tolerance) =>
            Events.Add([11, point.X, point.Y, point.Z, unchecked((int)completionMask), rate, tolerance]);
        public void ReplaceThrowPoints(IReadOnlyList<FixedVector3> points)
        {
            if (ThrowPoints is not null) Events.Add([12]);
            ThrowPoints = points.ToList();
            OwnedThrowPoints = true;
        }
        public FixedVector3 SampleHook(int part) => Body.Position;
        public void SpawnSpit(FixedVector3 position, short pitch, short yaw, int speed, int parameter) { }
        public void AttachPlayerLook(uint completionMask, int rate, int tolerance) { }
        public void AttachMove(FixedVector3 destination, int speed, int turn, int tolerance, uint completionMask) { }
        public void AttachAttackMonitor(int startFrame, uint hookMask, int frameCount, uint completionMask) { }
        public bool TryGetCombatant(object identity, out LizManCombatant combatant)
        {
            combatant = default;
            return false;
        }
        public void PulseClaw(int part) { }
        public bool TryBeginTailGrab(FixedVector3 contact, FixedVector3 direction) => false;
        public void MarkPlayerBite() { }
        public void HitPlayer(ActorHit hit) { }
        public FixedVector3 GetThrowPoint(int index) =>
            ThrowPoints is not null && (uint)index < (uint)ThrowPoints.Count
                ? ThrowPoints[index]
                : new(unchecked(Body.Position.X + index * 1000), Body.Position.Y, Body.Position.Z);

        private sealed class Web(int strands, Action burst) : IThugTrapWeb
        {
            public int StrandCount => strands;
            public void Burst() => burst();
        }

        private sealed class Struck(int type) : IThugInjuryBody
        {
            public int Type => type;
        }
    }

    private sealed class TugHost : ILizManWebTugHost
    {
        public TugHost(LizManState state)
        {
            State = state;
            Actor = new(new ActorBodyMotion
            {
                Position = new(100, 200, 300), LinearDamping = new(1, 1, 1), AngularDamping = new(1, 1, 1)
            });
        }

        public LizManState State { get; }
        public ActorProcedureState Actor { get; }
        public int PathCode { get; set; }
        public IReadOnlyList<FixedVector3>? ThrowPoints { get; private set; }
        public int PathCheckWithHit(FixedVector3 from, FixedVector3 to, int clearance, out FixedVector3 hit)
        {
            hit = to;
            return PathCode;
        }
        public bool AddPointToPath(FixedVector3 point, int argument) => true;
        public void Neutralize() { }
        public void LookAtPoint(FixedVector3 point, uint completionMask, int rate, int tolerance) { }
        public void ReplaceThrowPoints(IReadOnlyList<FixedVector3> points) => ThrowPoints = points;
    }
}
