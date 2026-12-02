using System.Buffers.Binary;
using System.Text.Json;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.DocOck;
using OpenSpidey.Core.Actors.SuperOck;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Missions;

/// <summary>CDocOc/CSuperDocOck AI frames and leaves replayed against tools/reference_ock_ai_vectors.py captures.</summary>
internal static class OckAiTests
{
    private static readonly string[][] Names =
    [
        ["Hit", "TakeHit", "PlayIdleOrGloatAnim", "Initialise", "SelectAttack", "SweepAttack", "ThreeArmStrike", "SingleArmJabs",
         "SixPointJabs", "HangAndGetBeaten", "ZeroArmStandardAttack", "PlaySounds", "TrackArm", "DoArmCollision", "Bezier",
         "RunScript", "Intro", "AI", "BuildArms"],
        ["Hit", "DoPhysics", "PlaySounds", "PlayIdleOrGloatAnim", "GetNextTargetNode", "CreateExplosion", "SweepAttack",
         "ThreePointStrike", "Jabs128", "Jabs512", "HangAndGetBeaten", "SlamAttack", "TrackArm", "Bezier", "RunScript", "AI",
         "BuildArms"]
    ];

    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(OckAiTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.ock-ai.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        string[][] fieldNames = document.RootElement.GetProperty("fields").EnumerateArray()
            .Select(table => table.EnumerateArray().Select(name => name.GetString()!).ToArray()).ToArray();
        int index = 0;
        var covered = new HashSet<(int, int)>();
        foreach (JsonElement test in document.RootElement.GetProperty("cases").EnumerateArray())
        {
            JsonElement input = test.GetProperty("input"), expected = test.GetProperty("expected");
            int boss = input.GetProperty("boss").GetInt32(), function = input.GetProperty("fn").GetInt32();
            covered.Add((boss, function));
            var host = new Host(input, fieldNames[boss]);
            long result = host.Call(function);
            string label = $"{(boss == 0 ? "CDocOc" : "CSuperDocOck")}::{Names[boss][function]} case{index}";
            long[] wanted = Numbers(expected.GetProperty("fields"));
            for (int field = 0; field < wanted.Length; field++)
            {
                long actual = host.Read(fieldNames[boss][field]);
                assert(actual == wanted[field], $"{label}: {fieldNames[boss][field]} actual={actual} expected={wanted[field]}.");
            }
            assert(result == expected.GetProperty("ret").GetInt64(), $"{label}: result {result} vs {expected.GetProperty("ret").GetInt64()}.");
            assert(host.Unused == expected.GetProperty("unused").GetInt32() && host.Underflow == expected.GetProperty("underflow").GetInt32(),
                $"{label}: scripted ground heights consumed differently (unused {host.Unused}, underflow {host.Underflow}).");
            foreach ((string name, long[] actual) in host.Extras())
            {
                string actualText = string.Join(',', actual), wantedText = string.Join(',', Numbers(expected.GetProperty(name)));
                assert(actualText == wantedText, $"{label}: {name} actual=[{actualText}] expected=[{wantedText}].");
            }
            string actualEvents = string.Join(' ', host.Events.Select(e => $"[{string.Join(',', e)}]"));
            string wantedEvents = string.Join(' ', expected.GetProperty("events").EnumerateArray().Select(e => $"[{string.Join(',', Numbers(e))}]"));
            assert(actualEvents == wantedEvents, $"{label}: events actual={actualEvents} expected={wantedEvents}.");
            index++;
        }
        assert(index >= 400 && covered.Count == Names[0].Length + Names[1].Length,
            "The Ock AI fixture keeps every original CDocOc and CSuperDocOck leaf, AI frame and helper corpus.");
    }

    private static long[] Numbers(JsonElement values) => values.EnumerateArray().Select(value => value.GetInt64()).ToArray();

    private sealed class Switch(int mode)
    {
        public int Mode { get; set; } = mode;
    }

