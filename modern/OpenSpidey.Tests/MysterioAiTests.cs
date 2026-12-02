using System.Text.Json;
using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Mysterio;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

/// <summary>CMysterio AI leaves and CSoftSpot replayed against tools/reference_mysterio_ai_vectors.py captures.</summary>
internal static class MysterioAiTests
{
    public static void Run(Action<bool, string> check)
    {
        var failures = new List<string>();
        void assert(bool value, string message) { if (!value) failures.Add(message); }
        RunCases(assert);
        check(failures.Count == 0, $"{failures.Count} Mysterio fixture mismatches: {string.Join(" | ", failures.Take(12))}");
    }

    private static void RunCases(Action<bool, string> assert)
    {
        using Stream stream = typeof(MysterioAiTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.mysterio-ai.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        JsonElement root = document.RootElement;
        byte[] table = root.GetProperty("table").EnumerateArray().Select(value => (byte)value.GetInt32()).ToArray();
        assert(table.AsSpan().SequenceEqual(MysterioTables.Encode()),
            "CMysterio state flags, soft-spot mounts and attack hooks match 0x54DEE0..0x54E0EC in the original image.");
        string[] names = root.GetProperty("names").EnumerateArray().Select(name => name.GetString()!).ToArray();
        string[] fields = root.GetProperty("fields").EnumerateArray().Select(name => name.GetString()!).ToArray();
        int index = 0;
        var covered = new HashSet<int>();
        foreach (JsonElement test in root.GetProperty("cases").EnumerateArray())
        {
            JsonElement input = test.GetProperty("input"), expected = test.GetProperty("expected");
            int function = input.GetProperty("fn").GetInt32();
            covered.Add(function);
            var host = new Host(input);
            long result = host.Call(function);
            string label = $"CMysterio {names[function]} case{index}";
            Compare(assert, label, "fields", host.Fields(), Numbers(expected.GetProperty("fields")), fields);
            JsonElement[] spots = expected.GetProperty("spots").EnumerateArray().ToArray();
            for (int slot = 0; slot < spots.Length; slot++)
                Compare(assert, label, $"spot{slot}", host.Spot(slot), Numbers(spots[slot]));
            Compare(assert, label, "subject", host.Subject(), Numbers(expected.GetProperty("subject")));
            Compare(assert, label, "player", host.Player(), Numbers(expected.GetProperty("player")));
            Compare(assert, label, "globals", host.Globals(), Numbers(expected.GetProperty("globals")));
            Compare(assert, label, "glow", host.Glow(), Numbers(expected.GetProperty("glow")));
            Compare(assert, label, "feet", host.Feet(), Numbers(expected.GetProperty("feet")));
            Compare(assert, label, "laser", host.Laser(), Numbers(expected.GetProperty("laser")));
            assert(result == expected.GetProperty("ret").GetInt64(), $"{label}: result {result} vs {expected.GetProperty("ret").GetInt64()}.");
            assert(host.Unused == expected.GetProperty("unused").GetInt32() && host.Underflow == expected.GetProperty("underflow").GetInt32(),
                $"{label}: scripted callee results consumed differently (unused {host.Unused}, underflow {host.Underflow}).");
            string actualEvents = string.Join(' ', host.Events.Select(e => $"[{string.Join(',', e)}]"));
            string wantedEvents = string.Join(' ', expected.GetProperty("events").EnumerateArray().Select(e => $"[{string.Join(',', Numbers(e))}]"));
            assert(actualEvents == wantedEvents, $"{label}: events actual={actualEvents} expected={wantedEvents}.");
            index++;
        }
        assert(index >= 250 && covered.Count == names.Length, "The Mysterio fixture keeps every original AI leaf and CSoftSpot corpus.");
    }

    private static void Compare(Action<bool, string> assert, string label, string group, long[] actual, long[] wanted, string[]? names = null)
    {
        if (actual.Length != wanted.Length)
        {
            assert(false, $"{label}: {group} length {actual.Length} vs {wanted.Length}.");
            return;
        }
        for (int field = 0; field < wanted.Length; field++)
            assert(actual[field] == wanted[field], $"{label}: {group}.{names?[field] ?? field.ToString()} actual={actual[field]} expected={wanted[field]}.");
    }

    private static long[] Numbers(JsonElement values) => values.EnumerateArray().Select(value => value.GetInt64()).ToArray();

    private sealed class Host : IMysterioHost, IMysterioLaserHost
    {
        private const int Thrown = 1, Original = 2;
        private readonly Queue<int> script;
        private readonly int[] args, globals, player, fields;
        private readonly bool glowPresent, feetPresent, procedurePresent, whatIf;
        private readonly int[] circles;
        private readonly FixedVector3 venomVector;
        private readonly MysterioSoftSpotState?[] spotStates = new MysterioSoftSpotState?[16];
        private readonly Dictionary<MysterioSoftSpotState, (ThugMessageQueue Messages, int Elapsed)> spotHosts = [];
        private readonly int[] glowTables = new int[16];
        private readonly FixedVector3[] footPositions = new FixedVector3[2];
        private readonly ActorAngles[] footAngles = new ActorAngles[2];
        private readonly bool[] lasers = new bool[2];
        private FixedVector3 glowPosition;
        private int glowAngry, cameraSpin, bossGlobal, secondGlobal, playerAi, seed;
        private int playerAction, playerFlags;
        private readonly short[] playerRotation = new short[9];
        private MysterioSoftSpotState? subject;
        public MysterioState State { get; }
        public MysterioBrain Brain { get; }
        public List<long[]> Events { get; } = [];
        public int Unused => script.Count;
        public int Underflow { get; private set; }
        public ActorBodyMotion Body { get; } = new();
        public ThugMessageQueue Messages { get; } = new();
        public int ElapsedTicks { get; }
        public int AttackClock => globals[0];
        public int Difficulty => globals[1];
        public int AnimationId { get; private set; }
        public int AnimationFrame { get; private set; }
        public bool AnimationFinished { get; private set; }
        public ushort ItemFlags { get; set; }
        public ushort InputFlags { get; set; }
        public uint CompletionFlags { get; set; }
        public bool HasProcedures => procedurePresent;
        public FixedVector3 PlayerPosition { get; set; }
        public short PlayerHealth => (short)player[3];
        public ushort PlayerMinorRadius => (ushort)player[4];
        public int PlayerActionState { get => playerAction; set => playerAction = value; }
        public bool VibrationEnabled => globals[2] != 0;
        public int PlayerFlags { get => playerFlags; set => playerFlags = value; }

        public Host(JsonElement input)
        {
            args = Ints(input, "args"); globals = Ints(input, "globals"); player = Ints(input, "player"); fields = Ints(input, "fields");
            int[] world = Ints(input, "world");
            glowPresent = world[0] != 0; feetPresent = world[1] != 0; procedurePresent = world[2] != 0; circles = world[3..];
            whatIf = globals[3] != 0;
            script = new(Ints(input, "script"));
            seed = input.GetProperty("seed").GetInt32();
            secondGlobal = globals[4];
            PlayerPosition = new(player[0], player[1], player[2]);
            venomVector = new(player[0] + 1, player[1] + 2, player[2] + 3);
            playerAction = player[5]; playerFlags = player[6];
            playerAi = player[7] != 0 ? Thrown : Original;
            State = new((ushort)fields[48], 0, 0);
            Brain = new(State, this);
            int[] f = fields;
            State.AiState = f[0]; State.AiSubstate = f[1]; State.Field328 = f[2]; State.SoftSpotHealth = f[3]; State.Field35C = f[4];
            State.XaPlayedMask = f[5]; State.AttackDelay = f[6]; State.PlayerLevel = f[7]; State.PreviousHook = new(f[8], f[9], f[10]);
            State.PreviousHookClock = f[11]; State.SummonTimer = f[12]; State.Field390 = f[13]; State.LaserTimer = f[14];
            State.XaIdleTimer = f[15]; State.XaCooldown = f[16]; State.XaResponseTimer = f[17]; State.XaResponseKind = f[18];
            State.DeathPulseNode = f[19]; State.EyeNodes[0] = f[20]; State.EyeNodes[1] = f[21]; State.EyeNodes[2] = f[22];
            State.LaserSound = f[23]; State.GrabTaunt = f[24]; State.TauntAlternate = f[25]; State.DeathStartY = f[26];
            State.SavedPlayerFlags = f[27]; State.Field1F8 = f[28]; State.Flags218 = unchecked((uint)f[29]); CompletionFlags = unchecked((uint)f[30]);
            State.DeathGroundY = f[31]; State.Health = (short)f[32]; InputFlags = (ushort)f[33]; ItemFlags = (ushort)f[34];
            AnimationId = (ushort)f[35]; AnimationFrame = (short)f[36]; AnimationFinished = f[37] != 0; ElapsedTicks = f[38];
            Body.Position = new(f[39], f[40], f[41]); Body.Angles = new((short)f[42], (short)f[43], (short)f[44]);
            State.ScaleX = (short)f[45]; State.ScaleY = (short)f[46]; State.ScaleZ = (short)f[47];
            State.HasHeadGlow = glowPresent;
            State.PlayerAiReplaced = player[7] != 0;
            JsonElement[] spots = input.GetProperty("spots").EnumerateArray().ToArray();
            for (int slot = 0; slot < spots.Length; slot++)
            {
                int[] row = spots[slot].EnumerateArray().Select(v => v.GetInt32()).ToArray();
                MysterioSoftSpotState spot = Spot(row[1..]);
                spotStates[slot] = spot;
                if (row[0] != 0) State.SoftSpots[slot] = spot;
            }
            foreach (int code in Ints(input, "messages")) Messages.Enqueue(new ThugMessage(code, null));
            if (args[0] is >= 0 and < 16 && spotStates[args[0] & 15] is { } target)
            {
                ThugMessageQueue queue = spotHosts[target].Messages;
                foreach (int code in Ints(input, "spotMessages").Reverse()) queue.Enqueue(new ThugMessage(code, null));
            }
            if (glowPresent)
                for (int c = 0; c < 2; c++) { circle136[c] = circles[c * 2]; circle140[c] = circles[c * 2 + 1]; circle248[c] = circles[c * 2 + 1]; }
        }

        private MysterioSoftSpotState Spot(int[] row)
        {
            var spot = new MysterioSoftSpotState(State, (short)row[0], (ushort)row[11], row[1])
            {
                BodyFlags = (ushort)row[2], MinorRadius = (short)row[3], ItemFlags = (ushort)row[4], PulseStep = row[5], Pulse = row[6],
                Field194 = row[7], BehaviorFlags = unchecked((uint)row[8]), Colour = unchecked((uint)row[9]),
                Position = new(row[12], row[13], row[14]), Angles = new((short)row[15], (short)row[16], (short)row[17])
            };
            spotHosts[spot] = (new ThugMessageQueue(), row[10]);
            return spot;
        }

        public long Call(int function)
        {
            switch (function)
            {
                case 0: Brain.Advance(); return 0;
                case 1: Brain.CheckOnSpideyLevel(); return 0;
                case 2: Brain.PlayXAPlease(); return 0;
                case 3: Brain.KickAttack(); return 0;
                case 4: Brain.StompAttack(); return 0;
                case 5: Brain.GrabAttack(); return 0;
                case 6: Brain.SwipeAttack(); return 0;
                case 7: Brain.FireBoobies(); return 0;
                case 8: Brain.DieMyst(); return 0;
                case 9: return Brain.SnapSpideyToHand() ? 1 : 0;
                case 10: Brain.ThrowSpidey(args[0] != 0); return 0;
                case 11: return Brain.MonitorAttack(args[0], ((short)args[1], (short)args[2], (short)args[3]), 75 + args[0]) ? 1 : 0;
                case 12: Brain.RotateToOptimalAttackAngle(args[0], args[1]); return 0;
                case 13:
                    subject = spotStates[args[0]];
                    return SpotBrain(subject!).Hit(new ActorHit((byte)args[1], 0, args[3], (ushort)args[2], default));
                case 14:
                    subject = spotStates[args[0]];
                    SpotBrain(subject!).Advance();
                    return 0;
                case 15:
                    subject = new MysterioSoftSpotState(State, (short)args[1], (ushort)args[2], args[0]) { BodyFlags = 0, ItemFlags = 0, MinorRadius = 0 };
                    spotHosts[subject] = (new ThugMessageQueue(), 0);
                    MysterioSoftSpotBrain.Construct(subject, new SpotHost(this, subject));
                    return 0;
                case 16:
                    laser = new MysterioLaser(1) { Damage = (short)args[2], HasImpact = args[3] != 0, Impact = new(11, 22, 33) };
                    return laser.SetPos(this, Body.Position, new((short)args[0], (short)args[1], 5)) ? 1 : 0;
                case 17:
                {
                    var links = new List<MysterioBrain.Link>();
                    for (int count = Pop(), index = 0; index < count; index++)
                    {
                        int node = Pop(), type = Pop();
                        links.Add(new((ushort)node, type));
                    }
                    subject = new MysterioSoftSpotState(State, 0, 0, 0) { BodyFlags = 0, ItemFlags = 0, MinorRadius = 0 };
                    MysterioBrain.Construct(State, this, links, SetSecondPhaseGlobal);
                    return 0;
                }
                default: throw new InvalidDataException($"Unknown Mysterio fixture function {function}.");
            }
        }

        private MysterioSoftSpotBrain SpotBrain(MysterioSoftSpotState spot) => new(spot, new SpotHost(this, spot));

        public long[] Fields() =>
        [
            State.AiState, State.AiSubstate, State.Field328, State.SoftSpotHealth, State.Field35C, State.XaPlayedMask, State.AttackDelay,
            State.PlayerLevel, State.PreviousHook.X, State.PreviousHook.Y, State.PreviousHook.Z, State.PreviousHookClock, State.SummonTimer,
            State.Field390, State.LaserTimer, State.XaIdleTimer, State.XaCooldown, State.XaResponseTimer, State.XaResponseKind,
            State.DeathPulseNode, State.EyeNodes[0], State.EyeNodes[1], State.EyeNodes[2], State.LaserSound, State.GrabTaunt,
            State.TauntAlternate, State.DeathStartY, State.SavedPlayerFlags, State.Field1F8, State.Flags218, CompletionFlags,
            State.DeathGroundY, State.Health, InputFlags, ItemFlags, (ushort)AnimationId, (short)AnimationFrame, AnimationFinished ? 1 : 0,
            ElapsedTicks, Body.Position.X, Body.Position.Y, Body.Position.Z, Body.Angles.X, Body.Angles.Y, Body.Angles.Z,
            State.ScaleX, State.ScaleY, State.ScaleZ, (ushort)fields[48]
        ];

        public long[] Spot(int slot) => State.SoftSpots[slot] is { } spot ? [1, .. SpotFields(spot)] : [0];
        public long[] Subject() => SpotFields(subject ?? spotStates[args[0] & 15] ??
            new MysterioSoftSpotState(State, 0, 0, 0) { BodyFlags = 0, ItemFlags = 0 });

        private long[] SpotFields(MysterioSoftSpotState spot) =>
        [
            spot.Health, spot.Index, (ushort)spot.BodyFlags, spot.MinorRadius, spot.ItemFlags, spot.PulseStep, spot.Pulse, spot.Field194,
            spot.BehaviorFlags, spot.Colour, spotHosts.TryGetValue(spot, out var h) ? h.Elapsed : 0, spot.Node,
            spot.Position.X, spot.Position.Y, spot.Position.Z, spot.Angles.X, spot.Angles.Y, spot.Angles.Z
        ];

        public long[] Player() =>
        [
            PlayerPosition.X, PlayerPosition.Y, PlayerPosition.Z, playerFlags, playerAi, playerAction, State.PlayerAiReplaced ? 1 : 0,
            .. playerRotation.Select(v => (long)v)
        ];

        public long[] Globals() => [cameraSpin, bossGlobal, secondGlobal, lasers[0] ? 1 : 0, lasers[1] ? 1 : 0, State.HasHeadGlow ? 1 : 0];

        public long[] Glow()
        {
            var result = new List<long> { glowPosition.X, glowPosition.Y, glowPosition.Z, glowAngry };
            result.AddRange(glowTables.Select(v => (long)v));
            for (int c = 0; c < 2; c++) result.AddRange([circle136[c], circle140[c], circle248[c]]);
            return result.ToArray();
        }

        private readonly int[] circle136 = new int[2], circle140 = new int[2], circle248 = new int[2];

        private MysterioLaser? laser;

        public long[] Laser()
        {
            if (laser is null) return new long[5 + 18 + 3];
            var result = new List<long> { laser.Active ? 1 : 0, laser.HasImpact ? 1 : 0, laser.Impact.X, laser.Impact.Y, laser.Impact.Z };
            for (int ribbon = 0; ribbon < 2; ribbon++)
                foreach (FixedVector3 point in laser.Points) result.AddRange([point.X, point.Y, point.Z]);
            result.AddRange(laser.InnerColours.Select(colour => (long)colour));
            return result.ToArray();
        }

        public MysterioLaserWorldHit? TraceWorld(FixedVector3 start, FixedVector3 end)
        {
            Event(43, start.X, start.Y, start.Z, end.X, end.Y, end.Z, 1);
            if (Pop() == 0) return null;
            FixedVector3 position = new(Pop(), Pop(), Pop());
            return new(position, new((short)Pop(), (short)Pop(), (short)Pop()));
        }
        public FixedVector3? PlayerSphereHit(FixedVector3 start, FixedVector3 end)
        {
            Event(21, start.X, start.Y, start.Z, end.X, end.Y, end.Z, 4096, 1);
            if (Pop() == 0) return null;
            return new FixedVector3(Pop(), Pop(), Pop());
        }
        public void ImpactFlash(FixedVector3 position, int size, bool steep, byte red, byte green, byte blue, byte kind) =>
            Event(44, position.X, position.Y, position.Z, size, steep ? 1 : 0, red, green, blue, kind);
        public void Spark(FixedVector3 position, FixedVector3 normal) =>
            Event(45, position.X, position.Y, position.Z, normal.X, normal.Y, normal.Z);

        public long[] Feet() =>
        [
            footPositions[0].X, footPositions[0].Y, footPositions[0].Z, footAngles[0].X, footAngles[0].Y, footAngles[0].Z,
            footPositions[1].X, footPositions[1].Y, footPositions[1].Z, footAngles[1].X, footAngles[1].Y, footAngles[1].Z
        ];

        private int Pop()
        {
            if (script.Count != 0) return script.Dequeue();
            Underflow++;
            return 0;
        }

        private void Event(params long[] values) => Events.Add(values);

        public int Random(int bound)
        {
            Event(1, bound, seed);
            int value = bound <= 0 ? 0 : seed % bound;
            seed++;
            return value;
        }
        public void ExecuteProcedures() { Event(29); Event(30); }
        public bool PlayerCanTalk() { Event(4); return (byte)Pop() != 0; }
        public void HitPlayer(ActorHit hit) =>
            Event(17, hit.Flags, hit.AttackKind, hit.Damage, hit.Direction.X, hit.Direction.Y, hit.Direction.Z);
        public bool PlayerSphereHit(FixedVector3 start, FixedVector3 end, int radiusScale)
        {
            Event(21, start.X, start.Y, start.Z, end.X, end.Y, end.Z, radiusScale, 1);
            return Pop() != 0;
        }
        public void RunAnimation(int animation, int frame)
        {
            Event(5, animation, frame);
            AnimationId = (ushort)animation; AnimationFrame = (short)frame; AnimationFinished = false;
        }
        public void CycleAnimation(int animation)
        {
            Event(6, animation);
            AnimationId = (ushort)animation; AnimationFinished = false;
        }
        public void Neutralize() => Event(7);
        public void DoPhysics() => Event(27, 0);
        public void BuildTransform() => Event(28, 0);
        public void AttachPlayerLookAt(uint completionMask, int rate, int tolerance) => Event(8, completionMask, rate, tolerance, 1);
        public void AttachLookAtYaw(int yaw, uint completionMask, int rate, int tolerance) => Event(9, yaw, completionMask, rate, tolerance);
        public void AttachStateSwitchMessage(int message) => Event(10, message);
        public FixedVector3 HookPosition(ActorHook hook)
        {
            int part = hook.PartIndex;
            Event(11, part, hook.X, hook.Y, hook.Z);
            return Body.Position + new FixedVector3(hook.X * 16 + part * 7, hook.Y * 16 + part * 5, hook.Z * 16 + part * 3);
        }
        public ActorAngles PartAngles(int part)
        {
            Event(12, part);
            return new((short)(part * 100 + 7), (short)(part * 200 + 11), (short)(part * 300 + 13));
        }
        public int GroundHeight(FixedVector3 position, int above, int below)
        {
            Event(22, position.X, position.Y, position.Z, above, below);
            return Pop();
        }
        public void SendPulse(int node) => Event(23, (short)node);
        public bool PlayXA(int bank, int track, int priority) { Event(2, bank, track, priority); return (byte)Pop() != 0; }
        public void AttachPlayerXA(int bank, int track) => Event(3, 1, bank, track);
        public void SetXAVolume(int volume) => Event(24, volume);
        public int PlaySoundAt(int sound, FixedVector3 position) { Event(14, sound, position.X, position.Y, position.Z); return 77; }
        public int PlaySound(int sound) { Event(15, sound, 0x3FFF); return 55; }
        public void StopSound(int handle) => Event(16, handle);
        public void ShakeCamera(FixedVector3 position) => Event(18, 1, position.X, position.Y, position.Z, 0);
        public int ActuatorTime(int controller, int actuator) { Event(19, controller, actuator); return (ushort)Pop(); }
        public void ActuatorOn(int controller, int duration, int actuator, int strength) => Event(20, controller, duration, actuator, strength);
        public void BeginBossCamera() { Event(32, 17); cameraSpin = 511; Event(33, 4, 8, 4); bossGlobal = 1; }
        public MysterioSoftSpotState CreateSoftSpot(short health, ushort node, int index)
        {
            Event(35, health, node, index);
            var spot = new MysterioSoftSpotState(State, health, node, index) { BodyFlags = 0, ItemFlags = 0, MinorRadius = 0 };
            spotHosts[spot] = (new ThugMessageQueue(), 0);
            return spot;
        }
        public bool FootPresent(int foot) => feetPresent;
        public void PlaceFoot(int foot, FixedVector3 position, ActorAngles angles)
        {
            footPositions[foot] = position; footAngles[foot] = angles;
        }
        public void BeginHeadGlowAnger() { glowAngry = 1; Event(34, 1, 255, 50, 0); }
        public void HeadGlowAngry(ReadOnlySpan<int> firstTable, ReadOnlySpan<int> secondTable)
        {
            firstTable.CopyTo(glowTables); secondTable.CopyTo(glowTables.AsSpan(8));
            if (!whatIf)
            {
                for (int c = 0; c < 2; c++)
                {
                    if (circle140[c] == 0) circle136[c] *= 2;
                    circle140[c] = 1;
                }
            }
            else circle248[0] = 1;
        }
        public void PlaceHeadGlow(FixedVector3 position) => glowPosition = position;
        public void DeleteHeadGlow() => Event(42, 1);
        public void StompEffect(FixedVector3 position) => Event(13, position.X, position.Y, position.Z);
        public bool FireLaser(int laser, FixedVector3 origin, ActorAngles direction)
        {
            if (!lasers[laser]) { Event(36); lasers[laser] = true; }
            Event(37, laser, 20, origin.X, origin.Y, origin.Z, direction.X, direction.Y, direction.Z);
            return Pop() != 0;
        }
        public void SetSecondPhaseGlobal(int value) => secondGlobal = value;
        public void PlayerPlaySingleAnimation(int animation) => Event(25, 1, animation, 0);
        public void PlayerPriorToDistanceAttack() => Event(26, 1, venomVector.X, venomVector.Y, venomVector.Z);
        public void ReplacePlayerAi(bool thrownByMysterio) =>
            playerAi = thrownByMysterio ? Thrown : (State.PlayerAiReplaced ? Original : 0);
        public void SetPlayerRotation(FixedVector3 column0, FixedVector3 column1, FixedVector3 column2)
        {
            playerRotation[0] = (short)column0.X; playerRotation[3] = (short)column0.Y; playerRotation[6] = (short)column0.Z;
            playerRotation[1] = (short)column1.X; playerRotation[4] = (short)column1.Y; playerRotation[7] = (short)column1.Z;
            playerRotation[2] = (short)column2.X; playerRotation[5] = (short)column2.Y; playerRotation[8] = (short)column2.Z;
        }

        private sealed class SpotHost(Host owner, MysterioSoftSpotState spot) : IMysterioSoftSpotHost
        {
            public ThugMessageQueue Messages => owner.spotHosts[spot].Messages;
            public int ElapsedTicks => owner.spotHosts[spot].Elapsed;
            public int Difficulty => owner.Difficulty;
            public int Random(int bound) => owner.Random(bound);
            public void InitializeModel(string name) => owner.Event(40, name == "softeyes" ? 1 : 0);
            public void BuildTransform() => owner.Event(28, 1);
            public void CreateDamageEffect() => owner.Event(38);
            public void Die() => owner.Event(39, 1);
        }

        private static int[] Ints(JsonElement input, string name) => input.GetProperty(name).EnumerateArray().Select(v => v.GetInt32()).ToArray();
    }
}
