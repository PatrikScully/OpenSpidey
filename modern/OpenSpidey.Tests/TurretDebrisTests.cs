using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Turret;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;

internal static class TurretDebrisTests
{
    private const int FrameCount = 6;

    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(TurretDebrisTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.turret-debris.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int index = 0, deaths = 0, landings = 0, steam = 0, puffs = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            string mode = test.GetProperty("mode").GetString()!;
            long[] input = test.GetProperty("input").EnumerateArray().Select(v => v.GetInt64()).ToArray();
            var expected = test.GetProperty("expected").EnumerateArray().Select(entry => (
                State: entry.GetProperty("s").EnumerateArray().Select(v => v.GetInt64()).ToArray(),
                Events: entry.GetProperty("e").EnumerateArray().Select(e => e.EnumerateArray().Select(v => v.GetInt64()).ToArray())
                    .Where(e => e[0] != 8).ToArray())).ToArray();
            var recorder = new Recorder((uint)input[0]);
            var actual = new List<(long[] State, long[][] Events)>();
            void Capture(IEnumerable<long> state) { actual.Add((state.ToArray(), recorder.Events.ToArray())); recorder.Events.Clear(); }
            switch (mode)
            {
                case "H":
                {
                    var state = new TurretState(1, 0x802, 0) { Health = (short)input[1] };
                    var host = new DeathHost(recorder, new((int)input[4], (int)input[5], (int)input[6]), new((short)input[7], (short)input[8], (short)input[9]));
                    bool result = TurretBrain.Hit(state, (byte)input[2], (ushort)input[3], host);
                    var values = new List<long> { result ? 1 : 0, state.Health, host.Allocations };
                    if (host.Chunk is { } chunk) { values.Add(1); values.AddRange(Chunk(chunk)); deaths++; }
                    if (host.Base is { } turretBase) { values.Add(2); values.AddRange(Base(turretBase)); }
                    Capture(values);
                    break;
                }
                case "C":
                {
                    int frames = (int)input[1], hitFrame = (int)input[7], frame = -1;
                    var chunk = new TurretChunkState(new((int)input[2], (int)input[3], (int)input[4]), default,
                        new((int)input[5], -1, (int)input[6]), recorder.Random);
                    recorder.Events.InsertRange(0, [[21, 1], [22, 1]]);
                    Capture(Chunk(chunk));
                    for (frame = 0; frame < frames; frame++)
                    {
                        bool alive = chunk.Alive;
                        chunk.Advance((int)input[8 + frame], (from, to) =>
                        {
                            bool hit = frame == hitFrame;
                            recorder.Events.Add([1, from.X, from.Y, from.Z, to.X, to.Y, to.Z, 1, hit ? 1 : 0]);
                            if (hit) landings++;
                            return hit;
                        });
                        if (alive && !chunk.Alive) recorder.Events.Add([24]);
                        Capture(Chunk(chunk));
                    }
                    break;
                }
                case "B":
                {
                    var turretBase = new TurretBaseState(new((int)input[2], (int)input[3], (int)input[4]), default);
                    var vents = new List<TurretSteamState>();
                    for (int frame = 0; frame < input[1]; frame++)
                    {
                        foreach (TurretSteamState vent in vents.Where(vent => vent.Alive))
                        {
                            vent.Move(FrameCount, recorder.Random);
                            if (!vent.Alive) recorder.Events.Add([25]);
                            Capture(Steam(vent));
                        }
                        TurretSteamState? created = turretBase.Advance((int)input[5 + frame], recorder.Random);
                        var values = new List<long> { turretBase.Age };
                        if (created is not null) { vents.Add(created); values.Add(1); values.AddRange(Steam(created)); steam++; }
                        Capture(values);
                    }
                    break;
                }
                case "G":
                {
                    var generator = new SmokeGeneratorState(new((int)input[2], (int)input[3], (int)input[4]), 1, 2, 128, 0, 0, 5, 20, 1000, 700)
                    { PuffWord38 = 0 };
                    var blurs = new List<MotionBlurState>();
                    for (int frame = 0; frame < input[1]; frame++)
                    {
                        foreach (MotionBlurState puff in blurs.Where(puff => puff.Alive).ToArray())
                        {
                            puff.Move(FrameCount);
                            Capture([.. Blur(puff), puff.Alive ? 0 : 1]);
                        }
                        var values = new List<long>();
                        if (generator.Alive)
                        {
                            IReadOnlyList<MotionBlurState> created = generator.Move(recorder.Random);
                            if (!generator.Alive) recorder.Events.Add([25]);
                            values.Add(generator.Age);
                            foreach (MotionBlurState puff in created) { blurs.Add(puff); values.Add(1); values.AddRange(Blur(puff)); puffs++; }
                        }
                        else values.Add(generator.Age);
                        Capture(values);
                    }
                    break;
                }
            }
            bool same = actual.Count == expected.Length && actual.Zip(expected).All(pair => pair.First.State.SequenceEqual(pair.Second.State) &&
                pair.First.Events.Length == pair.Second.Events.Length && pair.First.Events.Zip(pair.Second.Events).All(e => e.First.SequenceEqual(e.Second)));
            int bad = actual.Zip(expected).TakeWhile(pair => pair.First.State.SequenceEqual(pair.Second.State) &&
                pair.First.Events.Length == pair.Second.Events.Length).Count();
            assert(same, $"Original PC turret debris case {index} ({mode}) entry {bad}/{expected.Length} (actual {actual.Count}): " +
                (bad < actual.Count && bad < expected.Length
                    ? $"actual=[{string.Join(',', actual[bad].State)}] expected=[{string.Join(',', expected[bad].State)}] " +
                      $"events=[{string.Join(' ', actual[bad].Events.Select(e => string.Join(',', e)))}] expected=[{string.Join(' ', expected[bad].Events.Select(e => string.Join(',', e)))}]"
                    : "length mismatch"));
            index++;
        }
        assert(deaths > 5 && landings > 3 && steam > 100 && puffs > 5, "Turret debris fixture covers deaths, landings, steam vents and floor smoke.");
    }

    private static IEnumerable<long> Chunk(TurretChunkState c) =>
    [
        c.Position.X, c.Position.Y, c.Position.Z, c.Velocity.X, c.Velocity.Y, c.Velocity.Z, c.Acceleration.X, c.Acceleration.Y, c.Acceleration.Z,
        c.Lifetime, c.Angles.X, c.Angles.Y, c.Angles.Z, c.AngularVelocity.X, c.AngularVelocity.Y, c.AngularVelocity.Z,
        TurretChunkState.ModelIndex, 256, 256, 256, TurretChunkState.Type, 0, 0x200, 12, 12, 12
    ];

    private static IEnumerable<long> Base(TurretBaseState b) =>
    [
        b.Position.X, b.Position.Y, b.Position.Z, 0, 0, 0, 0, 0, 0, b.Age, b.Angles.X, b.Angles.Y, b.Angles.Z, 0, 0, 0,
        TurretBaseState.ModelIndex, 256, 256, 256, TurretBaseState.Type, 0, 0x200, 1, 1, 1
    ];

    private static IEnumerable<long> Steam(TurretSteamState s) =>
    [
        s.Position.X, s.Position.Y, s.Position.Z, s.Velocity.X, s.Velocity.Y, s.Velocity.Z, s.CodeRgb, s.AnimationStep, s.Scale, s.Angle,
        s.Age, 0, 0, 0, FrameCount, s.Frame, unchecked((sbyte)s.FrameFraction), s.PostScale, 1 + 2 * s.Frame
    ];

    private static IEnumerable<long> Blur(MotionBlurState b) =>
    [
        b.Position.X, b.Position.Y, b.Position.Z, b.Velocity.X, b.Velocity.Y, b.Velocity.Z, b.CodeRgb, 128, b.Scale, b.Angle,
        b.Age, b.Word38, b.Fade, b.Shrink, FrameCount, b.Frame, 0, b.PostScale, 1 + 2 * b.Frame
    ];

    private sealed class Recorder(uint seed)
    {
        public List<long[]> Events { get; } = [];
        public int Random(int bound)
        {
            seed = unchecked(seed * 1103515245u + 12345u);
            int result = bound != 0 ? (int)((seed >> 16) & 0x7FFF) % bound : 0;
            Events.Add([4, bound, result]);
            return result;
        }
    }

    private sealed class DeathHost(Recorder recorder, FixedVector3 position, ActorAngles angles) : ITurretDeathHost
    {
        public ActorBodyMotion Body { get; } = new() { Position = position, Angles = angles };
        public int Allocations { get; private set; }
        public TurretChunkState? Chunk { get; private set; }
        public TurretBaseState? Base { get; private set; }
        public FixedVector3 HookPosition(int hook)
        {
            recorder.Events.Add([5, hook]);
            return new(Body.Position.X + hook * 28672, Body.Position.Y - hook * 12288, Body.Position.Z + hook * 20480);
        }
        public void CreateExplosion(ExplosionModelParameters p)
        {
            Allocations++;
            recorder.Events.Add([20, p.Position.X, p.Position.Y, p.Position.Z, p.ModelName == "expgrnd" ? 1 : 0, p.ModelIndex, p.Delay,
                p.InitialScale, p.ScaleStep, p.VerticalScale, p.GrowthTicks, p.FadeRate, p.VerticalSpeed, p.VerticalSpeedRange]);
        }
        public void CreateChunk(FixedVector3 position, ActorAngles chunkAngles, FixedVector3 velocity)
        {
            Allocations++;
            recorder.Events.AddRange([[21, 1], [22, 1]]);
            Chunk = new(position, chunkAngles, velocity, recorder.Random);
        }
        public void CreateBase(FixedVector3 basePosition, ActorAngles baseAngles)
        {
            Allocations++;
            recorder.Events.AddRange([[21, 1], [22, 1]]);
            Base = new(basePosition, baseAngles);
        }
        public uint PlayPositionSound(ushort sound, FixedVector3 soundPosition)
        {
            recorder.Events.Add([11, sound, soundPosition.X, soundPosition.Y, soundPosition.Z, 0]);
            return 1;
        }
        public void Die() => recorder.Events.Add([23, 0]);
    }
}
