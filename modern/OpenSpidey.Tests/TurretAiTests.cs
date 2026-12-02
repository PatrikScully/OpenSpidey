using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Turret;
using OpenSpidey.Core.Mathematics;

internal static class TurretAiTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(TurretAiTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.turret-ai.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int sequence = 0, frames = 0, bursts = 0, lasers = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            int[] start = test.GetProperty("start").EnumerateArray().Select(v => v.GetInt32()).ToArray();
            var host = new Host((uint)start[0], new(start[1], start[2], start[3]), (short)start[4], (byte)start[5], (ushort)start[6]);
            var state = new TurretState(1, 0x802, 0);
            TurretBrain.Construct(state, () => { });
            JsonElement[] inputs = test.GetProperty("frames").EnumerateArray().ToArray();
            JsonElement[] outputs = test.GetProperty("expected").EnumerateArray().ToArray();
            for (int frame = 0; frame < inputs.Length; frame++)
            {
                int[] i = inputs[frame].EnumerateArray().Select(v => v.GetInt32()).ToArray();
                host.Begin(i, state);
                TurretBrain.Advance(state, host, host.Random);
                long[] expected = outputs[frame].GetProperty("s").EnumerateArray().Select(v => v.GetInt64()).ToArray();
                long[][] expectedEvents = outputs[frame].GetProperty("e").EnumerateArray()
                    .Select(e => e.EnumerateArray().Select(v => v.GetInt64()).ToArray()).ToArray();
                long[] actual = host.Snapshot(state);
                bool events = host.Events.Count == expectedEvents.Length && host.Events.Zip(expectedEvents).All(p => p.First.SequenceEqual(p.Second));
                assert(actual.SequenceEqual(expected) && events,
                    $"Original PC CTurret::AI sequence {sequence} frame {frame}: actual=[{string.Join(',', actual)}] expected=[{string.Join(',', expected)}]; " +
                    $"events=[{string.Join(' ', host.Events.Select(e => string.Join(',', e)))}] expected=[{string.Join(' ', expectedEvents.Select(e => string.Join(',', e)))}].");
                bursts += host.Events.Count(e => e[0] == 4);
                lasers += host.Events.Count(e => e[0] == 13);
                frames++;
            }
            sequence++;
        }
        assert(frames >= 2000 && bursts >= 10 && lasers >= 300, "Turret AI fixture covers idle, wind-up, laser sweeps and their teardown.");
    }

    private sealed class Host : ITurretHost
    {
        private uint seed;
        private int ground, sounds;
        private short[]? joints;
        private readonly object player = new();
        private TurretPlayer? current;
        private FixedVector3 playerPosition;
        public List<long[]> Events { get; } = [];
        public ActorBodyMotion Body { get; }
        public ushort InputFlags { get; set; }
        public ushort ItemFlags { get; set; }
        public int ElapsedTicks { get; private set; }
        public uint PlayerDistance { get; private set; }
        public TurretPlayer? Player => current;
        public bool HasMessages { get; private set; }
        public bool HasJoints => joints is not null;
        public bool LaserPresent { get; private set; }

        public Host(uint seed, FixedVector3 position, short yaw, byte damp, ushort item)
        {
            this.seed = seed;
            Body = new ActorBodyMotion { Position = position, Angles = new(0, yaw, 0), AngularDamping = new(damp, unchecked((byte)(damp + 1)), damp) };
            ItemFlags = item;
        }

        public void Begin(int[] i, TurretState state)
        {
            Events.Clear();
            ElapsedTicks = i[0]; PlayerDistance = (uint)i[1];
            current = i[2] != 0 ? new TurretPlayer(player, new(i[3], i[4], i[5]), i[6] != 0, i[7] != 0) : null;
            playerPosition = new(i[3], i[4], i[5]);
            ground = i[8];
            if (i[9] != 0) InputFlags |= 1;
            if (i[10] != 0) HasMessages = true;
            if (i[11] != 0) ItemFlags = (ushort)(ItemFlags & ~4);
        }

        public long[] Snapshot(TurretState s)
        {
            var v = new List<long> { InputFlags, s.PulsesReceived, s.SignalSnapshot, s.AnimationStarted ? 1 : 0, ItemFlags,
                Body.Position.X, Body.Position.Y, Body.Position.Z, s.TargetFlags, s.Pattern, s.Subpattern, s.Counter, s.BurstIndex,
                s.SweepStart.X, s.SweepStart.Y, s.SweepStart.Z, s.SweepStep.X, s.SweepStep.Y, s.SweepStep.Z, s.LaserOn ? 1 : 0, s.LaserSound,
                s.AimPoint.X, s.AimPoint.Y, s.AimPoint.Z, ReferenceEquals(s.Target, player) ? 1 : s.Target is null ? 0 : 2,
                s.HeadAngles.X, s.HeadAngles.Y, s.HeadAngles.Z, s.HeadVelocity.X, s.HeadVelocity.Y, s.HeadVelocity.Z,
                s.HeadAcceleration.X, s.HeadAcceleration.Y, s.HeadAcceleration.Z,
                joints is null ? -99999 : joints[6], joints is null ? -99999 : joints[7], LaserPresent ? 1 : 0 };
            return v.ToArray();
        }

        public int Random(int bound)
        {
            seed = unchecked(seed * 1103515245u + 12345u);
            int result = (int)((seed >> 16) & 0x7FFF) % bound;
            Events.Add([4, bound, result]);
            return result;
        }
        public void DeleteAllMessages() { Events.Add([1, 1, 0]); HasMessages = false; }
        public void RunFirstAnimation() => Events.Add([2, 0, 0, -1]);
        public int GroundHeight(FixedVector3 position, int above, int below)
        {
            Events.Add([3, position.X, position.Y, position.Z, above, below, 0]);
            return ground;
        }
        public FixedVector3 PositionOf(object target) => ReferenceEquals(target, player) ? playerPosition : throw new InvalidOperationException("Unknown target.");
        public FixedVector3 HookPosition(int hook)
        {
            int jx = joints?[6] ?? 0, jy = joints?[7] ?? 0;
            Events.Add([5, hook]);
            FixedVector3 p = Body.Position;
            return new(p.X + hook * 28672 + jx * 16, p.Y - hook * 12288 + jy * 8, p.Z + hook * 20480 + jx);
        }
        public void BuildTransform() => Events.Add([6]);
        public void ApplyPose()
        {
            bool created = joints is null;
            joints ??= new short[12];
            Events.Add([7, created ? 1 : 0]);
        }
        public void SetHeadJoint(short pitch, short yaw) { joints![6] = pitch; joints[7] = yaw; }
        public void CreateLaser() { Events.Add([8, 100]); Events.Add([9]); LaserPresent = true; }
        public void DeleteLaser() { Events.Add([10, 1]); LaserPresent = false; }
        public void SetLaserPosition(FixedVector3 start, ActorAngles direction) =>
            Events.Add([13, start.X, start.Y, start.Z, direction.X, direction.Y, direction.Z]);
        public uint PlayPositionSound(ushort sound, FixedVector3 position)
        {
            Events.Add([11, sound, position.X, position.Y, position.Z, 0]);
            return (uint)(0x5000 + ++sounds);
        }
        public void StopSound(uint handle) => Events.Add([12, handle]);
    }
}
