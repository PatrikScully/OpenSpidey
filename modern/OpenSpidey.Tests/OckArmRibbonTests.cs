using OpenSpidey.Core.Actors.DocOck;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;

/// <summary>
/// CDocOc_BuildArms / CSuperDocOck_BuildArms ribbon setup. The spine operations themselves are the
/// CSimpleTexturedRibbon oracle; this checks the four-arm create, width, colour and point copy.
/// </summary>
internal static class OckArmRibbonTests
{
    public static void Run(Action<bool, string> assert)
    {
        assert(OckArmRibbons.DocOckTextureName == "doc_arms1" && OckArmRibbons.SuperOckTextureName == "doc_arms2",
            "BuildArms looks up doc_arms1 for CDocOc and doc_arms2 for CSuperDocOck.");
        var ribbons = new SimpleTexturedRibbon?[OckArmRibbons.ArmCount];
        SimpleTexturedRibbon? head = null;
        OckArmRibbons.Ensure(ribbons, ref head, default);
        assert(ReferenceEquals(head, ribbons[3]), "Creating arm 3 last leaves it at the head of the ribbon display list.");
        for (int arm = 0; arm < OckArmRibbons.ArmCount; arm++)
        {
            SimpleTexturedRibbon ribbon = ribbons[arm] ?? throw new InvalidOperationException($"Arm {arm} ribbon was not created.");
            assert(ribbon.Alive && ribbon.Protected, $"Arm {arm} ribbon is protected and alive.");
            assert(ribbon.FaceCount == OckArmRibbons.Faces && ribbon.FacesToDisplay == OckArmRibbons.Faces && ribbon.Points.Length == OckArmRibbons.Faces + 1,
                $"Arm {arm} ribbon has 18 faces and 19 spine points.");
            assert(ribbon.FrictionX == 1 && ribbon.FrictionY == 1 && ribbon.FrictionZ == 1, $"Arm {arm} friction bytes stay 1.");
            assert(ribbon.Faces.All(face => face.Code == 0x0A81), $"Arm {arm} SetOpaque sets texture code 0x0A81.");
            uint colour = OckArmRibbons.Red | (OckArmRibbons.Green << 8) | (OckArmRibbons.Blue << 16);
            assert(ribbon.Colours.All(value => value == colour) && ribbon.Widths.All(value => value == OckArmRibbons.Width),
                $"Arm {arm} is RGB 128 and width 10 on every spine point.");
            SimpleTexturedRibbon? newer = arm == OckArmRibbons.ArmCount - 1 ? null : ribbons[arm + 1];
            SimpleTexturedRibbon? older = arm == 0 ? null : ribbons[arm - 1];
            assert(ReferenceEquals(ribbon.Previous, newer) && ReferenceEquals(ribbon.Next, older),
                $"Arm {arm} links to the ribbon created after it and the one created before it.");
        }

        SimpleTexturedRibbon?[] kept = [.. ribbons];
        OckArmRibbons.Ensure(ribbons, ref head, default);
        for (int arm = 0; arm < OckArmRibbons.ArmCount; arm++)
            assert(ReferenceEquals(kept[arm], ribbons[arm]), $"A second BuildArms keeps arm {arm}'s ribbon.");

        var points = new FixedVector3[OckArmRibbons.Faces + 1];
        for (int index = 0; index < points.Length; index++) points[index] = new(index * 3, -index, index << 12);
        OckArmRibbons.CopyPoints(ribbons[1]!, points);
        for (int index = 0; index < points.Length; index++)
            assert(ribbons[1]!.Points[index] == points[index], $"Spine point {index} is the Bézier sample.");
        assert(Throws(() => OckArmRibbons.CopyPoints(ribbons[1]!, points[..^1])),
            "The ribbon rejects a spine that is not the 19 Bézier points.");

        ribbons[2]!.Delete(ref head);
        OckArmRibbons.Ensure(ribbons, ref head, default);
        assert(!ReferenceEquals(kept[2], ribbons[2]) && ribbons[2] is { Alive: true, FaceCount: OckArmRibbons.Faces } && ReferenceEquals(head, ribbons[2]),
            "A deleted arm ribbon is constructed again and linked at the display-list head.");
        assert(ribbons[0]!.Widths[18] == OckArmRibbons.Width, "Rebuilding one arm leaves the other ribbons' width 10.");

        OckArmRibbons.DeleteAll(ribbons, ref head);
        assert(head is null && ribbons.All(ribbon => ribbon is null), "The destructor unlinks all four arm ribbons.");
    }

    private static bool Throws(Action action)
    {
        try { action(); return false; }
        catch (InvalidOperationException) { return true; }
    }
}
