using System.Text.Json;
using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Carnage;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Actors.Venom;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

/// <summary>CCarnage AI, every state leaf, Hit, Grab and TugImpulse replayed against tools/reference_carnage_ai_vectors.py captures.</summary>
internal static class CarnageAiTests
{
    private static readonly string[] Names =
    [
        "Hit", "Grab", "TugImpulse", "CheckSlideParams", "TakeHit", "DoSonicBubbleProcessing", "AI", "DoPhysics", "GettingGrabbed",
        "Initialise", "BurnInBubble", "SelectAttack", "AxeHandSlash", "DoubleAxeHandSlash", "Laugh", "ThrowBlades",
        "StretchJumpAdvance", "StretchJumpFlow", "GetYankedBySpidey", "TugWebTrapped", "GetTrapped",
        "CSymbioteBlade::CSymbioteBlade", "CSymbioteBlade_AI"
    ];

    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(CarnageAiTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.carnage-ai.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        string[] fields = document.RootElement.GetProperty("fields").EnumerateArray().Select(value => value.GetString()!).ToArray();
        int index = 0;
        var covered = new HashSet<int>();
        foreach (JsonElement test in document.RootElement.GetProperty("cases").EnumerateArray())
        {
            JsonElement input = test.GetProperty("input"), expected = test.GetProperty("expected");
            int function = input.GetProperty("fn").GetInt32();
            covered.Add(function);
            var host = new Host(input, fields);
            var brain = new CarnageBrain(host.State, host);
            long result = 0;
            long[] output = [];
            switch (function)
            {
                case 0:
                    int[] h = Ints(input.GetProperty("hit"));
                    var hit = new ActorHit((byte)h[0], 0, h[1], (ushort)h[2], new(h[3], h[4], h[5]), (short)h[6], (ushort)h[7]);
                    result = brain.Hit(ref hit);
                    output = [hit.Flags, hit.AttackKind, hit.Damage, hit.Direction.X, hit.Direction.Y, hit.Direction.Z, hit.SlideDistance, hit.SlideFrames];
                    break;
                case 1: result = brain.Grab() ? 1 : 0; break;
                case 2:
                    int[] t = Ints(input.GetProperty("tug"));
                    var direction = new FixedVector3(t[0], t[1], t[2]);
                    result = brain.TugImpulse(ref direction, input.GetProperty("path").GetInt32() != 0 ? Host.Path() : null) ? 1 : 0;
                    output = [direction.X, direction.Y, direction.Z];
                    break;
                case 3: brain.CheckSlideParams(); break;
                case 4: brain.TakeHit(); break;
                case 5: brain.DoSonicBubbleProcessing(); break;
                case 6: brain.Advance(); break;
                case 7: brain.DoPhysics(); break;
                case 8: brain.GettingGrabbed(); break;
                case 9: brain.Initialise(); break;
                case 10: brain.BurnInBubble(); break;
                case 11: brain.SelectAttack(); break;
                case 12: brain.AxeHandSlash(); break;
                case 13: brain.DoubleAxeHandSlash(); break;
                case 14: brain.Laugh(); break;
                case 15: brain.ThrowBlades(); break;
                case 16: brain.StretchJumpAdvance(); break;
                case 17: brain.StretchJumpFlow(); break;
                case 18: brain.GetYankedBySpidey(); break;
                case 19: brain.TugWebTrapped(); break;
                case 20: brain.GetTrapped(); break;
                case 21:
                    int[] b = Ints(input.GetProperty("blade"));
                    host.Blade = SymbioteBlade.Create(new(b[0], b[1], b[2]), new(b[3], b[4], b[5]), host.Random, () => host.Log(50));
                    break;
                case 22:
                    host.Blade = host.InputBlade();
                    host.Blade.Advance(new BladeHost(host));
                    break;
                default: throw new InvalidDataException($"Unknown Carnage fixture function {function}.");
            }
            string label = function >= 21 ? $"{Names[function]} case{index}" : $"CCarnage::{Names[function]} case{index}";
            long[] actual = host.Snapshot();
            long[] wanted = Numbers(expected.GetProperty("fields"));
            for (int field = 0; field < wanted.Length; field++)
                assert(actual[field] == wanted[field], $"{label}: {fields[field]} actual={actual[field]} expected={wanted[field]}.");
            assert(result == expected.GetProperty("ret").GetInt64(), $"{label}: result {result} vs {expected.GetProperty("ret").GetInt64()}.");
            long[] wantedOutput = Numbers(expected.GetProperty("out"));
            assert(output.SequenceEqual(wantedOutput),
                $"{label}: SHitInfo/direction out [{string.Join(',', output)}] vs [{string.Join(',', wantedOutput)}].");
            assert(host.Unused == expected.GetProperty("unused").GetInt32() && host.Underflow == expected.GetProperty("underflow").GetInt32(),
                $"{label}: scripted callee results consumed differently (unused {host.Unused}, underflow {host.Underflow}).");
            string actualEvents = string.Join(' ', host.Events.Select(e => $"[{string.Join(',', e)}]"));
            string wantedEvents = string.Join(' ', expected.GetProperty("events").EnumerateArray().Select(e => $"[{string.Join(',', Numbers(e))}]"));
            assert(actualEvents == wantedEvents, $"{label}: events actual={actualEvents} expected={wantedEvents}.");
            index++;
        }
        assert(index >= 200 && covered.Count == Names.Length,
            "The Carnage AI fixture keeps every original leaf, AI, Hit, Grab and TugImpulse corpus.");
    }

