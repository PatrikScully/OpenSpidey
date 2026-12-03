using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Effects;

/// <summary>CTailRing construction arguments from CScorpExplosion (0x482F20 / shell 0x48F040).</summary>
public readonly record struct ScorpTailRingRequest(
    FixedVector3 Position, int FieldF8, int Field118, int Field11C, int Duration, int Field100,
    byte Field104, byte Field108, int Field10C, int Field110);

/// <summary>CGrenadeWave construction plus the two post-ctor writes (mMask / mAngle).</summary>
public readonly record struct ScorpGrenadeWaveRequest(
    FixedVector3 Position, byte Red, byte Green, byte Blue, int Size, int Growth, uint Mask, short Angle);

/// <summary>CPingLine construction for one of the ten sting sparks.</summary>
public readonly record struct ScorpPingLineRequest(
    FixedVector3 Position, short DirX, short DirY, int Red, int Green, int Blue, int FadeRate, int LengthMag, int VelMag);

public interface IScorpExplosionHost
{
    /// <summary>Web_GetGroundY (0x4F54A0): ground Y under the tip, or tip.Y+0x1388000 when nothing is hit.</summary>
    int WebGroundY(FixedVector3 position);
    /// <summary>new CTailRing (module 0x482D60 / shell 0x48ED80). Visual growth AI may be a no-op.</summary>
    void CreateTailRing(ScorpTailRingRequest request);
    /// <summary>new CGrenadeWave (0x43C750) then mMask/mAngle writes.</summary>
    void CreateGrenadeWave(ScorpGrenadeWaveRequest request);
    /// <summary>new CPingLine (0x439E20).</summary>
    void CreatePingLine(ScorpPingLineRequest request);
}

/// <summary>Original CScorpExplosion at 0x482F20: ground the tip, two CTailRings, one CGrenadeWave, ten CPingLines.</summary>
public static class ScorpExplosion
{
    public static FixedVector3 Create(FixedVector3 tip, IScorpExplosionHost host, Func<int, int> random)
    {
        ArgumentNullException.ThrowIfNull(host);
        ArgumentNullException.ThrowIfNull(random);
        FixedVector3 grounded = tip with { Y = host.WebGroundY(tip) };
        host.CreateTailRing(new(grounded, 0, 4096, 2048, 350, 6, 0, 8, 30, 105));
        host.CreateTailRing(new(grounded, 0, 4096, 2048, 199, 7, 0, 8, 30, 105));
        host.CreateGrenadeWave(new(grounded, 255, 200, 0, 250, 7, 0xFFFFFFC0u, 1024));
        for (int remaining = 10; remaining != 0; remaining--)
        {
            short yaw = unchecked((short)random(4096));
            (short sine, short cosine) = GameAngle.Heading(yaw);
            // PC G_RCOSSIN_TBL layout used by 0x482F20: word_610C48=cos, word_610C4A=sin.
            FixedVector3 spot = new(
                unchecked(tip.X - 80 * cosine),
                grounded.Y,
                unchecked(tip.Z - 16 * (5 * sine)));
            host.CreatePingLine(new(spot, -312, yaw, 255, 128, 0, 50, 200, random(50) + 30));
        }
        return grounded;
    }
}
