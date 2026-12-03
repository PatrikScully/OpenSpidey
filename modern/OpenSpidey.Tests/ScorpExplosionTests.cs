using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;

internal static class ScorpExplosionTests
{
    public static void Run(Action<bool, string> assert)
    {
        var host = new Host(groundY: -31 << 12);
        uint seed = 1;
        int Random(int bound) => bound == 0 ? 0 : unchecked((int)((seed = seed * 1103515245u + 12345u) % (uint)bound));

        FixedVector3 tip = new(-1480 << 12, -100 << 12, 839 << 12);
        FixedVector3 grounded = ScorpExplosion.Create(tip, host, Random);

        assert(grounded == tip with { Y = host.GroundY },
            "CScorpExplosion replaces tip Y with Web_GetGroundY before spawning children.");
        assert(host.GroundQueries.Count == 1 && host.GroundQueries[0] == tip,
            "Web_GetGroundY is queried once with the raw tip.");
        assert(host.Rings.Count == 2 &&
            host.Rings[0] == new ScorpTailRingRequest(grounded, 0, 4096, 2048, 350, 6, 0, 8, 30, 105) &&
            host.Rings[1] == new ScorpTailRingRequest(grounded, 0, 4096, 2048, 199, 7, 0, 8, 30, 105),
            "The two CTailRing constructions keep the shell/module argument lists.");
        assert(host.Waves.Count == 1 &&
            host.Waves[0] == new ScorpGrenadeWaveRequest(grounded, 255, 200, 0, 250, 7, 0xFFFFFFC0u, 1024),
            "CGrenadeWave keeps RGB/size/growth and the mMask/mAngle writes.");
        assert(host.Lines.Count == 10,
            "CScorpExplosion throws exactly ten CPingLines.");
        assert(host.Lines.All(line => line.DirX == -312 && line.Red == 255 && line.Green == 128 && line.Blue == 0 &&
            line.FadeRate == 50 && line.LengthMag == 200 && line.VelMag is >= 30 and < 80 && line.Position.Y == grounded.Y),
            "Ping lines keep dir.vx=-312, orange RGB, fade/length, and grounded Y.");

        seed = 1;
        for (int index = 0; index < 10; index++)
        {
            short yaw = unchecked((short)Random(4096));
            int vel = Random(50) + 30;
            (short sine, short cosine) = GameAngle.Heading(yaw);
            FixedVector3 expected = new(unchecked(tip.X - 80 * cosine), grounded.Y, unchecked(tip.Z - 16 * (5 * sine)));
            assert(host.Lines[index] == new ScorpPingLineRequest(expected, -312, yaw, 255, 128, 0, 50, 200, vel),
                $"Ping line {index} matches the 0x482F20 cos/sin table offsets and Rnd(50)+30 speed.");
        }
    }

    private sealed class Host(int groundY) : IScorpExplosionHost
    {
        public int GroundY { get; } = groundY;
        public List<FixedVector3> GroundQueries { get; } = [];
        public List<ScorpTailRingRequest> Rings { get; } = [];
        public List<ScorpGrenadeWaveRequest> Waves { get; } = [];
        public List<ScorpPingLineRequest> Lines { get; } = [];
        public int WebGroundY(FixedVector3 position) { GroundQueries.Add(position); return GroundY; }
        public void CreateTailRing(ScorpTailRingRequest request) => Rings.Add(request);
        public void CreateGrenadeWave(ScorpGrenadeWaveRequest request) => Waves.Add(request);
        public void CreatePingLine(ScorpPingLineRequest request) => Lines.Add(request);
    }
}
