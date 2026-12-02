using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Mysterio;

/// <summary>A world hit from M3dZone_LineToItem(.., 1) (0x4549A0): position and the SLineInfo 0x78 short normal.</summary>
public readonly record struct MysterioLaserWorldHit(FixedVector3 Position, FixedVector3 Normal);

public interface IMysterioLaserHost
{
    int AttackClock { get; }
    int Random(int bound);
    /// <summary>M3dColij_InitLineInfo + M3dZone_LineToItem(.., 1).</summary>
    MysterioLaserWorldHit? TraceWorld(FixedVector3 start, FixedVector3 end);
    /// <summary>Utils_CheckObjectCollision(start, end, &amp;hit, MechList, 0, 4096) (0x452C30).</summary>
    FixedVector3? PlayerSphereHit(FixedVector3 start, FixedVector3 end);
    /// <summary>MechList vtable slot3.</summary>
    void HitPlayer(ActorHit hit);
    /// <summary>0x43B410 impact flash (size, randomized-roll flag, rgb, blend kind).</summary>
    void ImpactFlash(FixedVector3 position, int size, bool steep, byte red, byte green, byte blue, byte kind);
    /// <summary>new CMysterioLaserSpark(position, normal) (0x45B0E0).</summary>
    void Spark(FixedVector3 position, FixedVector3 normal);
}

/// <summary>Shared CMysterioLaser (constructor 0x45B3E0, SetPos 0x45B5E0): two three-point gouraud ribbons and the player hit.</summary>
public sealed class MysterioLaser(int side)
{
    public const int PointCount = 3;
    public const int Range = 1500;
    /// <summary>0x60: which eye (and global handle 0x60D980 or 0x60D988) owns this laser.</summary>
    public int Side { get; } = side;
    /// <summary>0x4C, set to 20 by FireBoobies after construction.</summary>
    public short Damage { get; set; } = 20;
    /// <summary>0x44: drawn this frame.</summary>
    public bool Active { get; set; }
    /// <summary>0x50/0x54: last scorch point.</summary>
    public bool HasImpact { get; set; }
    public FixedVector3 Impact { get; set; }
    /// <summary>Both ribbons' 36-byte point positions and the inner ribbon's grey colour bytes.</summary>
    public FixedVector3[] Points { get; } = new FixedVector3[PointCount];
    public uint[] InnerColours { get; } = new uint[PointCount];

    /// <summary>The constructor's Rnd(256) grey for each inner-ribbon point.</summary>
    public void Construct(IMysterioLaserHost host)
    {
        ArgumentNullException.ThrowIfNull(host);
        Recolour(host);
    }

    /// <summary>CMysterioLaser::SetPos (0x45B5E0); true when the beam hit the player.</summary>
    public bool SetPos(IMysterioLaserHost host, FixedVector3 origin, ActorAngles direction)
    {
        ArgumentNullException.ThrowIfNull(host);
        FixedVector3 travel = FixedAim.Velocity(Range, new(direction.X, direction.Y));
        FixedVector3 end = origin + travel;
        FixedVector3 lineStart = new(Partial(origin.X, end.X), Partial(origin.Y, end.Y), Partial(origin.Z, end.Z));
        MysterioLaserWorldHit? world = host.TraceWorld(lineStart, end);
        if (world is { } wall) end = wall.Position;
        bool hitPlayer = false;
        if (host.PlayerSphereHit(origin, end) is { } contact)
        {
            hitPlayer = true;
            if ((host.AttackClock & 1) != 0) host.ImpactFlash(contact, 128, false, 255, 0, 0, 2);
            host.HitPlayer(new ActorHit(14, 0, 27, unchecked((ushort)Damage), travel / Range));
            end = contact;
        }
        else if (world is { } surface)
        {
            host.ImpactFlash(surface.Position, 256, surface.Normal.Y < -4000, 255, 0, 0, 1);
            // The original blends the previous scorch toward this one into a discarded temporary; only its Rnd draw survives.
            if (HasImpact) host.Random(256);
            HasImpact = true;
            Impact = surface.Position;
            host.Spark(surface.Position, surface.Normal);
            end = surface.Position;
        }
        FixedVector3 step = (end - origin) / (PointCount - 1);
        FixedVector3 point = origin;
        for (int index = 0; index < PointCount; index++)
        {
            Points[index] = point;
            point += step;
        }
        Recolour(host);
        Active = true;
        return hitPlayer;
    }

    private void Recolour(IMysterioLaserHost host)
    {
        for (int index = 0; index < PointCount; index++)
        {
            uint grey = unchecked((uint)host.Random(256));
            InnerColours[index] = grey | ((grey | (grey << 8)) << 8);
        }
    }

    private static int Partial(int start, int end)
    {
        int eighth = (end - start) / 8;
        return start + 4 * eighth + eighth;
    }
}
