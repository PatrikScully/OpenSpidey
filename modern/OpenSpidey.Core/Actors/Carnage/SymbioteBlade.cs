using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Carnage;

/// <summary>SLineInfo Position (0x6C) and CSVector Normal (0x78) after M3dZone_LineToItem mode 1 found an item.</summary>
public readonly record struct SymbioteBladeLineHit(FixedVector3 Position, FixedVector3 Normal);

/// <summary>The engine boundaries of CSymbioteBlade_AI (0x41B3A0).</summary>
public interface ISymbioteBladeHost
{
    int ElapsedTicks { get; }
    /// <summary>Rnd (0x4E5DA0).</summary>
    int Random(int bound);
    /// <summary>M3dColij_LineToSphere (0x452C30) against MechList at scale 4096, with its contact point.</summary>
    bool SweepHitsPlayer(FixedVector3 from, FixedVector3 to, out FixedVector3 contact);
    /// <summary>MechList-&gt;Hit (vtable+0xC).</summary>
    void HitPlayer(ActorHit hit);
    /// <summary>M3dColij_InitLineInfo plus M3dZone_LineToItem(info, 1); null when pItem stays empty.</summary>
    SymbioteBladeLineHit? LineToItem(FixedVector3 start, FixedVector3 end);
    /// <summary>Web_GetGroundY (0x4F54A0).</summary>
    int WebGroundY(FixedVector3 position);
    /// <summary>The 112-byte flash bit (0x43BEE0); its 0x54 spin is the Rnd(4096) drawn right after it.</summary>
    void EmitImpactFlash(FixedVector3 position);
    void SetImpactFlashSpin(short spin);
    /// <summary>One CCarnageHitSpark (0x419E60).</summary>
    void EmitHitSpark(FixedVector3 position);
    /// <summary>CSymbioteBladeWallSplat (0x41A2E0), built only for a normal Y above -3547.</summary>
    void EmitWallSplat(FixedVector3 position, FixedVector3 normal);
    /// <summary>One CSymbioteBladeSpark (0x41AA20).</summary>
    void EmitBladeSpark(FixedVector3 position, int groundY, FixedVector3 normal);
    /// <summary>The 0x138 trail's point update (0x410EB0).</summary>
    void UpdateTrail(FixedVector3 position);
    /// <summary>Trail 0x54 = 1 then the blade's vtable+4 delete.</summary>
    void Retire();
}

/// <summary>Source CSymbioteBlade (0x13C bytes): a cubic Bezier throw from a Carnage hand hook to the player, then a straight flight.</summary>
public sealed class SymbioteBlade
{
    /// <summary>The blade model checksum the constructor loads from the object-file region (0x41AE40).</summary>
    public const uint ModelChecksum = 0x90581B70;

    public FixedVector3 Position { get; set; }
    public FixedVector3 Velocity { get; set; }
    public ActorAngles Angles { get; set; }
    /// <summary>0x108 control points p0..p3.</summary>
    public FixedVector3[] ControlPoints { get; } = new FixedVector3[4];
    /// <summary>0x100 number of curve steps and 0x104 Q12 t increment per step.</summary>
    public int CurveSteps { get; set; }
    public int CurveStepDelta { get; set; }
    /// <summary>0xFC current curve step.</summary>
    public int CurveStep { get; set; }
    /// <summary>0xF8: set once the curve is spent and the blade flies straight at Velocity.</summary>
    public bool Straight { get; set; }
    /// <summary>Set once AI asked its vtable+4 to delete the blade.</summary>
    public bool Dead { get; private set; }

    /// <summary>CSymbioteBlade::CSymbioteBlade (0x41AE40) and GenerateControlPoints (0x41AFF0); the 88-byte trail (0x410F50) comes last.</summary>
    public static SymbioteBlade Create(FixedVector3 start, FixedVector3 target, Func<int, int> random, Action createTrail)
    {
        ArgumentNullException.ThrowIfNull(random);
        ArgumentNullException.ThrowIfNull(createTrail);
        var blade = new SymbioteBlade { Position = start };
        blade.ControlPoints[0] = start;
        blade.ControlPoints[3] = target;
        blade.GenerateControlPoints(random);
        createTrail();
        return blade;
    }

    private void GenerateControlPoints(Func<int, int> random)
    {
        FixedVector3 start = ControlPoints[0], end = ControlPoints[3];
        FixedVector3 direction = FixedVectorMath.Normalize((end - start) >> 12);
        int distance = FixedVectorMath.OriginalDistance(start, end);
        ControlPoints[1] = start + direction * ((1365 * distance) >> 12);
        ControlPoints[2] = start + direction * ((2731 * distance) >> 12);
        CurveSteps = distance / 32;
        // The original divides by CurveSteps - 1 unguarded; throws closer than 64 units trap there too.
        CurveStepDelta = 4096 / (CurveSteps - 1);
        (FixedVector3 perpendicular, FixedVector3 other) = CalculatePerpendiculars(direction);
        for (int point = 1; point <= 2; point++)
        {
            int angle = (short)random(4096) & 0xFFF;
            int magnitude = random(distance / 2);
            (short sine, short cosine) = GameAngle.Heading(angle);
            FixedVector3 offset = ((perpendicular * sine) >> 12) * magnitude + ((other * cosine) >> 12) * magnitude;
            FixedVector3 control = ControlPoints[point] + offset;
            if (control.Y > end.Y) control = control with { Y = end.Y };
            ControlPoints[point] = control;
        }
    }