    private sealed class Host : IDocOckHost, ISuperOckHost
    {
        private readonly int boss;
        private readonly int[] arguments;
        private readonly int[] globals;
        private readonly Queue<int> pops;
        private readonly TriggerNode[] nodes;
        private readonly byte[] script;
        private readonly List<Switch> switches = [];
        private readonly DocOckState? doc;
        private readonly SuperOckState? super;
        private readonly bool ribbonsGiven;
        private int seed, messages, trapWeb, cameraSpin, cameraRadius, bossRelated;
        private long[] bezier = [];

        public List<long[]> Events { get; } = [];
        public ActorBodyMotion Body { get; } = new();
        public int AnimationId { get; private set; }
        public int AnimationFrame { get; private set; }
        public bool AnimationFinished { get; private set; }
        public int ElapsedTicks { get; private set; }
        public ushort ItemFlags { get; set; }
        public ushort PendingSignals { get; set; }
        public int Unused => pops.Count;
        public int Underflow { get; private set; }

        public Host(JsonElement input, string[] fields)
        {
            boss = input.GetProperty("boss").GetInt32();
            arguments = Ints(input.GetProperty("arg"));
            globals = Ints(input.GetProperty("globals"));
            int[] values = Ints(input.GetProperty("fields"));
            int nodeField = Array.IndexOf(fields, "Node");
            if (boss == 0) doc = new DocOckState(0, 0, 0);
            else super = new SuperOckState(nodeField >= 0 ? values[nodeField] : 0, 0, 0);
            foreach (int mode in Ints(input.GetProperty("switches"))) switches.Add(new Switch(mode));
            if (doc is not null && input.GetProperty("clear_switch_slots").GetInt32() == 0)
                for (int index = 0; index < switches.Count && index < 4; index++) doc.Switches[index] = switches[index];
            int[] history = Ints(input.GetProperty("history"));
            if (doc is not null)
                for (int index = 0; index < 30; index++) doc.PositionHistory[index] = new(history[3 * index], history[3 * index + 1], history[3 * index + 2]);
            int[] words = Ints(input.GetProperty("script"));
            script = new byte[(words.Length + 8) * 2];
            for (int index = 0; index < words.Length + 8; index++)
                BinaryPrimitives.WriteInt16LittleEndian(script.AsSpan(index * 2), index < words.Length ? (short)words[index] : (short)0xFF);
            nodes = input.GetProperty("nodes").EnumerateArray()
                .Select((bytes, id) => { byte[] data = bytes.EnumerateArray().Select(b => (byte)b.GetInt32()).ToArray();
                    return new TriggerNode((ushort)id, BinaryPrimitives.ReadUInt16LittleEndian(data), 0, data); }).ToArray();
            foreach (JsonElement block in input.GetProperty("blocks").EnumerateArray())
            {
                int[] words2 = Ints(block);
                Blocks.Add(new OckCommandBlock(words2[0], words2[2..]));
            }
            int arm = 0;
            foreach (JsonElement buffer in input.GetProperty("buffers").EnumerateArray())
            {
                if (buffer.ValueKind != JsonValueKind.Null)
                {
                    int[] flat = Ints(buffer);
                    var vectors = new FixedVector3[flat.Length / 3];
                    for (int k = 0; k < vectors.Length; k++) vectors[k] = new(flat[3 * k], flat[3 * k + 1], flat[3 * k + 2]);
                    Buffers[arm] = vectors;
                }
                arm++;
            }
            JsonElement ribbons = input.GetProperty("ribbons");
            if (ribbons.ValueKind != JsonValueKind.Null)
            {
                ribbonsGiven = true;
                int[] flat = Ints(ribbons);
                for (int a = 0; a < 4; a++)
                    for (int point = 0; point < 19; point++)
                        Arms[a][point] = new(flat[57 * a + 3 * point], flat[57 * a + 3 * point + 1], flat[57 * a + 3 * point + 2]);
            }
            pops = new(Ints(input.GetProperty("pops")));
            seed = input.GetProperty("seed").GetInt32();
            for (int field = 0; field < fields.Length; field++) Write(fields[field], values[field]);
        }

