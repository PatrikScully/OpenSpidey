namespace OpenSpidey.Core.Player;

/// <summary>Host surface for SpideyAI hold leaves (ThrownByMysterio 0x45E3B0, Simby Wait/Thrown).</summary>
public interface IPlayerBossHeldAiHost
{
    ushort ItemFlags { get; set; }
    bool AnimationFinished { get; }
    /// <summary>CPlayer::PlaySingleAnim(animation, 0, -1).</summary>
    void PlaySingleAnimation(ushort animation);
    /// <summary>ApplyPose when item bit4 is set; otherwise BuildTransform.</summary>
    void ApplyHeldPoseOrTransform();
    /// <summary>Utils_GetGroundHeight + shadow latch used by the hold leaves; may be a no-op when shadows are unwired.</summary>
    void UpdateHeldGroundShadow();
}

/// <summary>Shared hold-frame body used while a boss owns CPlayer field_554.</summary>
public static class PlayerBossHeldAi
{
    /// <summary>SpideyAI_ThrownByMysterio (0x45E3B0): clear item 0x800, loop clip 151, pose/transform, ground shadow.</summary>
    public static void ThrownByMysterio(IPlayerBossHeldAiHost host) => Held(host, replayAnimation: 151);

    /// <summary>SpideyAI_WaitForSimbyGrab (0x4A8720): clear item 0x800, pose/transform, ground shadow (no anim restart).</summary>
    public static void WaitForSimbyGrab(IPlayerBossHeldAiHost host) => Held(host, replayAnimation: null);

    /// <summary>SpideyAI_ThrownBySimby (0x4A8680): clear item 0x800, loop clip 186, pose/transform, ground shadow.</summary>
    public static void ThrownBySimby(IPlayerBossHeldAiHost host) => Held(host, replayAnimation: 186);

    private static void Held(IPlayerBossHeldAiHost host, ushort? replayAnimation)
    {
        ArgumentNullException.ThrowIfNull(host);
        host.ItemFlags = unchecked((ushort)(host.ItemFlags & ~0x800));
        if (replayAnimation is { } clip && host.AnimationFinished) host.PlaySingleAnimation(clip);
        host.ApplyHeldPoseOrTransform();
        host.UpdateHeldGroundShadow();
    }
}