    private static long[] Numbers(JsonElement values) => values.EnumerateArray().Select(value => value.GetInt64()).ToArray();
    private static int[] Ints(JsonElement values) => values.EnumerateArray().Select(value => value.GetInt32()).ToArray();

    private sealed class Host : ICarnageHost
    {
        private readonly Queue<int> script;
        private readonly Dictionary<string, long> values;
        private readonly string[] fields;
        private readonly int[] globals;
        private readonly (int Kind, int Zero)[] nodes;
        private int seed;
        public SymbioteBlade? Blade { get; set; }
        public int TrailDead { get; set; }
        private int trapWeb, tugWeb, cameraSpin, cameraRadius, bossRelated, bubbleScale, bubbleFlags;
        public CarnageState State { get; } = new(1, 0, 0);
        public ActorProcedureState Actor { get; } = new(new ActorBodyMotion());
        public ActorProcedureList Procedures { get; } = new();
        public ThugMessageQueue Messages { get; } = new();
        public List<long[]> Events { get; } = [];
        public int Unused => script.Count;
        public int Underflow { get; private set; }
        public ushort ItemFlags { get; }
        public int ElapsedTicks { get; }
        public int AnimationId { get; private set; }
        public int AnimationFrame { get; private set; }
        public bool AnimationFinished { get; set; }