        private List<OckCommandBlock> Blocks => doc?.CommandBlocks ?? super!.CommandBlocks;
        private FixedVector3[]?[] Buffers => doc?.ArmBuffers ?? super!.ArmBuffers;
        private FixedVector3[][] Arms => doc?.ArmPoints ?? super!.ArmPoints;
        private static int[] Ints(JsonElement values) => values.EnumerateArray().Select(value => unchecked((int)value.GetInt64())).ToArray();

        public long Call(int function)
        {
            ActorHit hit = new((byte)arguments[0], 0, arguments[1], unchecked((ushort)arguments[2]), new(arguments[3], arguments[4], arguments[5]));
            if (doc is not null)
            {
                var brain = new DocOckBrain(doc, this, script);
                switch (function)
                {
                    case 0: return brain.Hit(hit);
                    case 1: brain.TakeHit(); break;
                    case 2: brain.PlayIdleOrGloatAnim(); break;
                    case 3: brain.Initialise(); break;
                    case 4: brain.SelectAttack(); break;
                    case 5: brain.SweepAttack(); break;
                    case 6: brain.ThreeArmStrike(); break;
                    case 7: brain.SingleArmJabs(); break;
                    case 8: brain.SixPointJabs(); break;
                    case 9: brain.HangAndGetBeaten(); break;
                    case 10: brain.ZeroArmStandardAttack(); break;
                    case 11: brain.PlaySounds(); break;
                    case 12: OckArms.Track(doc.ArmMasks, doc.ArmBuffers, arguments[0], arguments[1], unchecked((uint)arguments[2])); break;
                    case 13: OckArms.Collide(doc.ArmMasks, doc.ArmBuffers, doc.ArmHits, doc.ArmPoints, Body.Position, ArmSweepHitsPlayer); break;
                    case 14: RunBezier(doc.Field518); break;
                    case 15: brain.RunScript(); break;
                    case 16: brain.Intro(); break;
                    case 17: brain.Advance(); break;
                    case 18: brain.BuildArms(); break;
                    default: throw new InvalidDataException($"Unknown CDocOc fixture function {function}.");
                }
                return 0;
            }
            var ock = new SuperOckBrain(super!, this, script);
            switch (function)
            {
                case 0: return ock.Hit(hit);
                case 1: ock.DoPhysics(); break;
                case 2: ock.PlaySounds(); break;
                case 3: ock.PlayIdleOrGloatAnim(); break;
                case 4: ock.GetNextTargetNode(); break;
                case 5: ock.CreateExplosion(arguments[0]); break;
                case 6: ock.SweepAttack(); break;
                case 7: ock.ThreePointStrike(); break;
                case 8: ock.Jabs(11, 1, 0x40000); break;
                case 9: ock.Jabs(16, 6, 0x7E000); break;
                case 10: ock.HangAndGetBeaten(); break;
                case 11: ock.SlamAttack(); break;
                case 12: OckArms.Track(super!.ArmMasks, super.ArmBuffers, arguments[0], arguments[1], unchecked((uint)arguments[2])); break;
                case 13: RunBezier(super!.Field39C); break;
                case 14: ock.RunScript(); break;
                case 15: ock.Advance(); break;
                case 16:
                    OckArms.Build(super!.ArmPoints, super.Claws, Body.Position, super.Field39C, superOck: true, DynamicHookPosition);
                    super.ArmsBuilt = true;
                    break;
                default: throw new InvalidDataException($"Unknown CSuperDocOck fixture function {function}.");
            }
            return 0;
        }

        private void RunBezier(int step)
        {
            var control = new FixedVector3[4];
            for (int index = 0; index < 4; index++) control[index] = new(arguments[3 * index], arguments[3 * index + 1], arguments[3 * index + 2]);
            int count = arguments[12];
            var output = new FixedVector3[count];
            OckArms.Bezier(control, count, output, Body.Position, step);
            bezier = output.SelectMany(point => new long[] { point.X, point.Y, point.Z }).ToArray();
        }

