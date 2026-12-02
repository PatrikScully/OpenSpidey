namespace OpenSpidey.Core.Mathematics;

/// <summary>Utils_CalcPerps (0x4E5E20): an axis-swapped first perpendicular and the GTE OP cross product.</summary>
public static class OriginalPerpendiculars
{
    public static (FixedVector3 First, FixedVector3 Second) Calculate(FixedVector3 vector)
    {
        uint x = Abs(vector.X), y = Abs(vector.Y), z = Abs(vector.Z);
        FixedVector3 a = new(vector.Z, 0, unchecked(-vector.X)), b = new(unchecked(-vector.Y), vector.X, 0);
        FixedVector3 first;
        if (y < x) first = y <= z ? a : b;
        else if (x > z) first = y > x ? b : y <= z ? a : b;
        else first = new(0, unchecked(-vector.Z), vector.Y);
        FixedVector3 second = new(unchecked(vector.Y * first.Z - vector.Z * first.Y) >> 12,
            unchecked(vector.Z * first.X - vector.X * first.Z) >> 12,
            unchecked(vector.X * first.Y - vector.Y * first.X) >> 12);
        return (first, second);
    }

    private static uint Abs(int value) => value < 0 ? unchecked((uint)-value) : (uint)value;
}
