using OpenSpidey.Assets.Animation;
using OpenSpidey.Core.Actors.Cinematics;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Carnage;

/// <summary>
/// CCarnage footprint quad. Four hooks expand a -32..32 by -64..64 floor, then the corners
/// sit on the ground Y. That Y is already in world units, so it is not shifted again.
/// </summary>
public static class CarnageShadow
{
    public const int MinX = -32;
    public const int MaxX = 32;
    public const int MinZ = -64;
    public const int MaxZ = 64;
    public const byte Transparency = 0x40;
    public const ushort DepthBias = 32;
    /// <summary>SetTexture(0, 0) on the first allocation; the PC renderer replaces that frame with Shadow2.</summary>
    public const int TextureSlot = 0;
    public const int TextureFrame = 0;
    public static readonly ushort[] HookParts = [3, 6, 17, 13];

    public static FixedVector3[] Corners(FixedVector3 position, FixedJointTransform rotation, int groundY,
        ReadOnlySpan<FixedVector3> hooks) =>
        CinematicActorPose.ShadowCorners(position, rotation, groundY, hooks, MinX, MaxX, MinZ, MaxZ);
}