        public IEnumerable<(string, long[])> Extras()
        {
            var history = new List<long>();
            if (doc is not null) foreach (FixedVector3 entry in doc.PositionHistory) history.AddRange([entry.X, entry.Y, entry.Z]);
            yield return ("history", history.ToArray());
            var blocks = new List<long>();
            foreach (OckCommandBlock block in Blocks) { blocks.Add(block.Type); blocks.Add(block.Data.Length + 3); blocks.AddRange(block.Data.Select(v => (long)v)); }
            yield return ("blocks", blocks.ToArray());
            var buffers = new List<long>();
            foreach (FixedVector3[]? buffer in Buffers)
            {
                if (buffer is null) { buffers.Add(-1); continue; }
                buffers.Add(buffer.Length);
                foreach (FixedVector3 point in buffer) buffers.AddRange([point.X, point.Y, point.Z]);
            }
            yield return ("buffers", buffers.ToArray());
            bool built = doc?.ArmsBuilt ?? super!.ArmsBuilt;
            yield return ("arms", built || ribbonsGiven ? Arms.SelectMany(arm => arm.SelectMany(p => new long[] { p.X, p.Y, p.Z })).ToArray() : []);
            OckClaw[] claws = doc?.Claws ?? super!.Claws;
            yield return ("claws", built ? claws.SelectMany(c => new long[] { c.Position.X, c.Position.Y, c.Position.Z, c.Angles.X, c.Angles.Y, c.Angles.Z }).ToArray() : []);
            yield return ("bezier", bezier);
            yield return ("switches", switches.Select(s => (long)s.Mode).ToArray());
            yield return ("camera", [cameraSpin, cameraRadius, bossRelated]);
        }

        public long Read(string name) => name switch
        {
            "ItemFlags" => ItemFlags, "Signals" => PendingSignals,
            "PosX" => Body.Position.X, "PosY" => Body.Position.Y, "PosZ" => Body.Position.Z,
            "AngX" => Body.Angles.X, "AngY" => Body.Angles.Y, "AngZ" => Body.Angles.Z,
            "VelX" => Body.Velocity.X, "VelY" => Body.Velocity.Y, "VelZ" => Body.Velocity.Z,
            "AngVelX" => Body.AngularVelocity.X, "AngVelY" => Body.AngularVelocity.Y, "AngVelZ" => Body.AngularVelocity.Z,
            "AngAccX" => Body.AngularAcceleration.X, "AngAccY" => Body.AngularAcceleration.Y, "AngAccZ" => Body.AngularAcceleration.Z,
            "Animation" => (ushort)AnimationId, "Frame" => (short)AnimationFrame, "Finished" => AnimationFinished ? 1 : 0,
            "Elapsed" => ElapsedTicks, "Messages" => (uint)messages, "TrapWeb" => (uint)trapWeb,
            _ => doc is not null ? ReadDoc(doc, name) : ReadSuper(super!, name)
        };

        private static long ReadDoc(DocOckState s, string name) => name switch
        {
            "State" => s.AiState, "Substate" => s.AiSubstate, "Reg0" => s.Registers[0], "Reg1" => s.Registers[1],
            "Reg2" => s.Registers[2], "Reg3" => s.Registers[3], "AnimSpeed" => s.AnimationSpeed, "Health" => s.Health,
            "MinorRadius" => s.MinorRadius, "BodyFlags" => s.BodyFlags & 0xFFFF, "CombatFlags" => s.CombatFlags, "ShadowY" => s.ShadowY,
            "Field21E" => (short)s.Field21E, "Field324" => s.Field324, "Field328X" => s.Field328.X, "Field328Y" => s.Field328.Y,
            "Field328Z" => s.Field328.Z, "CeilingLatch" => s.CeilingCameraLatch, "ScriptRunning" => s.ScriptRunning,
            "ScriptClock" => s.ScriptClock, "ScriptReading" => s.ScriptReading, "ScriptCursor" => s.ScriptCursor,
            "Field4B0" => s.Field4B0, "SkipNode" => s.SkipNode, "Field4B8" => s.Field4B8, "Field4BC" => s.Field4BC,
            "Field4C0" => s.Field4C0, "SoundFlags" => s.SoundFlags, "Field4EC" => s.Field4EC, "Field4F0" => s.Field4F0,
            "Field4F4" => s.Field4F4, "Field4F8" => s.Field4F8, "Field518" => s.Field518, "Mask0" => s.ArmMasks[0],
            "Mask1" => s.ArmMasks[1], "Mask2" => s.ArmMasks[2], "Mask3" => s.ArmMasks[3], "Hit0" => s.ArmHits[0],
            "Hit1" => s.ArmHits[1], "Hit2" => s.ArmHits[2], "Hit3" => s.ArmHits[3], "Stage" => s.Stage, "Field554" => s.Field554,
            "Field558" => s.Field558, "Field55C" => s.Field55C, "Field568" => s.Field568, "LinkX" => s.LinkPosition.X,
            _ => throw new InvalidDataException($"Unknown CDocOc fixture field {name}.")
        };

