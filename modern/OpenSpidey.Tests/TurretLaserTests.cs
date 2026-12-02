using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Turret;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

internal static class TurretLaserTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(TurretLaserTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.turret-laser.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int index = 0, hits = 0, smokes = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            var host = new Host((uint)test.GetProperty("seed").GetInt64());
            var laser = new TurretLaserState(host.Random);
            JsonElement[] calls = test.GetProperty("calls").EnumerateArray().ToArray();
            JsonElement[] outputs = test.GetProperty("expected").EnumerateArray().ToArray();
            for (int call = 0; call < calls.Length; call++)
            {
                long[] i = calls[call].EnumerateArray().Select(v => v.GetInt64()).ToArray();
                if (call != 0) host.Events.Clear();
                host.Configure(i);
                bool result = laser.SetPosition(new((int)i[0], (int)i[1], (int)i[2]), new((short)i[3], (short)i[4], (short)i[5]), host, host.Random);
                JsonElement o = outputs[call];
                var outer = new List<long>();
                var inner = new List<long>();
                for (int p = 0; p < TurretLaserState.PointCount; p++)
                {
                    FixedVector3 point = laser.Points[p];
                    outer.AddRange([point.X, point.Y, point.Z, TurretLaserState.OuterColour, TurretLaserState.OuterWidth]);
                    inner.AddRange([point.X, point.Y, point.Z, laser.CoreColours[p], TurretLaserState.CoreWidth]);
                }
                long[][] expectedEvents = o.GetProperty("e").EnumerateArray().Select(e => e.EnumerateArray().Select(v => v.GetInt64()).ToArray()).ToArray();
                bool same = (result ? 1 : 0) == o.GetProperty("r").GetInt32() && laser.Updated == (o.GetProperty("u").GetInt32() != 0) &&
                    laser.LastHitTimer == o.GetProperty("last").GetUInt32() && laser.HasSmokePoint == (o.GetProperty("smooth").GetInt32() != 0) &&
                    new long[] { laser.SmokePoint.X, laser.SmokePoint.Y, laser.SmokePoint.Z }.SequenceEqual(o.GetProperty("prev").EnumerateArray().Select(v => v.GetInt64())) &&
                    laser.Damage == o.GetProperty("damage").GetInt32() && o.GetProperty("count").GetInt32() == TurretLaserState.PointCount &&
                    outer.SequenceEqual(o.GetProperty("outer").EnumerateArray().Select(v => v.GetInt64())) &&
                    inner.SequenceEqual(o.GetProperty("inner").EnumerateArray().Select(v => v.GetInt64())) &&
                    host.Events.Count == expectedEvents.Length && host.Events.Zip(expectedEvents).All(p => p.First.SequenceEqual(p.Second));
                assert(same, $"Original PC CTurretLaser::SetPos case {index} call {call}: events=[{string.Join(' ', host.Events.Select(e => string.Join(',', e)))}] " +
                    $"expected=[{string.Join(' ', expectedEvents.Select(e => string.Join(',', e)))}] outer=[{string.Join(',', outer.Take(10))}].");
                hits += host.Events.Count(e => e[0] == 3);
                smokes += host.Events.Count(e => e[0] == 5);
                laser.Move();
            }
            index++;
        }
        assert(index >= 50 && hits > 10 && smokes > 10, "Turret laser fixture covers player hits, the 120-tick damage gate and floor smoke.");
        var dying = new TurretLaserState(_ => 0);
        dying.Move();
        assert(!dying.Alive, "A CTurretLaser not repositioned before its Move dies.");
    }

    private sealed class Host(uint seed) : ITurretLaserHost
    {
        private readonly object player = new();
        private long[] input = [];
        public List<long[]> Events { get; } = [];
        public uint Timer => (uint)input[15];
        public void Configure(long[] values) => input = values;
        public int Random(int bound)
        {
            seed = unchecked(seed * 1103515245u + 12345u);
            int result = (int)((seed >> 16) & 0x7FFF) % bound;
            Events.Add([4, bound, result]);
            return result;
        }
        public TurretLaserWorldHit? TraceWorld(FixedVector3 start, FixedVector3 end)
        {
            Events.Add([1, start.X, start.Y, start.Z, end.X, end.Y, end.Z, 1, input[6]]);
            return input[6] != 0 ? new(new((int)input[7], (int)input[8], (int)input[9]), (short)input[10]) : null;
        }
        public TurretLaserBodyHit? LineToPlayer(FixedVector3 start, FixedVector3 end)
        {
            Events.Add([2, start.X, start.Y, start.Z, end.X, end.Y, end.Z, 1, 0, 4096, input[11]]);
            return input[11] != 0 ? new(player, new((int)input[12], (int)input[13], (int)input[14])) : null;
        }
        public void HitBody(object body, ActorHit hit)
        {
            if (!ReferenceEquals(body, player)) throw new InvalidOperationException("Wrong body.");
            Events.Add([3, hit.Flags, hit.AttackKind, hit.Damage, hit.Direction.X, hit.Direction.Y, hit.Direction.Z]);
        }
        public void CreateSmoke(FixedVector3 position) =>
            Events.Add([5, position.X, position.Y, position.Z, 1, 2, 128, 0, 0, 5, 20, 1000, 700]);
    }
}