        public Host(JsonElement input, string[] fields)
        {
            this.fields = fields;
            long[] raw = Numbers(input.GetProperty("fields"));
            values = fields.Select((name, slot) => (name, raw[slot])).ToDictionary(pair => pair.name, pair => pair.Item2);
            globals = Ints(input.GetProperty("globals"));
            script = new Queue<int>(Ints(input.GetProperty("script")));
            seed = input.GetProperty("seed").GetInt32();
            nodes = input.GetProperty("nodes").EnumerateArray().Select(node => (node[0].GetInt32(), node[1].GetInt32())).ToArray();
            int[] codes = Ints(input.GetProperty("messages"));
            for (int message = codes.Length - 1; message >= 0; message--) Messages.Enqueue(new ThugMessage(codes[message]));

            State.AiState = I("State"); State.AiSubstate = I("Substate"); State.Field324 = I("Field324"); State.Field328 = I("Field328");
            State.ElectrifiedPresent = I("Electrified") != 0; State.Field330 = I("Field330");
            State.Field334 = new(I("Field334X"), I("Field334Y"), I("Field334Z")); State.Field340 = I("Field340");
            State.Field344 = I("Path") != 0 ? Path() : null; State.BubblePresent = I("Bubble") != 0;
            State.Field350 = I("Field350"); State.Field354 = I("Field354"); State.Field358 = I("Field358"); State.Field35C = I("Field35C");
            State.Field360 = I("Field360"); State.Field364 = I("Field364"); State.Field36C = (byte)I("Field36C");
            State.Field370 = new(I("Field370X"), I("Field370Y"), I("Field370Z")); State.Field1F8 = I("Field1F8");
            State.Field218 = (uint)values["Field218"]; State.Field21E = (short)I("Field21E");
            for (int register = 0; register < 4; register++) State.Registers[register] = (short)I($"Reg{register}");
            State.Field240 = new(I("Field240X"), I("Field240Y"), I("Field240Z")); State.LastHitKind = I("LastHitKind");
            Actor.CompletionFlags = (uint)values["Completion"]; Actor.BehaviorFlags = (uint)values["Behavior"];
            State.BodyFlags = (uint)values["BodyFlags"]; State.InputFlags = (ushort)values["InputFlags"];
            State.MinorRadius = (ushort)values["MinorRadius"]; State.HiddenParts = (uint)values["HiddenParts"];
            State.Health = (short)I("Health"); ItemFlags = (ushort)values["ItemFlags"];
            ActorBodyMotion body = Actor.Body;
            body.Position = new(I("PosX"), I("PosY"), I("PosZ"));
            body.Velocity = new(I("VelX"), I("VelY"), I("VelZ"));
            body.Angles = new((short)I("AngleX"), (short)I("AngleY"), (short)I("AngleZ"));
            body.AngularVelocity = new((short)I("AngVelX"), (short)I("AngVelY"), (short)I("AngVelZ"));
            body.AngularAcceleration = new((short)I("AngAccX"), (short)I("AngAccY"), (short)I("AngAccZ"));
            AnimationId = I("Animation"); AnimationFrame = I("Frame"); AnimationFinished = I("Finished") != 0;
            ElapsedTicks = I("Elapsed"); trapWeb = I("TrapWeb"); tugWeb = I("TugWeb");
            cameraSpin = I("CameraSpin"); cameraRadius = I("CameraRadius"); bossRelated = I("BossRelated");
            bubbleScale = I("BubbleScale"); bubbleFlags = I("BubbleFlags"); TrailDead = I("TrailDead");
        }

        /// <summary>The harness's eight-point yank path.</summary>
        public static FixedVector3[] Path() =>
            Enumerable.Range(0, 8).Select(i => new FixedVector3((i * 100) << 12, 50 << 12, (-30 * i) << 12)).ToArray();

        public SymbioteBlade InputBlade()
        {
            var blade = new SymbioteBlade
            {
                Position = new(I("BladePosX"), I("BladePosY"), I("BladePosZ")), Velocity = new(I("BladeVelX"), I("BladeVelY"), I("BladeVelZ")),
                Angles = new((short)I("BladeAngleX"), (short)I("BladeAngleY"), (short)I("BladeAngleZ")),
                Straight = I("BladeStraight") != 0, CurveStep = I("BladeStep"), CurveSteps = I("BladeSteps"), CurveStepDelta = I("BladeDelta")
            };
            for (int point = 0; point < 4; point++)
                blade.ControlPoints[point] = new(I($"BladeP{point}X"), I($"BladeP{point}Y"), I($"BladeP{point}Z"));
            return blade;
        }
        public int BladeElapsed => I("BladeElapsed");

        private int I(string name) => (int)values[name];
        public int Pop()
        {
            if (script.Count == 0) { Underflow++; return 0; }
            return script.Dequeue();
        }
        public void Log(params long[] values) => Events.Add(values);