        private static long ReadSuper(SuperOckState s, string name) => name switch
        {
            "State" => s.AiState, "Substate" => s.AiSubstate, "Reg0" => s.Registers[0], "Reg1" => s.Registers[1],
            "Reg2" => s.Registers[2], "Reg3" => s.Registers[3], "AnimSpeed" => s.AnimationSpeed, "Health" => s.Health,
            "MinorRadius" => s.MinorRadius, "BodyFlags" => s.BodyFlags & 0xFFFF, "CombatFlags" => s.CombatFlags, "ShadowY" => s.ShadowY,
            "Field21E" => (short)s.Field21E, "TargetX" => s.TargetPosition.X, "TargetY" => s.TargetPosition.Y,
            "TargetZ" => s.TargetPosition.Z, "ScriptRunning" => s.ScriptRunning, "ScriptClock" => s.ScriptClock,
            "ScriptReading" => s.ScriptReading, "ScriptCursor" => s.ScriptCursor, "Field34C" => s.Field34C, "SkipNode" => s.SkipNode,
            "Field354" => s.Field354, "Field355" => s.Field355, "Field358" => s.Field358, "Field35C" => s.Field35C,
            "Electrified" => s.ElectrifiedEffectCreated ? 1 : 0, "SoundFlags" => s.SoundFlags, "Field368" => s.Field368,
            "Field36C" => s.Field36C, "Field370" => s.Field370, "Field374" => s.Field374, "Field378" => s.Field378,
            "Field37C" => s.Field37C, "Field39C" => s.Field39C, "Mask0" => s.ArmMasks[0], "Mask1" => s.ArmMasks[1],
            "Mask2" => s.ArmMasks[2], "Mask3" => s.ArmMasks[3], "Hit0" => s.ArmHits[0], "Hit1" => s.ArmHits[1],
            "Hit2" => s.ArmHits[2], "Hit3" => s.ArmHits[3], "Field3D4" => s.Field3D4, "Field3D8" => s.Field3D8,
            "Field3E0" => s.Field3E0, "Field3EC" => s.Field3EC, "Node" => (ushort)s.SourceNode,
            _ => throw new InvalidDataException($"Unknown CSuperDocOck fixture field {name}.")
        };

        private void Write(string name, int value)
        {
            switch (name)
            {
                case "ItemFlags": ItemFlags = (ushort)value; return;
                case "Signals": PendingSignals = (ushort)value; return;
                case "PosX": Body.Position = Body.Position with { X = value }; return;
                case "PosY": Body.Position = Body.Position with { Y = value }; return;
                case "PosZ": Body.Position = Body.Position with { Z = value }; return;
                case "AngX": Body.Angles = Body.Angles with { X = (short)value }; return;
                case "AngY": Body.Angles = Body.Angles with { Y = (short)value }; return;
                case "AngZ": Body.Angles = Body.Angles with { Z = (short)value }; return;
                case "VelX": Body.Velocity = Body.Velocity with { X = value }; return;
                case "VelY": Body.Velocity = Body.Velocity with { Y = value }; return;
                case "VelZ": Body.Velocity = Body.Velocity with { Z = value }; return;
                case "AngVelX": Body.AngularVelocity = Body.AngularVelocity with { X = (short)value }; return;
                case "AngVelY": Body.AngularVelocity = Body.AngularVelocity with { Y = (short)value }; return;
                case "AngVelZ": Body.AngularVelocity = Body.AngularVelocity with { Z = (short)value }; return;
                case "AngAccX": Body.AngularAcceleration = Body.AngularAcceleration with { X = (short)value }; return;
                case "AngAccY": Body.AngularAcceleration = Body.AngularAcceleration with { Y = (short)value }; return;
                case "AngAccZ": Body.AngularAcceleration = Body.AngularAcceleration with { Z = (short)value }; return;
                case "Animation": AnimationId = (ushort)value; return;
                case "Frame": AnimationFrame = (short)value; return;
                case "Finished": AnimationFinished = value != 0; return;
                case "Elapsed": ElapsedTicks = value; return;
                case "Messages": messages = value; return;
                case "TrapWeb": trapWeb = value; return;
            }
            if (doc is not null) WriteDoc(doc, name, value);
            else WriteSuper(super!, name, value);
        }

