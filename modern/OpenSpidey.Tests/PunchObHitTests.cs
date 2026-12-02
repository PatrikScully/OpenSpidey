using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Actors.Simby;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;

/// <summary>Replays tools/reference_punch_ob_hit_vectors.py captures of CPunchOb::Hit and Simby_SplattyExplosion.</summary>
internal static class PunchObHitTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(PunchObHitTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.punch-ob-hit.json")
            ?? throw new InvalidOperationException("Missing the CPunchOb::Hit fixture.");
        using JsonDocument document = JsonDocument.Parse(stream);
        int hits = 0, kills = 0, chips = 0, rejected = 0, rewrites = 0;
        foreach (JsonElement test in document.RootElement.GetProperty("hits").EnumerateArray())
        {
            int[] input = Ints(test.GetProperty("input"));
            long[] expected = Longs(test.GetProperty("result"));
            var state = new PunchObState(input[13], 1)
            {
                Health = unchecked((short)input[0]), BodyFlags = unchecked((uint)input[10]),
                CombatFlags = unchecked((uint)input[12]), DeathPulseSent = unchecked((byte)input[14])
            };
            var host = new HitHost(input);
            var hit = new ActorHit(unchecked((byte)input[1]), 0, input[2], unchecked((ushort)input[3]), default);
            bool accepted = PunchObHit.Apply(state, host, ref hit);
            long[] actual = Build(accepted, state, host, hit);
            assert(actual.SequenceEqual(expected),
                $"CPunchOb::Hit case {hits}: [{string.Join(',', actual)}] expected [{string.Join(',', expected)}].");
            if (expected[0] == 0) rejected++;
            if (expected[7] == 1 && expected[14] == 16) kills++;
            if (expected[7] == 1 && expected[14] == 8) chips++;
            if ((input[1] & 2) != 0 && input[2] == 7 && input[0] > 0 && expected[2] == unchecked((ushort)input[0])) rewrites++;
            hits++;
        }

        int bursts = 0, drops = 0;
        foreach (JsonElement test in document.RootElement.GetProperty("bursts").EnumerateArray())
        {
            int[] input = Ints(test.GetProperty("input"));
            long[][] expected = test.GetProperty("events").EnumerateArray().Select(Longs).ToArray();
            var host = new BurstHost(input);
            SimbySplattyExplosion.Run(new(input[0], input[1], input[2]), new(input[3], input[4], input[5]), input[6], host);
            foreach (GlowFlashState glow in host.Glows) host.Events.Add([8, unchecked((short)glow.Angle)]);
            bool same = host.Events.Count == expected.Length && host.Events.Zip(expected).All(pair => pair.First.SequenceEqual(pair.Second));
            assert(same, $"Simby_SplattyExplosion case {bursts}: [{Describe(host.Events, expected)}].");
            drops += host.Events.Count(row => row[0] == 10);
            bursts++;
        }
        assert(hits >= 50 && kills >= 12 && chips >= 15 && rejected >= 3 && rewrites >= 4 && bursts == 8 && drops >= 30,
            "CPunchOb::Hit covers rejects, kind-7 rewrites, chips, kills, both pulse latches and the slime cone.");

        var punched = new PunchObState(9, 1) { Health = 25, BodyFlags = 0x216, CombatFlags = 2 };
        var brainHost = new BrainHost(punched) { InputFlags = 1 };
        new PunchObBrain(punched, brainHost).Advance(1);
        assert(brainHost.Calls == 1 && punched.Health == 0 && punched.IsDead && brainHost.ItemFlags == 3 &&
            punched.DeathPulseSent == 1 && brainHost.DeathScript.DeathPulseSent && brainHost.Pulses == 2 && brainHost.Count == 16,
            "CPunchOb::AI input flag 1 strikes with the body's health and the lethal splat.");
        new PunchObBrain(punched, brainHost).Advance(1);
        assert(brainHost.Calls == 2 && punched.Health == 0 && brainHost.Pulses == 2 && brainHost.Explosions == 1,
            "A later input strike sees the spent health and does not pulse or burst again.");
        brainHost.InputFlags = 0;
        new PunchObBrain(punched, brainHost).Advance(1);
        assert(brainHost.Calls == 2, "CPunchOb::AI leaves a body alone while input flag 1 is clear.");
    }

    private static long[] Build(bool accepted, PunchObState state, HitHost host, ActorHit hit)
    {
        var actual = new List<long>
        {
            accepted ? 1 : 0, state.Health, hit.Damage, unchecked((ushort)state.BodyFlags), host.ItemFlags,
            state.DeathPulseSent, host.DeathScript.DeathPulseSent ? 1 : 0, host.Exploded ? 1 : 0,
            host.Position.X, host.Position.Y, host.Position.Z, host.Direction.X, host.Direction.Y, host.Direction.Z,
            host.Count, host.Pulses.Count
        };
        actual.AddRange(host.Pulses.Select(pulse => (long)pulse));
        return actual.ToArray();
    }

    private static string Describe(List<long[]> actual, long[][] expected)
    {
        for (int i = 0; i < Math.Min(actual.Count, expected.Length); i++)
            if (!actual[i].SequenceEqual(expected[i]))
                return $"first difference at {i}: [{string.Join(',', actual[i])}] expected [{string.Join(',', expected[i])}]";
        return $"count {actual.Count} expected {expected.Length}";
    }

    private static int[] Ints(JsonElement element) => element.EnumerateArray().Select(value => value.GetInt32()).ToArray();
    private static long[] Longs(JsonElement element) => element.EnumerateArray().Select(value => value.GetInt64()).ToArray();

    private sealed class HitHost : IPunchObHitHost
    {
        public HitHost(int[] input)
        {
            Body = new()
            {
                Position = new(input[4], input[5], input[6]),
                Angles = new(unchecked((short)input[7]), unchecked((short)input[8]), unchecked((short)input[9]))
            };
            ItemFlags = unchecked((ushort)input[11]);
            DeathScript = new() { NodeId = unchecked((ushort)input[13]), DeathPulseSent = input[15] != 0 };
        }

        public ActorBodyMotion Body { get; }
        public ushort ItemFlags { get; set; }
        public ActorScriptState DeathScript { get; }
        public List<int> Pulses { get; } = [];
        public bool Exploded { get; private set; }
        public FixedVector3 Position { get; private set; }
        public FixedVector3 Direction { get; private set; }
        public int Count { get; private set; }
        public void PulseLinks() => Pulses.Add(DeathScript.NodeId);
        public void SplattyExplosion(FixedVector3 position, FixedVector3 direction, int count)
        {
            Exploded = true; Position = position; Direction = direction; Count = count;
        }
    }

    private sealed class BurstHost : ISimbyBitHost
    {
        private readonly int[] random;
        private int randomIndex;
        public BurstHost(int[] input)
        {
            Ground = input[7];
            bool moving = input[8] != 0 && (input[9] & 0x100) != 0;
            ItemVelocity = moving ? input[10] : null;
            random = input[12..];
        }

        public List<long[]> Events { get; } = [];
        public List<GlowFlashState> Glows { get; } = [];
        public int Ground { get; }
        public int? ItemVelocity { get; }
        public bool PlayerPresent => false;
        public FixedVector3 PlayerPosition => default;
        public FixedVector3 CameraPosition => default;
        public int Random(int bound)
        {
            int value = random[randomIndex++ % random.Length];
            return bound != 0 ? (int)((uint)value % (uint)bound) : 0;
        }
        public SimbyLineHit? LineToItem(FixedVector3 start, FixedVector3 end) => throw Unused();
        public SimbyGround GroundY(FixedVector3 position)
        {
            int used = ItemVelocity ?? 0;
            Events.Add([2, position.X, position.Y, position.Z, Ground, used]);
            return new(Ground, ItemVelocity);
        }
        public FixedVector3? LineToPlayer(FixedVector3 from, FixedVector3 to) => throw Unused();
        public void HitPlayer(ActorHit hit) => throw Unused();
        public void PlaySound(int sound, FixedVector3 position) => throw Unused();
        public GlowFlashState CreateGlowFlash(GlowFlashParameters parameters)
        {
            Events.Add([7, parameters.Position.X, parameters.Position.Y, parameters.Position.Z, parameters.Points,
                parameters.CentreRed, parameters.CentreGreen, parameters.CentreBlue, parameters.CentreFadeRate,
                parameters.SectionRed, parameters.SectionGreen, parameters.SectionBlue, parameters.SectionFadeRate,
                parameters.FringeWidth, parameters.WidthDelta, parameters.ReselectRadii, parameters.OddRadius, parameters.OddRange,
                parameters.EvenRadius, parameters.EvenRange, parameters.RadiusDecay, parameters.Lifetime]);
            var glow = new GlowFlashState(parameters, _ => 0);
            Glows.Add(glow);
            return glow;
        }
        public void SpawnDrop(FixedVector3 position, FixedVector3 velocity, int groundY, int itemVelocityY) =>
            Events.Add([10, position.X, position.Y, position.Z, velocity.X, velocity.Y, velocity.Z, groundY, itemVelocityY]);
        public void SpawnShotSplat(FixedVector3 position, FixedVector3 normal) => throw Unused();
        public void SpawnDropSplat(FixedVector3 position, int itemVelocityY) => throw Unused();
        public void SpawnBlob(FixedVector3 position, FixedVector3 velocity, int groundY) => throw Unused();
        private static InvalidOperationException Unused() => new("Simby_SplattyExplosion does not use this host call.");
    }

    private sealed class BrainHost(PunchObState state) : IPunchObHost, IPunchObHitHost
    {
        public ActorBodyMotion Body { get; } = new() { Angles = new(0, 1024, 0), Position = new(4096, 0, -4096) };
        public ushort ItemFlags { get; set; } = 2;
        public ushort InputFlags { get; set; }
        public int AnimationId => 0;
        public bool AnimationFinished => false;
        public bool HasMessages => false;
        public int ElapsedTicks => 2;
        public int SourceScale { get; set; } = 4096;
        public bool HasTrapWeb => false;
        public ActorScriptState DeathScript { get; } = new() { NodeId = 9 };
        public int Calls { get; private set; }
        public int Pulses { get; private set; }
        public int Explosions { get; private set; }
        public int Count { get; private set; }
        public void InitializeModel(string name) => throw Unused();
        public void AttachToSourceBaddyList() => throw Unused();
        public void RunAnimation(int animation) => throw Unused();
        public void ParseAuthoredScript() => throw Unused();
        public void DeleteAllMessages() => throw Unused();
        public void BuildTransform() { }
        public void BurstTrapWeb() => throw Unused();
        public void HitFromInput(short health) { Calls++; PunchObHit.FromInput(state, this, health); }
        public void MarkSourceBodyDead() => throw Unused();
        public void PulseLinks() => Pulses++;
        public void SplattyExplosion(FixedVector3 position, FixedVector3 direction, int count)
        {
            Explosions++; Count = count;
        }
        private static NotSupportedException Unused() => new("This CPunchOb::AI frame does not use that host call.");
    }
}