        public long[] Snapshot()
        {
            ActorBodyMotion body = Actor.Body;
            var current = new Dictionary<string, long>
            {
                ["State"] = State.AiState, ["Substate"] = State.AiSubstate, ["Field324"] = State.Field324, ["Field328"] = State.Field328,
                ["Electrified"] = State.ElectrifiedPresent ? 1 : 0, ["Field330"] = State.Field330,
                ["Field334X"] = State.Field334.X, ["Field334Y"] = State.Field334.Y, ["Field334Z"] = State.Field334.Z,
                ["Field340"] = State.Field340, ["Path"] = State.Field344 is null ? 0 : 1, ["Bubble"] = State.BubblePresent ? 1 : 0,
                ["Field350"] = State.Field350, ["Field354"] = State.Field354, ["Field358"] = State.Field358, ["Field35C"] = State.Field35C,
                ["Field360"] = State.Field360, ["Field364"] = State.Field364, ["Field36C"] = State.Field36C,
                ["Field370X"] = State.Field370.X, ["Field370Y"] = State.Field370.Y, ["Field370Z"] = State.Field370.Z,
                ["Field1F8"] = State.Field1F8, ["Field218"] = State.Field218, ["Field21E"] = State.Field21E,
                ["Reg0"] = State.Registers[0], ["Reg1"] = State.Registers[1], ["Reg2"] = State.Registers[2], ["Reg3"] = State.Registers[3],
                ["Field240X"] = State.Field240.X, ["Field240Y"] = State.Field240.Y, ["Field240Z"] = State.Field240.Z,
                ["LastHitKind"] = State.LastHitKind, ["Completion"] = Actor.CompletionFlags, ["Behavior"] = Actor.BehaviorFlags,
                ["BodyFlags"] = (ushort)State.BodyFlags, ["InputFlags"] = State.InputFlags, ["MinorRadius"] = State.MinorRadius,
                ["HiddenParts"] = State.HiddenParts, ["Health"] = State.Health, ["ItemFlags"] = ItemFlags,
                ["PosX"] = body.Position.X, ["PosY"] = body.Position.Y, ["PosZ"] = body.Position.Z,
                ["VelX"] = body.Velocity.X, ["VelY"] = body.Velocity.Y, ["VelZ"] = body.Velocity.Z,
                ["AngleX"] = body.Angles.X, ["AngleY"] = body.Angles.Y, ["AngleZ"] = body.Angles.Z,
                ["AngVelX"] = body.AngularVelocity.X, ["AngVelY"] = body.AngularVelocity.Y, ["AngVelZ"] = body.AngularVelocity.Z,
                ["AngAccX"] = body.AngularAcceleration.X, ["AngAccY"] = body.AngularAcceleration.Y, ["AngAccZ"] = body.AngularAcceleration.Z,
                ["Animation"] = AnimationId, ["Frame"] = AnimationFrame, ["Finished"] = AnimationFinished ? 1 : 0, ["Elapsed"] = ElapsedTicks,
                ["TrapWeb"] = trapWeb, ["TugWeb"] = tugWeb, ["CameraSpin"] = cameraSpin, ["CameraRadius"] = cameraRadius,
                ["BossRelated"] = bossRelated, ["BubbleScale"] = bubbleScale, ["BubbleFlags"] = bubbleFlags, ["TrailDead"] = TrailDead,
                ["BladeElapsed"] = BladeElapsed
            };
            SymbioteBlade blade = Blade ?? InputBlade();
            current["BladePosX"] = blade.Position.X; current["BladePosY"] = blade.Position.Y; current["BladePosZ"] = blade.Position.Z;
            current["BladeVelX"] = blade.Velocity.X; current["BladeVelY"] = blade.Velocity.Y; current["BladeVelZ"] = blade.Velocity.Z;
            current["BladeAngleX"] = blade.Angles.X; current["BladeAngleY"] = blade.Angles.Y; current["BladeAngleZ"] = blade.Angles.Z;
            current["BladeStraight"] = blade.Straight ? 1 : 0; current["BladeStep"] = blade.CurveStep;
            current["BladeSteps"] = blade.CurveSteps; current["BladeDelta"] = blade.CurveStepDelta;
            for (int point = 0; point < 4; point++)
            {
                current[$"BladeP{point}X"] = blade.ControlPoints[point].X;
                current[$"BladeP{point}Y"] = blade.ControlPoints[point].Y;
                current[$"BladeP{point}Z"] = blade.ControlPoints[point].Z;
            }
            return fields.Select(name => current[name]).ToArray();
        }