        private static void WriteDoc(DocOckState s, string name, int v)
        {
            switch (name)
            {
                case "State": s.AiState = v; break; case "Substate": s.AiSubstate = v; break;
                case "Reg0": s.Registers[0] = (short)v; break; case "Reg1": s.Registers[1] = (short)v; break;
                case "Reg2": s.Registers[2] = (short)v; break; case "Reg3": s.Registers[3] = (short)v; break;
                case "AnimSpeed": s.AnimationSpeed = v; break; case "Health": s.Health = (short)v; break;
                case "MinorRadius": s.MinorRadius = (ushort)v; break; case "BodyFlags": s.BodyFlags = (ushort)v; break;
                case "CombatFlags": s.CombatFlags = (uint)v; break; case "ShadowY": s.ShadowY = v; break;
                case "Field21E": s.Field21E = (short)v; break; case "Field324": s.Field324 = v; break;
                case "Field328X": s.Field328 = s.Field328 with { X = v }; break; case "Field328Y": s.Field328 = s.Field328 with { Y = v }; break;
                case "Field328Z": s.Field328 = s.Field328 with { Z = v }; break; case "CeilingLatch": s.CeilingCameraLatch = (byte)v; break;
                case "ScriptRunning": s.ScriptRunning = (byte)v; break; case "ScriptClock": s.ScriptClock = v; break;
                case "ScriptReading": s.ScriptReading = (byte)v; break; case "ScriptCursor": s.ScriptCursor = v; break;
                case "Field4B0": s.Field4B0 = v; break; case "SkipNode": s.SkipNode = v; break;
                case "Field4B8": s.Field4B8 = v; break; case "Field4BC": s.Field4BC = v; break;
                case "Field4C0": s.Field4C0 = v; break; case "SoundFlags": s.SoundFlags = (uint)v; break;
                case "Field4EC": s.Field4EC = v; break; case "Field4F0": s.Field4F0 = (uint)v; break;
                case "Field4F4": s.Field4F4 = v; break; case "Field4F8": s.Field4F8 = v; break;
                case "Field518": s.Field518 = v; break;
                case "Mask0": s.ArmMasks[0] = (uint)v; break; case "Mask1": s.ArmMasks[1] = (uint)v; break;
                case "Mask2": s.ArmMasks[2] = (uint)v; break; case "Mask3": s.ArmMasks[3] = (uint)v; break;
                case "Hit0": s.ArmHits[0] = (uint)v; break; case "Hit1": s.ArmHits[1] = (uint)v; break;
                case "Hit2": s.ArmHits[2] = (uint)v; break; case "Hit3": s.ArmHits[3] = (uint)v; break;
                case "Stage": s.Stage = v; break; case "Field554": s.Field554 = v; break;
                case "Field558": s.Field558 = v; break; case "Field55C": s.Field55C = v; break;
                case "Field568": s.Field568 = v; break; case "LinkX": s.LinkPosition = s.LinkPosition with { X = v }; break;
                default: throw new InvalidDataException($"Unknown CDocOc fixture field {name}.");
            }
        }

