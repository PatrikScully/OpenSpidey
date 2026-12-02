using System.Text.Json;
using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Actors.Simby;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;

internal static class SimbyFireDeathTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(SimbyFireDeathTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.simby-fire-death.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        JsonElement root = document.RootElement;
        var parts = new List<IReadOnlyList<ActorHook>>();
        foreach (JsonElement part in root.GetProperty("parts").EnumerateArray())
        {
            var vertices = new List<ActorHook>();
            foreach (JsonElement vertex in part.EnumerateArray())
                vertices.Add(new(vertex[0].GetInt16(), vertex[1].GetInt16(), vertex[2].GetInt16(), 0));
            parts.Add(vertices);
        }
        int index = 0;
        foreach (JsonElement test in root.GetProperty("cases").EnumerateArray())
        {
            JsonElement ctor = test.GetProperty("ctor");
            var host = new ReplayHost(parts, test.GetProperty("seed").GetInt32(), test.GetProperty("combat").GetUInt32())
            {
                Position = Vector(ctor, "position"),
                ItemFlags = unchecked((ushort)(ctor.GetProperty("item").GetUInt16() & ~0x408)),
                BehaviorFlags = ctor.GetProperty("behavior").GetUInt32() & ~0x1000u,
                ExtraFlags = ctor.GetProperty("extra").GetUInt32() & ~8u,
                BodyFlags = ctor.GetProperty("body").GetUInt16()
            };
            var death = new SimbyFireDeath(host);
            assert(death.Alive && death.Age == 0 && death.Phase == 0 && Same(host, ctor) && Same(death.Samples, ctor.GetProperty("samples"))
                && host.SymBurn == Vector(test, "symburn") && (host.BehaviorFlags & 0x1000) != 0,
                $"Case {index} constructor owns the burn flag and samples one hook per part.");
            if (test.GetProperty("drop").GetInt32() != 0) host.SimbyPresent = false;
            int frameIndex = 0;
            JsonElement? previous = null;
            foreach (JsonElement frame in test.GetProperty("frames").EnumerateArray())
            {
                host.BeginFrame();
                death.Move();
                bool dead = frame.GetProperty("dead").GetInt32() != 0;
                assert(!death.Alive == dead && death.Age == frame.GetProperty("age").GetInt16()
                    && death.Phase == frame.GetProperty("phase").GetInt32() && Same(host, frame)
                    && host.Pulses == frame.GetProperty("pulsed").GetInt32()
                    && Same(death.Samples, frame.GetProperty("samples"))
                    && Same(host.Embers, frame.GetProperty("embers"))
                    && SameSplats(host.Splats, frame.GetProperty("splats")),
                    $"Case {index} frame {frameIndex} diverges from CSimbyFireDeath::Move.");
                previous = frame;
                frameIndex++;
            }
            JsonElement final = previous ?? throw new InvalidOperationException("CSimbyFireDeath produced no frames.");
            if (test.GetProperty("drop").GetInt32() != 0)
                assert(!death.Alive && (host.BehaviorFlags & 0x1000) != 0 && host.Pulses == 0,
                    $"Case {index} retires without the Simby and leaves its flags alone.");
            else
                assert(!death.Alive && (host.BehaviorFlags & 0x1000) == 0 && (host.ExtraFlags & 8) == 0
                    && (host.ItemFlags & 0x408) == 0 && (host.BodyFlags & 0x40) != 0
                    && (final.GetProperty("behavior").GetUInt32() & 0x1000) == 0,
                    $"Case {index} clears BehaviorFlags 0x1000 only after the burn finishes.");
            index++;
        }
        assert(index == 6, "The fire-death oracle covers the rising burn, a missing Simby and the truncated ceiling.");
    }

    private static bool Same(ReplayHost host, JsonElement snapshot) =>
        host.Position == Vector(snapshot, "position") && host.Rgb == snapshot.GetProperty("rgb").GetInt32()
        && host.ItemFlags == snapshot.GetProperty("item").GetUInt16()
        && host.BehaviorFlags == snapshot.GetProperty("behavior").GetUInt32()
        && host.ExtraFlags == snapshot.GetProperty("extra").GetUInt32()
        && host.Field156 == snapshot.GetProperty("field156").GetInt16()
        && host.BodyFlags == snapshot.GetProperty("body").GetUInt16();

    private static bool Same(IReadOnlyList<FixedVector3> samples, JsonElement expected)
    {
        int index = 0;
        foreach (JsonElement sample in expected.EnumerateArray())
        {
            if (index >= samples.Count || samples[index] != Vector(sample)) return false;
            index++;
        }
        return index == samples.Count;
    }

    private static bool Same(IReadOnlyList<int[]> embers, JsonElement expected)
    {
        int index = 0;
        foreach (JsonElement ember in expected.EnumerateArray())
        {
            if (index >= embers.Count || embers[index][0] != ember[0].GetInt32() || embers[index][1] != ember[1].GetInt32()
                || embers[index][2] != ember[2].GetInt32() || embers[index][3] != ember[3].GetInt32()) return false;
            index++;
        }
        return index == embers.Count;
    }

    private static bool SameSplats(IReadOnlyList<SimbyMeltSplat> splats, JsonElement expected)
    {
        int index = 0;
        foreach (JsonElement splat in expected.EnumerateArray())
        {
            var position = new FixedVector3(splat[0].GetInt32(), splat[1].GetInt32(), splat[2].GetInt32());
            if (index >= splats.Count || splats[index].Center != position || splats[index].TargetScale != splat[3].GetInt32()
                || splats[index].Scale != 10 || splats[index].Substate != 0 || splats[index].ColourCode != 255
                || !splats[index].SemiTransparent || splats[index].Texture != SimbyBitTexture.WebSplat
                || splats[index].TextureFrame != 0 || splats[index].Dead || splats[index].SourceType != 21) return false;
            index++;
        }
        return index == splats.Count;
    }

    private static FixedVector3 Vector(JsonElement parent, string name) => Vector(parent.GetProperty(name));
    private static FixedVector3 Vector(JsonElement value) => new(value[0].GetInt32(), value[1].GetInt32(), value[2].GetInt32());

    /// <summary>The oracle's hook stand-in: world X is the hook X shifted 12 plus the part times 4096.</summary>
    private sealed class ReplayHost(IReadOnlyList<IReadOnlyList<ActorHook>> parts, int seed, uint combat) : ISimbyFireDeathHost
    {
        private readonly GameRandom random = new(seed);
        public bool SimbyPresent { get; set; } = true;
        public FixedVector3 Position { get; set; }
        public ushort ItemFlags { get; set; }
        public uint BehaviorFlags { get; set; }
        public uint ExtraFlags { get; set; }
        public short Field156 { get; set; }
        public int Rgb { get; set; }
        public ushort BodyFlags { get; set; } = 0x216;
        public IReadOnlyList<IReadOnlyList<ActorHook>> PartVertices => parts;
        public int Pulses { get; private set; }
        public List<int[]> Embers { get; } = [];
        public List<SimbyMeltSplat> Splats { get; } = [];
        public FixedVector3? SymBurn { get; private set; }
        public void BeginFrame() { Pulses = 0; Embers.Clear(); Splats.Clear(); }
        public int Random(int bound) => random.Next(bound);
        public FixedVector3 DynamicHookPosition(ActorHook hook) => new(
            unchecked((hook.X << 12) + (short)hook.PartIndex * 4096), hook.Y << 12, hook.Z << 12);
        public void SpawnEmber(FixedVector3 position, int scale)
        {
            _ = new FireEmber(position, scale, Random);
            Embers.Add([position.X, position.Y, position.Z, scale]);
        }
        public void SpawnMeltSplat(FixedVector3 position) => Splats.Add(new(position, Random));
        public void SpawnSymBurn(FixedVector3 position) => SymBurn = position;
        public void Die()
        {
            if ((BodyFlags & 0x40) != 0) return;
            if ((combat & 0x4000) == 0) Pulses++;
            BodyFlags |= 0x40;
            ItemFlags |= 1;
        }
    }
}