        public void RunAnimation(int animation)
        {
            Log(5, animation, 0);
            AnimationId = animation; AnimationFrame = 0; AnimationFinished = false;
        }
        public int Difficulty => globals[0];
        public bool WhatIf => globals[1] != 0;
        public int Random(int bound)
        {
            Log(1, bound, seed);
            int value = bound <= 0 ? 0 : seed % bound;
            seed++;
            return value;
        }
        public FixedVector3 PlayerPosition => new(globals[4], globals[5], globals[6]);
        public FixedVector3 PlayerVelocity => new(globals[7], globals[8], globals[9]);
        public ushort PlayerCollisionFlags => (ushort)globals[10];
        public short PlayerHealth => (short)globals[11];
        public short PlayerYaw => (short)globals[12];
        public uint PlayerActionState => (uint)globals[13];
        public bool PlayerIsCrawling => (byte)globals[14] != 0;
        public bool PlayerOnWall => (byte)globals[15] != 0;
        public bool PlayerOnCeiling => (byte)globals[16] != 0;
        public void HitPlayer(ActorHit hit) =>
            Log(14, hit.Flags, (hit.Flags & 2) != 0 ? hit.AttackKind : 0, hit.Damage, hit.Direction.X, hit.Direction.Y, hit.Direction.Z);
        public bool PlayerGrabUpdate(ref FixedVector3 position, ref short yaw)
        {
            Log(19);
            return (byte)Pop() != 0;
        }
        public bool SweepHitsPlayer(FixedVector3 from, FixedVector3 to)
        {
            Log(18, from.X, from.Y, from.Z, to.X, to.Y, to.Z);
            return Pop() != 0;
        }
        public int GroundHeight(FixedVector3 position)
        {
            Log(16, position.X, position.Y, position.Z);
            return Pop();
        }
        public bool LineOfSight(FixedVector3 from, FixedVector3 to)
        {
            Log(35, from.X, from.Y, from.Z, to.X, to.Y, to.Z);
            return Pop() != 0;
        }
        public CarnageLineHit? LineToItem(FixedVector3 start, FixedVector3 end)
        {
            Log(17, start.X, start.Y, start.Z, end.X, end.Y, end.Z, 1);
            if (Pop() == 0) return null;
            return new CarnageLineHit(Pop(), VenomLineProbe.Length(start, end));
        }
        public FixedVector3 GetHookPosition(ActorHook hook)
        {
            Log(24, (short)hook.PartIndex);
            return new(hook.PartIndex << 12, 7 << 12, -3 << 12);
        }
        public void BuildTransform() => Log(28);
        public void PlayPositionalSound(int sound) => Log(6, sound);
        public void PlayXa(int bank, int slot) => Log(10, bank, slot);
        public bool XaIdle => (byte)globals[2] != 0;
        public int XaCooldown => globals[3];
        public void AttachAttackMonitor(int startFrame, uint hookMask, int frames, uint completionMask) =>
            Log(11, startFrame, hookMask, frames, completionMask);
        public void AttachStateSwitchMessage(CarnageState state, int message) => Log(13, message);
        public bool WebHandleSet(bool tug) => (tug ? tugWeb : trapWeb) != 0;
        public bool BurstWeb(bool tug)
        {
            if (!WebHandleSet(tug)) return false;
            Log(33, tug ? 1 : 0);
            return true;
        }
        public void ClearWebHandle(bool tug)
        {
            if (tug) tugWeb = 0;
            else trapWeb = 0;
        }
        public int? TrapWebSegmentCount() => trapWeb != 0 ? globals[17] : null;
        public void CreateSonicBubble()
        {
            Log(40);
            bubbleScale = 0;
            bubbleFlags |= 2;
        }
        public bool SetSonicBubbleScale(int scale)
        {
            if (!State.BubblePresent) return false;
            bubbleScale = (short)scale;
            bubbleFlags |= 2;
            return true;
        }
        public void SignalControlNode(int node) => Log(41, node);
        public int TriggerNodeCount => nodes.Length;
        public ushort TriggerNodeKind(int node) => (ushort)nodes[node].Kind;
        public FixedVector3 TriggerPosition(int node) => nodes[node].Zero != 0 ? default : new(1 << 12, 2 << 12, 3 << 12);
        public void SendPulseToNode(int node) => Log(30, node);
        public void EnterBossCamera()
        {
            Log(20);
            Log(21, 16);
            cameraSpin = 63;
            cameraRadius = 128;
            Log(22, 4, 8, 4);
            bossRelated = 1;
        }
        public void SetBossCameraStationaryRadius(int radius) => cameraRadius = radius;
        public void ThrowBlade(FixedVector3 start, FixedVector3 target) =>
            Log(23, start.X, start.Y, start.Z, target.X, target.Y, target.Z);
        public void SetElectrified(bool present) => Log(present ? 25 : 26);
        public void UpdateShadow(int? groundY) => Log(27, State.Field364, ItemFlags & 1);
    }

