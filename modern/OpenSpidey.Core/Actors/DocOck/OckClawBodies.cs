namespace OpenSpidey.Core.Actors.DocOck;

/// <summary>
/// The four claw bodies created by CDocOc_BuildArms (0x435E40, stored at +0x570) and
/// CSuperDocOck_BuildArms (0x4CD7A0, stored at +0x3F4). Each is a zeroed CBody passed to
/// InitItem(gObjFile), then mFlags bit 2 is cleared and mModel becomes
/// Spool_GetModel(0xCAB96557, gObjFileRegion). Arm 3 ends the mNextItem chain, so
/// M3d_Render of arm 0 draws all four. The pose already stored on <see cref="OckClaw"/> is
/// ribbon point 18 and Utils_CalcAim from point 17 to point 18. The model flag word is 0x8,
/// which is neither lit nor invisible, so the mesh keeps its baked colours.
/// </summary>
public static class OckClawBodies
{
    public const uint ModelChecksum = 0xCAB96557;
    public const int Count = 4;
}