        private static void WriteSuper(SuperOckState s, string name, int v)
        {
            switch (name)
            {
                case "State": s.AiState = v; break; case "Substate": s.AiSubstate = v; break;
                case "Reg0": s.Registers[0] = (short)v; break; case "Reg1": s.Registers[1] = (short)v; break;
                case "Reg2": s.Registers[2] = (short)v; break; case "Reg3": s.Registers[3] = (short)v; break;
                case "AnimSpeed": s.AnimationSpeed = v; break; case "Health": s.Health = (short)v; break;
                case "MinorRadius": s.MinorRadius = (ushort)v; break; case "BodyFlags": s.BodyFlags = (ushort)v; break;
                case "CombatFlags": s.CombatFlags = (uint)v; break; case "ShadowY": s.ShadowY = v; break;
                case "Field21E": s.Field21E = (short)v; break;
                case "TargetX": s.TargetPosition = s.TargetPosition with { X = v }; break;
                case "TargetY": s.TargetPosition = s.TargetPosition with { Y = v }; break;
                case "TargetZ": s.TargetPosition = s.TargetPosition with { Z = v }; break;
                case "ScriptRunning": s.ScriptRunning = (byte)v; break; case "ScriptClock": s.ScriptClock = v; break;
                case "ScriptReading": s.ScriptReading = (byte)v; break; case "ScriptCursor": s.ScriptCursor = v; break;
                case "Field34C": s.Field34C = v; break; case "SkipNode": s.SkipNode = v; break;
                case "Field354": s.Field354 = (byte)v; break; case "Field355": s.Field355 = (byte)v; break;
                case "Field358": s.Field358 = v; break; case "Field35C": s.Field35C = v; break;
                case "Electrified": s.ElectrifiedEffectCreated = v != 0; break; case "SoundFlags": s.SoundFlags = (uint)v; break;
                case "Field368": s.Field368 = v; break; case "Field36C": s.Field36C = v; break;
                case "Field370": s.Field370 = v; break; case "Field374": s.Field374 = v; break;
                case "Field378": s.Field378 = v; break; case "Field37C": s.Field37C = v; break;
                case "Field39C": s.Field39C = v; break;
                case "Mask0": s.ArmMasks[0] = (uint)v; break; case "Mask1": s.ArmMasks[1] = (uint)v; break;
                case "Mask2": s.ArmMasks[2] = (uint)v; break; case "Mask3": s.ArmMasks[3] = (uint)v; break;
                case "Hit0": s.ArmHits[0] = (uint)v; break; case "Hit1": s.ArmHits[1] = (uint)v; break;
                case "Hit2": s.ArmHits[2] = (uint)v; break; case "Hit3": s.ArmHits[3] = (uint)v; break;
                case "Field3D4": s.Field3D4 = v; break; case "Field3D8": s.Field3D8 = v; break;
                case "Field3E0": s.Field3E0 = v; break; case "Field3EC": s.Field3EC = v; break;
                case "Node": break;
                default: throw new InvalidDataException($"Unknown CSuperDocOck fixture field {name}.");
            }
        }

        private int Pop()
        {
            if (pops.Count != 0) return pops.Dequeue();
            Underflow++;
            return 0;
        }

        private TriggerNode Node(int node) => (uint)node < (uint)nodes.Length ? nodes[node] :
            throw new InvalidDataException($"Fixture trigger node {node} is missing.");

        public int Difficulty => globals[0];
        public bool FastForwardRequested => globals[1] != 0;
        public bool SpeechBusy => globals[2] != 0;
        public bool CameraPresent => globals[3] != 0;
        public bool PlayerPresent => true;
        public FixedVector3 PlayerPosition => new(globals[4], globals[5], globals[6]);
        public short PlayerHealth => (short)globals[7];
        public bool PlayerSynthesizingInput => globals[8] != 0;
        public int PlayerInputSuppression => globals[9];
        public bool PlayerOnCeiling => globals[10] != 0;
        public bool PlayerCrawling => globals[11] != 0;
        public bool HasMessages => messages != 0;
        public bool TrapWebHandleSet => trapWeb != 0;
        public IReadOnlyList<object> ControlSwitches => switches;
        public int TriggerNodeCount => nodes.Length;

