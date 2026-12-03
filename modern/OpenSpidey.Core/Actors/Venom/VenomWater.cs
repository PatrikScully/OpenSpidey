namespace OpenSpidey.Core.Actors.Venom;

/// <summary>One EnvironmentalObjectList body seen by CVenom::AdjustWaterModel.</summary>
public readonly record struct VenomWaterBody(int Region, int Model, int PositionY);

/// <summary>The body whose Y changed, or a miss that leaves the latched origin alone.</summary>
public readonly record struct VenomWaterDecision(bool Adjusted, int BodyIndex, int BaseY, int PositionY);

/// <summary>CVenom::AdjustWaterModel (0x4F0FB0).</summary>
public static class VenomWater
{
    /// <summary>Spool_GetModel checksum passed with gObjFileRegion. L6A4's object library contains it.</summary>
    public const uint ModelChecksum = 0x26D2DBB7;

    /// <summary>field_348 - 18 * field_338. The scale is lea ecx,[eax+eax*8]; shl ecx,1, so it wraps in 32 bits.</summary>
    public static int Height(int baseY, int waterLevel) => unchecked(baseY - 18 * waterLevel);

    /// <summary>
    /// A recovered body (0x4F0FC8) keeps <paramref name="baseY"/> and does not walk the list.
    /// Otherwise the first body whose region byte equals the object-file region and whose
    /// zero-extended model word equals the Spool_GetModel result is latched at its current Y.
    /// A missing checksum makes Spool_GetModel return 0 after its assert, so model 0 can match.
    /// </summary>
    public static VenomWaterDecision Adjust(int recoveredBody, int baseY, int waterLevel, int objectRegion, int modelIndex,
        ReadOnlySpan<VenomWaterBody> bodies)
    {
        if ((uint)recoveredBody < (uint)bodies.Length)
            return new(true, recoveredBody, baseY, Height(baseY, waterLevel));
        int region = objectRegion & 0xFF;
        for (int index = 0; index < bodies.Length; index++)
        {
            VenomWaterBody body = bodies[index];
            if ((body.Region & 0xFF) != region || (body.Model & 0xFFFF) != modelIndex) continue;
            return new(true, index, body.PositionY, Height(body.PositionY, waterLevel));
        }
        return new(false, -1, baseY, baseY);
    }
}