    /// <summary>Utils_CalcPerps (0x4E5E20): the first perpendicular by the dominant axis, the second (direction x first) &gt;&gt; 12 through gte_op12.</summary>
    private static (FixedVector3 First, FixedVector3 Second) CalculatePerpendiculars(FixedVector3 direction)
    {
        uint x = (uint)Math.Abs((long)direction.X), y = (uint)Math.Abs((long)direction.Y), z = (uint)Math.Abs((long)direction.Z);
        FixedVector3 first;
        if (y < x) first = y <= z ? new(direction.Z, 0, unchecked(-direction.X)) : new(unchecked(-direction.Y), direction.X, 0);
        else if (x > z) first = y > x ? new(unchecked(-direction.Y), direction.X, 0) : y <= z ? new(direction.Z, 0, unchecked(-direction.X))
            : new(unchecked(-direction.Y), direction.X, 0);
        else first = new(0, unchecked(-direction.Z), direction.Y);
        var second = new FixedVector3(
            unchecked(direction.Y * first.Z - direction.Z * first.Y) >> 12,
            unchecked(direction.Z * first.X - first.Z * direction.X) >> 12,
            unchecked(first.Y * direction.X - direction.Y * first.X) >> 12);
        return (first, second);
    }

    /// <summary>CSymbioteBlade::DerivePosition (0x41B280): Q12 Bernstein weights applied to whole-unit control points through gte_gpf0.</summary>
    public FixedVector3 DerivePosition(int step)
    {
        int t = unchecked(step * CurveStepDelta), u = 4096 - t;
        int x = 0, y = 0, z = 0;
        for (int point = 0; point < 4; point++)
        {
            int weight = point switch
            {
                0 => unchecked(u * ((u * u) >> 12)),
                1 => unchecked(3 * t * ((u * u) >> 12)),
                2 => unchecked(t * ((3 * t * u) >> 12)),
                _ => unchecked(t * ((t * t) >> 12))
            } >> 12;
            FixedVector3 control = ControlPoints[point] >> 12;
            x = unchecked(x + control.X * weight);
            y = unchecked(y + control.Y * weight);
            z = unchecked(z + control.Z * weight);
        }
        return new(x, y, z);
    }

    /// <summary>CSymbioteBlade_AI (0x41B3A0).</summary>
    public void Advance(ISymbioteBladeHost host)
    {
        ArgumentNullException.ThrowIfNull(host);
        if (Dead) return;
        int elapsed = host.ElapsedTicks;
        FixedVector3 previous = Position;
        bool finished = false;
        if (Straight) Position += Velocity * elapsed;
        else
        {
            CurveStep = unchecked(CurveStep + elapsed);
            if (CurveStep < CurveSteps) Position = DerivePosition(CurveStep);
            else
            {
                CurveStep = CurveSteps - 1;
                FixedVector3 before = DerivePosition(CurveStep - 1);
                Position = DerivePosition(CurveStep);
                Velocity = Position - before;
                Straight = true;
            }
        }
        short spin = Angles.X;
        AimAngles aim = FixedAim.Calculate(previous, Position);
        Angles = new((short)((spin + (unchecked((short)elapsed) << 6)) & 0xFFF), aim.Yaw, 0);
        if (host.SweepHitsPlayer(previous, Position, out FixedVector3 contact))
        {
            FixedVector3 delta = (Position - previous) >> 12;
            host.HitPlayer(new ActorHit(14, 0, 11, 30, FixedVectorMath.Normalize(delta with { Y = 0 })));
            finished = true;
            Position = contact;
            host.EmitImpactFlash(Position);
            host.SetImpactFlashSpin((short)host.Random(4096));
            for (int spark = 0; spark < 10; spark++) host.EmitHitSpark(Position);
        }
        else if (Straight && host.LineToItem(previous, Position) is { } line)
        {
            Position = line.Position;
            finished = true;
            if (line.Normal.Y > -3547) host.EmitWallSplat(Position, line.Normal);
            int groundY = host.WebGroundY(Position + line.Normal * 50);
            for (int spark = 0; spark < 24; spark++) host.EmitBladeSpark(Position, groundY, line.Normal);
        }
        host.UpdateTrail(Position);
        if (!finished) return;
        Dead = true;
        host.Retire();
    }
}