        public int Random(int bound)
        {
            Events.Add([1, bound]);
            int value = bound <= 0 ? 0 : seed % bound;
            seed++;
            return value;
        }
        public void RunAnimation(int animation)
        {
            Events.Add([5, animation, 0]);
            AnimationId = (ushort)animation;
            AnimationFrame = 0;
            AnimationFinished = false;
        }
        public void PlayPositionalSound(int sound) => PlayPositionalSound(sound, Body.Position);
        public void PlayPositionalSound(int sound, FixedVector3 position) => Events.Add([6, sound, position.X, position.Y, position.Z]);
        public void PlayPositionSpeech(int bank, int slot) => Events.Add([10, bank, slot, 0, 1]);
        public void PlaySpeech(int bank, int slot, int priority) => Events.Add([11, bank, slot, priority]);
        public void HitPlayer(ActorHit hit) =>
            Events.Add([14, hit.Flags, hit.AttackKind, hit.Damage, hit.Direction.X, hit.Direction.Y, hit.Direction.Z]);
        public bool ArmSweepHitsPlayer(FixedVector3 start, FixedVector3 end, int radiusScale) =>
            OckArms.SweepTouches(start, end, radiusScale, new ActorLaserBody(this, PlayerPosition, (ushort)globals[12], (uint)globals[13]));
        public void SetCameraHorizontalDistance(ushort distance, ushort duration) => Events.Add([21, distance, duration]);
        public void SetCameraVerticalDistance(short distance, ushort duration) => Events.Add([22, distance, duration]);
        public void BeginBossCamera()
        {
            Events.Add([23, 17]);
            cameraSpin = 127;
            cameraRadius = 128;
            Events.Add([24, 4, 8, 4]);
            bossRelated = 1;
        }
        public int SwitchState(object control) => ((Switch)control).Mode;
        public void FlickSwitch(object control)
        {
            var target = (Switch)control;
            Events.Add([26, switches.IndexOf(target)]);
            if (target.Mode == 1) target.Mode = 2;
            else if (target.Mode == 2) target.Mode = 1;
        }
        public void BurstTrapWeb()
        {
            Events.Add([32]);
            if (trapWeb != 0) Events.Add([29]);
        }
        public void ReleaseTrapWebHandle() => trapWeb = 0;
        public void CleanUpMessages() => Events.Add([31]);
        public void BuildTransform() => Events.Add([33]);
        public FixedVector3 DynamicHookPosition(int part) => Body.Position +
            new FixedVector3(part * 28672 - 50000, part * part * 3000 - 40000, part % 5 * 20000 - part * 1500);
        public ushort TriggerNodeType(int node) => Node(node).TypeCode;
        public short TriggerNodeSubtype(int node) => BinaryPrimitives.ReadInt16LittleEndian(Node(node).Data.Span[2..]);
        public ushort TriggerNodeValue(int node)
        {
            TriggerNode trigger = Node(node);
            return BinaryPrimitives.ReadUInt16LittleEndian(trigger.Data.Span[(TriggerPlacement.Read(trigger).PositionOffset + 18)..]);
        }
        public FixedVector3 TriggerPosition(int node)
        {
            TriggerPosition position = TriggerPlacement.Read(Node(node)).Position;
            return new FixedVector3(position.X, position.Y, position.Z) << 12;
        }
        public IReadOnlyList<ushort> TriggerLinks(int node) => MissionRuntime.ReadLinks(Node(node));
        public void PulseLinks(int node)
        {
            IReadOnlyList<ushort> links = TriggerLinks(node);
            Events.Add([37, links.Count, .. links.Select(link => (long)link)]);
        }
        public void SendPulseToNode(int node) => Events.Add([28, node]);
        public int GroundHeight(FixedVector3 position, int above, int below)
        {
            Events.Add([30, position.X, position.Y, position.Z, above, below]);
            return Pop();
        }
        public void UpdateShadow() => Events.Add([41]);
        public void CreateElectrifiedEffect() => Events.Add([40]);
        public void Die() => Events.Add([27]);
    }
}
