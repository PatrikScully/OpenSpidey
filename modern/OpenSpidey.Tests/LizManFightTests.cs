using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.LizMan;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

/// <summary>CLizMan::ChasePlayer, AttackPlayer and ShootPlayer against the PC executable.</summary>
internal static class LizManFightTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(LizManFightTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.lizman-fight.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        string[] fields = document.RootElement.GetProperty("fields").EnumerateArray().Select(field => field.GetString()!).ToArray();
        int[] random = document.RootElement.GetProperty("random").EnumerateArray().Select(value => value.GetInt32()).ToArray();
        int index = 0, chase = 0, attack = 0, shoot = 0;
        foreach (JsonElement test in document.RootElement.GetProperty("cases").EnumerateArray())
        {
            int[] values = test.GetProperty("input").EnumerateArray().Select(value => value.GetInt32()).ToArray();
            var input = fields.Zip(values).ToDictionary(pair => pair.First, pair => pair.Second);
            int[] expected = test.GetProperty("s").EnumerateArray().Select(value => value.GetInt32()).ToArray();
            string[] expectedLog = test.GetProperty("log").EnumerateArray().Select(entry => entry.GetString()!).ToArray();
            (int[] actual, List<string> log) = Execute(input, random);
            assert(actual.SequenceEqual(expected) && log.SequenceEqual(expectedLog),
                $"Actual PC CLizMan fight case {index} mode {input["mode"]} sub {input["sub"]}: actual=[{string.Join(',', actual)}] log=[{string.Join(',', log)}] " +
                $"expected=[{string.Join(',', expected)}] log=[{string.Join(',', expectedLog)}].");
            if (input["mode"] == 0) chase++;
            else if (input["mode"] == 1) attack++;
            else shoot++;
            index++;
        }
        assert(chase >= 8 && attack >= 8 && shoot >= 8, "LizMan fight fixture replays chase, attack and shoot.");

        var brainInput = fields.ToDictionary(name => name, _ => 0);
        brainInput["pending"] = -1;
        brainInput["totalTime"] = 10000;
        brainInput["elapsed"] = 1;
        brainInput["attackClock"] = 20;
        brainInput["playerHealth"] = 40;
        brainInput["word0"] = 0x02020201;
        var brainState = new LizManState(1, 0x503, 0, 0) { State = 3, Health = 40 };
        var brainHost = new Host(brainInput, random, brainState, null);
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        var brain = new LizManBrain(brainState, new LizManStateFlags(), new LizManAttackOwnership(), brainHost);
        brain.Advance();
        assert(brainState.State == 4 && (brainState.CombatFlags & 0x20) != 0,
            "CLizMan::AI state 3 runs ChasePlayer instead of throwing.");
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
    }

    private static (int[] State, List<string> Log) Execute(Dictionary<string, int> input, int[] random)
    {
        var context = new Context(input, random);
        var state = Load(input, self: true);
        var other = Load(input, self: false);
        var peer = new Host(input, random, other, context);
        peer.Body.Position = new(input["ox"], input["oy"], input["oz"]);
        var host = new Host(input, random, state, context) { Peer = peer };
        var ownership = new LizManAttackOwnership
        {
            GlobalLizMan = input["global"] == 0 ? null : input["global"] == 1 ? host.AttackIdentity : peer.AttackIdentity,
            AttackFlag = unchecked((byte)input["attackFlag"]),
            Shooter = input["shooter"] == 0 ? null : input["shooter"] == 1 ? host.AttackIdentity : peer.AttackIdentity
        };
        LizManAnimationFollowOn.PendingAnimation = unchecked((ushort)input["pending"]);
        switch (input["mode"])
        {
            case 0: LizManFight.Chase(state, ownership, host); break;
            case 1: LizManFight.Attack(state, ownership, host); break;
            default: LizManFight.Shoot(state, ownership, host); break;
        }
        FixedVector3 jump0 = state.JumpPositions is { } jumps ? jumps[0] : default;
        FixedVector3 jump47 = state.JumpPositions is { } end ? end[47] : default;
        int[] actual =
        [
            state.Health, state.State, state.Substate, unchecked((int)state.BehaviorFlags), unchecked((int)state.CombatFlags),
            state.Field340, state.Field1F8, state.Field310, state.Field324, state.Field378, state.Field230, state.Field29C,
            state.Field1F0, state.Field1F4, state.Field39C, state.Field39D, state.Field39E, state.Field39F, state.Field391,
            state.Field3A1, state.Field3A2, state.Field3A3, state.Field38C,
            host.Body.Position.X, host.Body.Position.Y, host.Body.Position.Z, host.Body.Angles.X, host.Body.Angles.Y, host.Body.Angles.Z,
            host.Body.Velocity.X, host.Body.Velocity.Y, host.Body.Velocity.Z,
            host.Body.Acceleration.X, host.Body.Acceleration.Y, host.Body.Acceleration.Z,
            host.Body.LocalVelocity.X, host.Body.LocalVelocity.Y, host.Body.LocalVelocity.Z,
            host.Body.AngularVelocity.X, host.Body.AngularVelocity.Y, host.Body.AngularVelocity.Z,
            host.Body.AngularAcceleration.X, host.Body.AngularAcceleration.Y, host.Body.AngularAcceleration.Z,
            host.AnimationId, host.AnimationFrame, host.AnimationFinished ? 1 : 0,
            unchecked((int)host.Actor.CompletionFlags), unchecked((int)host.Body.MovementFlags),
            unchecked((int)state.MovementAnimations), unchecked((int)state.IdleAnimations),
            state.CachedPlayerDistance, state.DistanceSampleClock,
            Identity(ownership.GlobalLizMan, host, peer), ownership.AttackFlag, Identity(ownership.Shooter, host, peer),
            other.State, other.Substate, other.Field39C, other.Field39D, other.CachedPlayerDistance, other.DistanceSampleClock,
            other.Field380, unchecked((int)other.CombatFlags),
            state.Field2FC.X, state.Field2FC.Y, state.Field2FC.Z,
            jump0.X, jump0.Y, jump0.Z, jump47.X, jump47.Y, jump47.Z, context.Bite
        ];
        return (actual, context.Log);
    }

    private static LizManState Load(Dictionary<string, int> input, bool self) => new(4, 0x503, 0, 0)
    {
        Health = (short)(self ? input["health"] : input["ohealth"]),
        State = self ? 3 : input["ostate"],
        Substate = self ? input["sub"] : input["osub"],
        BehaviorFlags = self ? unchecked((uint)input["f218"]) : 0,
        CombatFlags = unchecked((uint)(self ? input["f2A8"] : input["ocombat"])),
        Field340 = self ? input["f340"] : 0,
        Field1F8 = self ? input["f1F8"] : 0,
        Field310 = self ? input["f310"] : 0,
        Field324 = self ? input["f324"] : 0,
        Field378 = self ? input["f378"] : 0,
        Field230 = self ? input["f230"] : 0,
        Field29C = self ? input["f29C"] : input["o29C"],
        Field1F0 = self ? input["f1F0"] : 0,
        Field1F4 = self ? input["f1F4"] : 0,
        Field39C = self ? (byte)input["f39C"] : (byte)0,
        Field39D = self ? (byte)input["f39D"] : (byte)0,
        Field39E = self ? (byte)input["f39E"] : (byte)0,
        Field39F = self ? (byte)input["f39F"] : (byte)0,
        Field391 = self ? (byte)input["f391"] : (byte)0,
        Field3A1 = self ? (byte)input["f3A1"] : (byte)0,
        Field390 = self ? (byte)0 : (byte)input["o390"],
        Field3AC = input["f3AC"],
        CachedPlayerDistance = self ? input["cacheDist"] : input["ocache"],
        DistanceSampleClock = self ? input["cacheClock"] : input["oclock"],
        MovementAnimations = self ? unchecked((uint)input["word0"]) : 0x02020201,
        IdleAnimations = self ? unchecked((uint)input["word1"]) : 0
    };

    private static int Identity(object? value, Host self, Host peer) =>
        value is null ? 0 : ReferenceEquals(value, self.AttackIdentity) ? 1 : ReferenceEquals(value, peer.AttackIdentity) ? 2 : 3;

    private sealed class Context(Dictionary<string, int> input, int[] random)
    {
        public Dictionary<string, int> Input { get; } = input;
        public int[] Random { get; } = random;
        public List<string> Log { get; } = [];
        public int Used { get; set; }
        public int PathUsed { get; set; }
        public int AddUsed { get; set; }
        public int LosUsed { get; set; }
        public int Bite { get; set; }
        public int[] Paths { get; } = [input["path0"], input["path1"], input["path2"], input["path3"]];
        public int[] Adds { get; } = [input["add0"], input["add1"], input["add2"], input["add3"]];
        public int[] Los { get; } = [input["los0"], input["los1"]];
    }

    private sealed class Host : ILizManFightHost
    {
        private readonly Context context;
        private readonly LizManState state;
        public object AttackIdentity { get; } = new();
        public Host? Peer { get; set; }
        public ActorScriptState Script { get; } = new() { ActorType = LizManState.Type, NodeId = 4 };
        public ActorProcedureState Actor { get; }
        public ActorProcedureList Procedures { get; } = new();
        public ActorBodyMotion Body => Actor.Body;
        public int AnimationId { get; private set; }
        public int AnimationFrame { get; private set; }
        public bool AnimationFinished { get; private set; }
        public ushort ItemFlags { get; set; }
        public int ElapsedTicks { get; }
        public int AttackClock { get; }
        public int TotalTime { get; }
        public FixedVector3 PlayerPosition { get; }
        public bool HasMessages => false;
        public bool HasLinkedClimbNode => false;
        public uint RouteFlags { get; set; }
        public int ShadowGroundY { get; set; }
        public short PlayerHealth { get; }
        public byte PlayerUnavailable { get; }
        public bool PlayerIsDead { get; }
        public int PlayerAnimationId { get; }
        public int PlayerDistance { get; }
        public int PlayerActionState { get; }

        public Host(Dictionary<string, int> input, int[] random, LizManState state, Context? shared)
        {
            context = shared ?? new Context(input, random);
            this.state = state;
            Actor = new(new ActorBodyMotion
            {
                Position = new(input["px"], input["py"], input["pz"]),
                Angles = new((short)input["angX"], (short)input["angY"], (short)input["angZ"]),
                Velocity = new(input["vx"], input["vy"], input["vz"]),
                Acceleration = new(input["ax"], input["ay"], input["az"]),
                LocalVelocity = new(input["lx"], input["ly"], input["lz"]),
                AngularVelocity = new((short)input["avx"], (short)input["avy"], (short)input["avz"]),
                AngularAcceleration = new((short)input["aax"], (short)input["aay"], (short)input["aaz"]),
                MovementFlags = unchecked((uint)input["moveFlags"]),
                LinearDamping = new(1, 1, 1),
                AngularDamping = new(1, 1, 1)
            })
            { CompletionFlags = unchecked((uint)input["completion"]) };
            AnimationId = input["anim"];
            AnimationFrame = input["frame"];
            AnimationFinished = input["finished"] != 0;
            ElapsedTicks = input["elapsed"];
            AttackClock = input["attackClock"];
            TotalTime = input["totalTime"];
            PlayerPosition = new(input["playerX"], input["playerY"], input["playerZ"]);
            PlayerHealth = (short)input["playerHealth"];
            PlayerUnavailable = unchecked((byte)input["playerUnavailable"]);
            PlayerIsDead = input["playerDead"] != 0;
            PlayerAnimationId = input["playerAnim"];
            PlayerDistance = input["playerDist"];
            PlayerActionState = input["playerAction"];
        }

        public bool TryAdvanceWaypoint() => false;
        public int GroundHeight(FixedVector3 position, int above, int below, int flags)
        {
            _ = position;
            _ = flags;
            context.Log.Add($"g{above}:{below}");
            return context.Input["ground"];
        }
        public int SetHeight(bool initial, int above, int below) { _ = initial; _ = above; _ = below; return 0; }
        public void RunAnimation(int animation)
        {
            context.Log.Add($"A{animation}");
            AnimationId = animation;
            AnimationFrame = 0;
            AnimationFinished = false;
        }
        public void CycleAnimation(int animation)
        {
            context.Log.Add($"C{animation}");
            if (AnimationId != animation)
            {
                AnimationId = animation;
                AnimationFrame = 0;
            }
            AnimationFinished = false;
        }
        public void Neutralize()
        {
            context.Log.Add("N");
            Body.Acceleration = default;
            Body.Velocity = default;
            Body.AngularVelocity = default;
            Body.AngularAcceleration = default;
            Body.LocalVelocity = default;
            state.CombatFlags &= 0xB7FFFFFB;
        }
        public void BuildTransform() { }
        public void ProcessMessages() { }
        public void UpdateFootstepBits() { }
        public void PlaySounds() { }
        public ActorBodyMotion? RecoverPlayerBody() => null;
        public void SetAnimationFrame(int frame) => AnimationFrame = frame;
        public void KillShadow() { }
        public int ScanNearbyNodesForJumpTarget()
        {
            context.Log.Add($"Q{context.Input["scan"]}");
            return context.Input["scan"];
        }
        public FixedVector3 TriggerPosition(int node)
        {
            var position = new FixedVector3(context.Input["tx"], context.Input["ty"], context.Input["tz"]);
            context.Log.Add($"T{node},{position.X},{position.Y},{position.Z}");
            return position;
        }
        public void PlayPositionalSound(int id) => PlaySoundAt(id, Body.Position);
        public void PlaySoundAt(int id, FixedVector3 position) =>
            context.Log.Add($"S{id},{position.X},{position.Y},{position.Z}");
        public int Random(int bound)
        {
            int value = context.Random[(context.Input["seed"] + context.Used++) % context.Random.Length];
            return bound > 0 ? value % bound : 0;
        }
        public void SendSelfMessage(int code) => context.Log.Add($"M{code}");
        public void NotifyKill(int actorType) => context.Log.Add($"B{actorType}");
        public bool RunDeathStage(int stage) { _ = stage; return false; }
        public bool LineOfSight(FixedVector3 from, FixedVector3 to)
        {
            _ = from;
            _ = to;
            int result = context.Los[context.LosUsed < context.Los.Length ? context.LosUsed : context.Los.Length - 1];
            if (context.LosUsed < context.Los.Length) context.LosUsed++;
            context.Log.Add($"V{result}");
            return result != 0;
        }
        public int PathCheck(FixedVector3 from, FixedVector3 to)
        {
            int result = context.Paths[context.PathUsed < context.Paths.Length ? context.PathUsed : context.Paths.Length - 1];
            if (context.PathUsed < context.Paths.Length) context.PathUsed++;
            context.Log.Add($"P{from.X},{from.Y},{from.Z},{to.X},{to.Y},{to.Z},{result}");
            return result;
        }
        public ActorPathCheckResult PathCheckWithHit(FixedVector3 from, FixedVector3 to)
        {
            int result = PathCheck(from, to);
            return new(result, to);
        }
        public bool AddPointToPath(FixedVector3 point, int distanceLimit)
        {
            int result = context.Adds[context.AddUsed < context.Adds.Length ? context.AddUsed : context.Adds.Length - 1];
            if (context.AddUsed < context.Adds.Length) context.AddUsed++;
            context.Log.Add($"C{point.X},{point.Y},{point.Z},{distanceLimit},{result}");
            return result != 0;
        }
        public void SendSignal() => context.Log.Add("Sig");
        public IEnumerable<LizManWarnCandidate> OtherLizMen() { yield break; }
        public void SendMessage(object target, int code) { _ = target; _ = code; }
        public FixedVector3? RecoverSenderPosition(object? handle) { _ = handle; return null; }
        public FixedVector3 WaypointPosition(int node) { _ = node; return default; }
        public FixedVector3 PathPointPosition(int index) { _ = index; return new(context.Input["wx"], context.Input["wy"], context.Input["wz"]); }
        public void EnsureMatrixFacing() { }
        public void ClearClimbFacing() { }
        public bool DetermineFightState() => false;
        public bool WaypointHasLinks(int node) { _ = node; return false; }
        public void RunTimer(ref int ticks) { }
        public FixedVector3 SampleHook(int part)
        {
            var position = new FixedVector3(context.Input["hx"], context.Input["hy"], context.Input["hz"]);
            context.Log.Add($"Hk{part},{position.X},{position.Y},{position.Z}");
            return position;
        }
        public void SpawnSpit(FixedVector3 position, short pitch, short yaw, int speed, int parameter) =>
            context.Log.Add($"F{position.X},{position.Y},{position.Z},{pitch},{yaw},0,{speed},{parameter}");
        public void AttachPlayerLook(uint completionMask, int rate, int tolerance)
        {
            context.Log.Add($"L{completionMask},{rate},{tolerance}");
            Actor.CompletionFlags &= ~completionMask;
        }
        public void AttachMove(FixedVector3 destination, int speed, int turn, int tolerance, uint completionMask)
        {
            context.Log.Add($"M{destination.X},{destination.Y},{destination.Z},{speed},{turn},{tolerance},{completionMask}");
            Actor.CompletionFlags &= ~completionMask;
        }
        public void AttachAttackMonitor(int startFrame, uint hookMask, int frameCount, uint completionMask)
        {
            context.Log.Add($"K{startFrame},{hookMask},{frameCount},{completionMask}");
            Actor.CompletionFlags &= ~completionMask;
        }
        public bool TryGetCombatant(object identity, out LizManCombatant combatant)
        {
            Host? match = ReferenceEquals(identity, AttackIdentity) ? this : Peer is { } peer && ReferenceEquals(identity, peer.AttackIdentity) ? peer : null;
            if (match is null) { combatant = default; return false; }
            combatant = new(match.AttackIdentity, match.state, match);
            return true;
        }
        public void PulseClaw(int part) { _ = part; }
        public bool TryBeginTailGrab(FixedVector3 contact, FixedVector3 direction)
        {
            context.Log.Add($"G{contact.X},{contact.Y},{contact.Z},{direction.X},{direction.Y},{direction.Z}");
            return context.Input["grab"] != 0;
        }
        public void MarkPlayerBite() => context.Bite = 1;
        public void HitPlayer(ActorHit hit) => context.Log.Add($"H{hit.Flags},{hit.AttackKind},{hit.Damage}");
    }
}
