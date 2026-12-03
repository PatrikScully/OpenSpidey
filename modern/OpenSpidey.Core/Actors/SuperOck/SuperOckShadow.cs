using OpenSpidey.Assets.Animation;
using OpenSpidey.Core.Actors.Cinematics;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.SuperOck;

/// <summary>
/// CSuperDocOck footprint quad. Four hooks expand a ±64 floor on both X and Z, then the corners
/// sit on ShadowY. ShadowY is already the ground height in world units, so it is not shifted again.
/// </summary>
public static class SuperOckShadow
{
    public const int Floor = 64;
    public const byte Transparency = 0x40;
    public const ushort DepthBias = 32;
    /// <summary>SetTexture(0, 0) on the first allocation; the PC renderer replaces that frame with Shadow2.</summary>
    public const int TextureSlot = 0;
    public const int TextureFrame = 0;
    public static readonly ushort[] HookParts = [3, 6, 16, 13];

    public static FixedVector3[] Corners(FixedVector3 position, FixedJointTransform rotation, int groundY,
        ReadOnlySpan<FixedVector3> hooks) =>
        CinematicActorPose.ShadowCorners(position, rotation, groundY, hooks, -Floor, Floor, -Floor, Floor);
}