    /// <summary>The CSymbioteBlade_AI callees, sharing the case's script, Rnd stream and event log.</summary>
    private sealed class BladeHost(Host host) : ISymbioteBladeHost
    {
        public int ElapsedTicks => host.BladeElapsed;
        public int Random(int bound) => host.Random(bound);
        public bool SweepHitsPlayer(FixedVector3 from, FixedVector3 to, out FixedVector3 contact)
        {
            host.Log(18, from.X, from.Y, from.Z, to.X, to.Y, to.Z);
            contact = default;
            if (host.Pop() == 0) return false;
            contact = new(host.Pop(), host.Pop(), host.Pop());
            return true;
        }
        public void HitPlayer(ActorHit hit) => host.HitPlayer(hit);
        public SymbioteBladeLineHit? LineToItem(FixedVector3 start, FixedVector3 end)
        {
            host.Log(17, start.X, start.Y, start.Z, end.X, end.Y, end.Z, 1);
            if (host.Pop() == 0) return null;
            var position = new FixedVector3(host.Pop(), host.Pop(), host.Pop());
            return new(position, new((short)host.Pop(), (short)host.Pop(), (short)host.Pop()));
        }
        public int WebGroundY(FixedVector3 position)
        {
            host.Log(54, position.X, position.Y, position.Z);
            return host.Pop();
        }
        public void EmitImpactFlash(FixedVector3 position) => host.Log(51);
        public void SetImpactFlashSpin(short spin) { }
        public void EmitHitSpark(FixedVector3 position) => host.Log(52);
        public void EmitWallSplat(FixedVector3 position, FixedVector3 normal) => host.Log(53, normal.X, normal.Y, normal.Z);
        public void EmitBladeSpark(FixedVector3 position, int groundY, FixedVector3 normal) =>
            host.Log(55, groundY, normal.X, normal.Y, normal.Z);
        public void UpdateTrail(FixedVector3 position) => host.Log(56, position.X, position.Y, position.Z);
        public void Retire()
        {
            host.Log(57);
            host.TrailDead = 1;
        }
    }
}
