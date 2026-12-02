namespace OpenSpidey.Core.Actors.Carnage;

/// <summary>CCarnage XA (bank, slot) pairs read from the PC executable; each WhatIf table follows its normal one.</summary>
public static class CarnageXaTables
{
    /// <summary>gCarnageStretchAdvXa 0x5489B4 / gCarnageStretchAdvWhatIfXa 0x548A04.</summary>
    public static ReadOnlySpan<int> StretchAdvance => [71, 0, 71, 1, 71, 8, 71, 9, 71, 12, 72, 1, 72, 2, 72, 3, 72, 13, 72, 14];
    public static ReadOnlySpan<int> StretchAdvanceWhatIf => [16, 1, 16, 0, 16, 8, 16, 9, 16, 12, 17, 1, 17, 2, 17, 3, 17, 10, 17, 11];
    /// <summary>gCarnageDoubleAxeXa 0x548A54 / WhatIf 0x548A64.</summary>
    public static ReadOnlySpan<int> DoubleAxe => [71, 2, 71, 3];
    public static ReadOnlySpan<int> DoubleAxeWhatIf => [16, 2, 16, 3];
    /// <summary>gCarnageBurnInBubbleXa 0x548A74 / WhatIf 0x548AF4.</summary>
    public static ReadOnlySpan<int> BurnInBubble =>
        [71, 4, 71, 5, 71, 6, 74, 0, 74, 1, 74, 2, 74, 3, 74, 4, 74, 5, 74, 6, 74, 7, 74, 8, 74, 10, 74, 13, 74, 14, 74, 15];
    public static ReadOnlySpan<int> BurnInBubbleWhatIf =>
        [16, 4, 16, 5, 16, 5, 74, 0, 74, 1, 74, 2, 74, 3, 74, 4, 74, 5, 74, 6, 74, 7, 74, 8, 74, 10, 74, 13, 74, 14, 74, 15];
    /// <summary>ThrowBlades 0x548C04 / WhatIf 0x548C1C.</summary>
    public static ReadOnlySpan<int> ThrowBlades => [71, 11, 74, 11, 74, 12];
    public static ReadOnlySpan<int> ThrowBladesWhatIf => [16, 11, 74, 11, 74, 12];
    /// <summary>GettingGrabbed case 0, 0x548C34 / WhatIf 0x548C4C.</summary>
    public static ReadOnlySpan<int> GettingGrabbed => [71, 13, 71, 14, 71, 15];
    public static ReadOnlySpan<int> GettingGrabbedWhatIf => [16, 13, 16, 14, 16, 15];
    /// <summary>gCarnageStretchJumpXa 0x548C64 / gCarnageStretchJumpXaWhatIf 0x548C74.</summary>
    public static ReadOnlySpan<int> StretchJump => [72, 4, 72, 4];
    public static ReadOnlySpan<int> StretchJumpWhatIf => [17, 4, 17, 4];
    /// <summary>gCarnageXa 0x548C84 / gCarnageWhatIfXa 0x548C94, TakeHit inside the full bubble.</summary>
    public static ReadOnlySpan<int> Taunt => [72, 5, 72, 5];
    public static ReadOnlySpan<int> TauntWhatIf => [17, 5, 17, 5];
    /// <summary>GettingGrabbed release, 0x548CA4 / WhatIf 0x548CB4.</summary>
    public static ReadOnlySpan<int> GrabbedRelease => [72, 10, 72, 12];
    public static ReadOnlySpan<int> GrabbedReleaseWhatIf => [17, 7, 17, 9];
}
