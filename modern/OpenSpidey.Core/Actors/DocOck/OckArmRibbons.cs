using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.DocOck;

/// <summary>
/// The four tentacle ribbons created by CDocOc_BuildArms (0x435E40, stored at +0x580) and
/// CSuperDocOck_BuildArms (0x4CD7A0, stored at +0x404). Each is CSimpleTexturedRibbon(18),
/// then SetTexture, SetOpaque, SetRGB(128, 128, 128), mProtected and width 10 on all 19 spine points.
/// Doc Ock looks the texture up as "doc_arms1"; Super Ock uses "doc_arms2".
/// The Bézier already stored in ArmPoints is the spine written at point stride 28.
/// </summary>
public static class OckArmRibbons
{
    public const int ArmCount = 4;
    public const int Faces = 18;
    public const int Width = 10;
    public const byte Red = 128;
    public const byte Green = 128;
    public const byte Blue = 128;
    public const string DocOckTextureName = "doc_arms1";
    public const string SuperOckTextureName = "doc_arms2";

    /// <summary>Create any missing arm ribbon. A live ribbon is left in place, matching the null check around the constructor.</summary>
    public static void Ensure(SimpleTexturedRibbon?[] ribbons, ref SimpleTexturedRibbon? head, SimpleRibbonTexture texture)
    {
        ArgumentNullException.ThrowIfNull(ribbons);
        if (ribbons.Length != ArmCount)
            throw new ArgumentException("CDocOc and CSuperDocOck each keep four arm ribbons.", nameof(ribbons));
        for (int arm = 0; arm < ArmCount; arm++)
        {
            if (ribbons[arm] is { Alive: true }) continue;
            var ribbon = new SimpleTexturedRibbon(Faces, ref head) { Protected = true };
            ribbon.SetTexture(texture);
            ribbon.SetOpaque();
            ribbon.SetRgb(Red, Green, Blue);
            ribbon.SetWidth(Width);
            ribbons[arm] = ribbon;
        }
    }

    /// <summary>Store the 19 Bézier points. The original writes xyz at the start of each 28-byte spine point.</summary>
    public static void CopyPoints(SimpleTexturedRibbon ribbon, ReadOnlySpan<FixedVector3> points)
    {
        ArgumentNullException.ThrowIfNull(ribbon);
        if (points.Length != ribbon.Points.Length)
            throw new InvalidOperationException("Ock arm ribbon spine does not match the 19 Bézier points.");
        for (int index = 0; index < points.Length; index++) ribbon.SetPoint(index, points[index]);
    }

    public static void DeleteAll(SimpleTexturedRibbon?[] ribbons, ref SimpleTexturedRibbon? head)
    {
        ArgumentNullException.ThrowIfNull(ribbons);
        for (int arm = 0; arm < ribbons.Length; arm++)
        {
            if (ribbons[arm] is { Alive: true } ribbon) ribbon.Delete(ref head);
            ribbons[arm] = null;
        }
    }
}
