using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.LizMan;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

/// <summary>CLizMan::Hit, TakeHit, DieLizMan, FlyAcrossRoom and Fall against the PC executable.</summary>
internal static class LizManHitTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(LizManHitTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.lizman-hit.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        string[] fields = document.RootElement.GetProperty("fields").EnumerateArray().Select(field => field.GetString()!).ToArray();
        int[] random = document.RootElement.GetProperty("random").EnumerateArray().Select(value => value.GetInt32()).ToArray();
        int index = 0, hits = 0;
        foreach (JsonElement test in document.RootElement.GetProperty("cases").EnumerateArray())
        {
            int[] values = test.GetProperty("input").EnumerateArray().Select(value => value.GetInt32()).ToArray();
            var input = fields.Zip(values).ToDictionary(pair => pair.First, pair => pair.Second);
            int[] expected = test.GetProperty("s").EnumerateArray().Select(value => value.GetInt32()).ToArray();
            string[] expectedLog = test.GetProperty("log").EnumerateArray().Select(entry => entry.GetString()!).ToArray();
            (int[] actual, List<string> log, List<string> procedures) = Execute(input, random);
            string[] expectedCalls = expectedLog.Where(entry => entry is not ("LB" or "Y") && !entry.StartsWith("LP", StringComparison.Ordinal) && !entry.StartsWith('F')).ToArray();
            string[] expectedProcedures = expectedLog.Where(entry => entry is "LB" or "Y" || entry.StartsWith("LP", StringComparison.Ordinal) || entry.StartsWith('F'))
                .Select(entry => entry.StartsWith("LP", StringComparison.Ordinal) ? "LP" : entry).ToArray();
            assert(actual.SequenceEqual(expected) && log.SequenceEqual(expectedCalls) && procedures.SequenceEqual(expectedProcedures),
                $"Actual PC CLizMan hit case {index} mode {input["mode"]}: actual=[{string.Join(',', actual)}] log=[{string.Join(',', log)}] proc=[{string.Join(',', procedures)}] " +
                $"expected=[{string.Join(',', expected)}] log=[{string.Join(',', expectedCalls)}] proc=[{string.Join(',', expectedProcedures)}].");
            if (input["mode"] == 0) hits++;
            index++;
        }
        assert(hits >= 16 && index > hits, "LizMan hit fixture replays Hit plus TakeHit, Die, Fly and Fall.");

        var brainInput = new Dictionary<string, int>();
        foreach (string name in fields) brainInput[name] = 0;
        brainInput["pending"] = 0xFFFF; brainInput["timer"] = 50; brainInput["ticks"] = 1; brainInput["anim"] = 12;
        brainInput["damp"] = 1; brainInput["heightRet"] = 2; brainInput["ground"] = -1;
        var brainState = new LizManState(1, 0x503, 0, 0) { State = 8, Health = 20, Field318 = 0 };
        var brainHost = new Host(brainInput, random, brainState);
        var brain = new LizManBrain(brainState, new LizManStateFlags(), new LizManAttackOwnership(), brainHost);
        brain.Advance();
        assert(brainState.State == 8 && brainState.Substate == 1 && (brainState.CombatFlags & 0x20) != 0,
            "CLizMan::AI state 8 runs TakeHit instead of throwing.");
    }

    private static (int[] State, List<string> Log, List<string> Procedures) Execute(Dictionary<string, int> input, int[] random)
    {
        var state = new LizManState(4, 0x503, 0, 0)
        {
            Health = (short)input["health"], State = input["state"], Substate = input["substate"],
            BehaviorFlags = unchecked((uint)input["f218"]), CombatFlags = unchecked((uint)input["f2A8"]),
            Field318 = input["f318"], Field374 = input["f374"], Field340 = input["f340"], Field1F8 = input["f1F8"],
            MinorRadius = unchecked((ushort)input["minor"]), Field310 = input["f310"], Field394 = input["f394"],
            BodyFlags = unchecked((uint)input["bodyFlags"]), Field398 = input["f398"], Field1F0 = input["f1F0"],
            Field1F4 = input["f1F4"], Field39C = (byte)input["f39C"], Field39D = (byte)input["f39D"]
        };
        var host = new Host(input, random, state);
        var flags = new LizManStateFlags();
        var ownership = new LizManAttackOwnership
        {
            GlobalLizMan = input["global"] == 0 ? null : input["global"] == 1 ? host.AttackIdentity : host.Other,
            AttackFlag = (byte)input["attackFlag"]
        };
        LizManAnimationFollowOn.PendingAnimation = unchecked((ushort)input["pending"]);
        LizManPhysics.TrajectoryVector = default;
        int ret = 0;
        switch (input["mode"])
        {
            case 0:
                ret = LizManHit.Apply(state, flags, ownership, host, new ActorHit(
                    (byte)input["flags"], 0, input["kind"], unchecked((ushort)input["damage"]),
                    new(input["dx"], input["dy"], input["dz"]), (short)input["dist"], unchecked((ushort)input["frames"]))) ? 1 : 0;
                break;
            case 1: LizManHit.TakeHit(state, ownership, host); break;
            case 2: LizManHit.Die(state, ownership, host, instant: false); break;
            case 3: LizManHit.Die(state, ownership, host, instant: true); break;
            case 4: LizManHit.FlyAcrossRoom(state, ownership, host); break;
            default: LizManHit.Fall(state, ownership, host); break;
        }
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        int global = ownership.GlobalLizMan is null ? 0 : ReferenceEquals(ownership.GlobalLizMan, host.AttackIdentity) ? 1 : 2;
        int[] actual =
        [
            state.Health, state.State, state.Substate, unchecked((int)state.BehaviorFlags), unchecked((int)state.CombatFlags),
            state.Field318, state.Field374, state.Field340, state.Field1F8, unchecked((short)state.MinorRadius),
            host.Body.Velocity.X, host.Body.Velocity.Y, host.Body.Velocity.Z,
            host.Body.LinearDamping.X, host.Body.LinearDamping.Y, host.Body.LinearDamping.Z,
            state.SlidePitchRate, state.SlideYawRate, host.Body.Position.X, host.Body.Position.Y, host.Body.Position.Z,
            host.Body.Angles.X, host.Body.Angles.Y, host.Body.Angles.Z, state.LandingY, state.Field29C, state.ShadowGroundY,
            state.Field310, state.Field394, unchecked((ushort)state.BodyFlags), host.ItemFlags, ret, global, ownership.AttackFlag,
            state.Field39C, state.Field39D, unchecked((int)host.Actor.CompletionFlags), unchecked((int)state.TintColor),
            state.Transparency, host.AnimationId
        ];
        List<string> procedures = host.Procedures.SourceOrder.Reverse().Select(procedure => procedure switch
        {
            ActorLookAtProcedure look when look.SourceType == 257 => "LB",
            ActorLookAtProcedure => "LP",
            ActorYawRotationProcedure => "Y",
            ActorFallProcedure fall => $"F{fall.CompletionMask}",
            _ => "?"
        }).ToList();
        return (actual, host.Log, procedures);
    }

    private sealed class Host : ILizManFollowWaypointsHost
    {
        private readonly Dictionary<string, int> input;
        private readonly int[] random;
        private readonly int[] paths, adds;
        private readonly LizManState state;
        private int used, pathUsed, addUsed;
        public object AttackIdentity { get; } = new();
        public object Other { get; } = new();
        public List<string> Log { get; } = [];
        public ActorScriptState Script { get; } = new() { ActorType = LizManState.Type, NodeId = 4 };
        public ActorBodyMotion Body => Actor.Body;
        public ActorProcedureState Actor { get; }
        public ActorProcedureList Procedures { get; } = new();
        public int AnimationId { get; private set; }
        public int AnimationFrame { get; }
        public bool AnimationFinished { get; }
        public ushort ItemFlags { get; set; }
        public int ElapsedTicks { get; }
        public int AttackClock => 0;
        public int TotalTime { get; }
        public FixedVector3 PlayerPosition => default;
        public bool HasMessages => false;
        public bool HasLinkedClimbNode => false;
        public uint RouteFlags { get; set; }
        public int ShadowGroundY { get; set; }
        public short PlayerHealth => 100;
        public byte PlayerUnavailable => 0;
        public bool PlayerIsDead => false;

        public Host(Dictionary<string, int> input, int[] random, LizManState state)
        {
            this.input = input;
            this.random = random;
            this.state = state;
            Actor = new(new ActorBodyMotion
            {
                Position = new(input["px"], input["py"], input["pz"]),
                Angles = new((short)input["angX"], (short)input["angY"], (short)input["angZ"]),
                Velocity = new(input["vx"], input["vy"], input["vz"]),
                LinearDamping = new((byte)input["damp"], (byte)input["damp"], (byte)input["damp"]),
                AngularDamping = new(1, 1, 1)
            })
            { CompletionFlags = unchecked((uint)input["completion"]) };
            AnimationId = input["anim"];
            AnimationFrame = input["frame"];
            AnimationFinished = input["finished"] != 0;
            ItemFlags = unchecked((ushort)input["itemFlags"]);
            ElapsedTicks = input["ticks"];
            TotalTime = input["timer"];
            paths = [input["path0"], input["path1"]];
            adds = [input["add0"], input["add1"]];
            Script.DeathPulseSent = input["pulse"] != 0;
            state.ShadowGroundY = 0;
        }

        public bool TryAdvanceWaypoint() => false;
        public int GroundHeight(FixedVector3 position, int above, int below, int flags) => input["ground"];
        public int SetHeight(bool initial, int above, int below)
        {
            Log.Add($"H{(initial ? 1 : 0)},{above},{below},{input["heightRet"]}");
            return input["heightRet"];
        }
        public void RunAnimation(int animation) { Log.Add($"A{animation}"); AnimationId = animation; }
        public void Neutralize() => Log.Add("N");
        public void BuildTransform() { }
        public void ProcessMessages() { }
        public void UpdateFootstepBits() { }
        public void PlaySounds() { }
        public ActorBodyMotion? RecoverPlayerBody() => new();
        public void SetAnimationFrame(int frame) { }
        public void KillShadow() { Log.Add("K"); state.BodyFlags &= ~8u; }
        public int ScanNearbyNodesForJumpTarget() => 0;
        public FixedVector3 TriggerPosition(int node) => default;
        public void PlayPositionalSound(int id) => Log.Add($"S{id}");
        public int Random(int bound)
        {
            int value = random[(input["seed"] + used++) % random.Length];
            return bound > 0 ? value % bound : 0;
        }
        public int PlayerAnimationId => input["playerAnim"];
        public void SendSelfMessage(int code) => Log.Add($"M{code}");
        public void NotifyKill(int actorType) => Log.Add($"B{actorType}");
        public bool RunDeathStage(int stage)
        {
            Log.Add($"X{stage}");
            return BaddyDeath.Die(new DeathAdapter(state, this), stage);
        }
        public bool LineOfSight(FixedVector3 from, FixedVector3 to) => false;
        public int PathCheck(FixedVector3 from, FixedVector3 to)
        {
            int result = paths[pathUsed++ & 1];
            Log.Add($"P{from.X},{from.Y},{from.Z},{to.X},{to.Y},{to.Z},55,{result}");
            return result;
        }
        public ActorPathCheckResult PathCheckWithHit(FixedVector3 from, FixedVector3 to)
        {
            int result = PathCheck(from, to);
            return new(result, result != 0 ? new(input["hx"], input["hy"], input["hz"]) : to);
        }
        public bool AddPointToPath(FixedVector3 point, int distanceLimit)
        {
            int result = adds[addUsed++ & 1];
            Log.Add($"C{point.X},{point.Y},{point.Z},{distanceLimit},{result}");
            return result != 0;
        }
        public void SendSignal() { }
        public IEnumerable<LizManWarnCandidate> OtherLizMen() { Log.Add("W"); yield break; }
        public void SendMessage(object target, int code) => Log.Add($"M{code}");
        public FixedVector3? RecoverSenderPosition(object? handle) => null;
        public FixedVector3 WaypointPosition(int node) => default;
        public FixedVector3 PathPointPosition(int index) => default;
        public void EnsureMatrixFacing() { }
        public void ClearClimbFacing() { }
        public bool DetermineFightState() => false;
        public bool WaypointHasLinks(int node) => false;
        public void RunTimer(ref int ticks) { }

        private sealed class DeathAdapter(LizManState state, Host host) : IBaddyDeathHost
        {
            public ushort BodyFlags
            {
                get => unchecked((ushort)state.BodyFlags);
                set => state.BodyFlags = value;
            }
            public ushort ItemFlags { get => host.ItemFlags; set => host.ItemFlags = value; }
            public uint DeathBehaviorFlags => state.CombatFlags;
            public ActorScriptState ScriptState => host.Script;
            public uint TintColor { get => state.TintColor; set => state.TintColor = value; }
            public int Transparency { get => state.Transparency; set => state.Transparency = value; }
            public int FadeCounter { get => state.Field1F8; set => state.Field1F8 = value; }
            public void PulseLinks() => host.Log.Add("U");
            public void KillShadow() => host.KillShadow();
        }
    }
}
