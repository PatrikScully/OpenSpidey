using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Turret;

/// <summary>M3dZone_LineToItem(mode1) contact: the hit position and SLineInfo Normal.Y (0x7A).</summary>
public readonly record struct TurretLaserWorldHit(FixedVector3 Position, short NormalY);

/// <summary>M3dColij_LineToSphere (0x452C30) against gPlayer's list, radius scale 4096, no exclusion.</summary>
public readonly record struct TurretLaserBodyHit(object Body, FixedVector3 Position);

public interface ITurretLaserHost
{
    /// <summary>The frame clock at 0x6B4CA8.</summary>
    uint Timer { get; }
    TurretLaserWorldHit? TraceWorld(FixedVector3 start, FixedVector3 end);
    TurretLaserBodyHit? LineToPlayer(FixedVector3 start, FixedVector3 end);
    /// <summary>The struck body's virtual Hit.</summary>
    void HitBody(object body, ActorHit hit);
    /// <summary>new CSmokeGenerator(position, 1, 2, 128, 0, 0, 5, 20, 1000, 700) with its 0x38 word cleared.</summary>
    void CreateSmoke(FixedVector3 position);
}

/// <summary>CTurretLaser (ctor 0x4E3BD0, SetPos 0x4E3DF0, Move 0x45BAC0): two sixteen-point CGouradRibbons.</summary>
public sealed class TurretLaserState
{
    public const int PointCount = 16;
    public const int Length = 4500;
    private readonly FixedVector3[] points = new FixedVector3[PointCount];
    private readonly uint[] coreColours = new uint[PointCount];
    /// <summary>The 0x3C ribbon: width 20, every point colour 0xFF.</summary>
    public IReadOnlyList<FixedVector3> Points => points;
    public const uint OuterColour = 0xFF;
    public const ushort OuterWidth = 20;
    /// <summary>The 0x40 ribbon: width 5, a fresh random grey per point on every SetPos.</summary>
    public IReadOnlyList<uint> CoreColours => coreColours;
    public const ushort CoreWidth = 5;
    /// <summary>0x44, set by SetPos and consumed by Move.</summary>
    public bool Updated { get; private set; }
    /// <summary>0x4C.</summary>
    public ushort Damage { get; } = 25;
    /// <summary>0x50, the timer of the last player hit.</summary>
    public uint LastHitTimer { get; set; }
    /// <summary>0x54 and 0x58, the smoothed floor-smoke point.</summary>
    public bool HasSmokePoint { get; private set; }
    public FixedVector3 SmokePoint { get; private set; }
    public bool Alive { get; private set; } = true;

    public TurretLaserState(Func<int, int> random)
    {
        ArgumentNullException.ThrowIfNull(random);
        RandomiseCore(random);
    }

    /// <summary>Returns true when the beam ended on the player.</summary>
    public bool SetPosition(FixedVector3 start, ActorAngles angles, ITurretLaserHost host, Func<int, int> random)
    {
        ArgumentNullException.ThrowIfNull(host); ArgumentNullException.ThrowIfNull(random);
        FixedVector3 end = start + FixedAim.Velocity(Length, new(angles.X, angles.Y));
        bool worldHit = false, playerHit = false;
        TurretLaserWorldHit? world = host.TraceWorld(start, end);
        if (world is { } contact) { end = contact.Position; worldHit = true; }
        if (host.LineToPlayer(start, end) is { } body)
        {
            end = body.Position;
            playerHit = true;
            uint timer = host.Timer;
            if (unchecked(timer - LastHitTimer) > 120)
            {
                LastHitTimer = timer;
                host.HitBody(body.Body, new ActorHit(6, 0, 27, Damage, default));
            }
        }
        else if (worldHit)
        {
            FixedVector3 smoke = end;
            if (HasSmokePoint)
            {
                int weight = random(256);
                smoke = SmokePoint + (((end - SmokePoint) * weight) >> 8);
            }
            SmokePoint = end;
            HasSmokePoint = true;
            if (world!.Value.NormalY < 0) host.CreateSmoke(smoke);
        }
        FixedVector3 step = (end - start) / (PointCount - 1);
        FixedVector3 point = start;
        for (int index = 0; index < PointCount; index++) { points[index] = point; point += step; }
        RandomiseCore(random);
        Updated = true;
        return playerHit;
    }

    /// <summary>A laser not repositioned since its last Move dies (CBit::Die).</summary>
    public void Move()
    {
        if (!Updated) Alive = false;
        Updated = false;
    }

    private void RandomiseCore(Func<int, int> random)
    {
        for (int index = 0; index < PointCount; index++)
        {
            int grey = random(256);
            coreColours[index] = unchecked((uint)(255 * grey | 65280 * grey | (255 * grey) >> 8));
        }
    }
}
