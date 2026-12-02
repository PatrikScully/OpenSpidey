using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.DocOck;

/// <summary>The four Ock tentacles: Bezier ribbons over model hooks, claw bodies and swept collision points.</summary>
public static class OckArms
{
    public const int PointCount = 19;
    public const int HalfPointCount = 10;
    /// <summary>First hook of arms 0..3 for CDocOc (0x435E40); CSuperDocOck (0x4CD7A0) uses one less.</summary>
    private static readonly int[] DocOckFirstHook = [18, 32, 25, 39];

    public static int FirstHook(int arm, bool superOck) => DocOckFirstHook[arm] - (superOck ? 1 : 0);

    /// <summary>CDocOc_BuildArms (0x435E40) / CSuperDocOck_BuildArms (0x4CD7A0): two seven-hook Bezier halves per arm, then claws.</summary>
    public static void Build(FixedVector3[][] arms, OckClaw[] claws, FixedVector3 position, int step, bool superOck,
        Func<int, FixedVector3> dynamicHook)
    {
        ArgumentNullException.ThrowIfNull(arms);
        ArgumentNullException.ThrowIfNull(claws);
        ArgumentNullException.ThrowIfNull(dynamicHook);
        Span<FixedVector3> control = stackalloc FixedVector3[4];
        for (int arm = 0; arm < 4; arm++)
        {
            int first = FirstHook(arm, superOck);
            for (int half = 0; half < 2; half++)
            {
                for (int index = 0; index < 4; index++)
                    control[index] = (dynamicHook(first + half * 3 + index) - position) >> 12;
                Bezier(control, HalfPointCount, arms[arm].AsSpan(half * 9), position, step);
            }
        }
        for (int arm = 3; arm >= 0; arm--)
        {
            FixedVector3 tip = arms[arm][18];
            AimAngles aim = FixedAim.Calculate(arms[arm][17], tip);
            claws[arm] = new(tip, new(aim.Pitch, aim.Yaw, 0));
        }
    }

    /// <summary>The cubic Bezier at 0x438B50 (CDocOc) / 0x4D09E0 (CSuperDocOck); control points are whole-unit offsets.</summary>
    public static void Bezier(ReadOnlySpan<FixedVector3> control, int count, Span<FixedVector3> output, FixedVector3 position, int step)
    {
        output[0] = (control[0] << 12) + position;
        output[count - 1] = (control[3] << 12) + position;
        if (unchecked((uint)(count - 1)) <= 1) return;
        int t = 0;
        for (int index = 1; index <= count - 2; index++)
        {
            t = unchecked(t + step);
            int u = unchecked(4096 - t);
            int uu = unchecked(u * u) >> 12;
            int weight = unchecked(u * uu) >> 12;
            int x = 0, y = 0, z = 0;
            for (int term = 0; term < 4; term++)
            {
                x = unchecked(x + weight * control[term].X);
                z = unchecked(z + weight * control[term].Z);
                y = unchecked(y + weight * control[term].Y);
                weight = term switch
                {
                    0 => unchecked(3 * t * uu) >> 12,
                    1 => unchecked(t * (unchecked(3 * t * u) >> 12)) >> 12,
                    2 => unchecked(t * (unchecked(t * t) >> 12)) >> 12,
                    _ => weight
                };
            }
            output[index] = new(unchecked(position.X + x), unchecked(y + position.Y), unchecked(z + position.Z));
        }
    }

    /// <summary>CDocOc_TrackArm (0x435580) and its inlined copies: arm mask, fresh buffer and the bit-31 first-frame marker.</summary>
    public static void Track(uint[] masks, FixedVector3[]?[] buffers, int arm, int count, uint mask)
    {
        if ((uint)arm >= (uint)masks.Length) throw new ArgumentOutOfRangeException(nameof(arm), "Bad arm");
        masks[arm] = mask;
        buffers[arm] = null;
        if (count != 0)
        {
            buffers[arm] = new FixedVector3[count];
            masks[arm] |= 0x80000000;
        }
    }

    /// <summary>CDocOc_DoArmCollision (0x4353A0): sweeps each tracked ribbon point from its previous position.</summary>
    public static void Collide(uint[] masks, FixedVector3[]?[] buffers, uint[] hits, FixedVector3[][] arms, FixedVector3 position,
        Func<FixedVector3, FixedVector3, int, bool> sweepHitsPlayer)
    {
        ArgumentNullException.ThrowIfNull(sweepHitsPlayer);
        for (int arm = 0; arm < masks.Length; arm++)
        {
            hits[arm] = 0;
            if (masks[arm] == 0) continue;
            int slot = 0;
            for (int point = 0; point < PointCount; point++)
            {
                uint bit = 1u << point;
                if ((masks[arm] & bit) == 0) continue;
                FixedVector3[] buffer = buffers[arm] ??
                    throw new InvalidOperationException("Ock arm tracks points without a CDocOc_TrackArm buffer.");
                if (slot >= buffer.Length) throw new InvalidOperationException("Ock arm mask tracks more points than its buffer holds.");
                if ((int)masks[arm] >= 0)
                {
                    int distance = FixedVectorMath.OriginalSquareRoot(Squared((buffer[slot] - position) >> 12));
                    int scale = SweepScale(distance);
                    if (sweepHitsPlayer(buffer[slot], arms[arm][point], scale)) hits[arm] |= bit;
                }
                buffer[slot++] = arms[arm][point];
            }
            masks[arm] &= 0x7FFFFFFF;
        }
    }

    /// <summary>The arm sphere scale from the 0x549FB0 table: 8092 within 400 units, 3092 beyond 700, linear between.</summary>
    public static int SweepScale(int distance)
    {
        const int near = 400, far = 700, nearScale = 8092, farScale = 3092;
        if (distance >= far) return farScale;
        if (distance <= near) return nearScale;
        return nearScale + (distance - near) * (farScale - nearScale) / (far - near);
    }

    /// <summary>The LineToSphere call with dword_5FBEF0 set: any MechList body inside the swept box is touched.</summary>
    public static bool SweepTouches(FixedVector3 start, FixedVector3 end, int scale, ActorLaserBody player) =>
        ActorLaserCollision.CheckBodies(start, end, [player], radiusScale: scale, ignoreRadius: true) is not null;

    private static int Squared(FixedVector3 value) =>
        unchecked(value.X * value.X + value.Y * value.Y + value.Z * value.Z);

    public static ActorHook Hook(int part) => new(0, 0, 0, checked((ushort)part));
}
