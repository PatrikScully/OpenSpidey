using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Venom;

/// <summary>SpideyAI callbacks 0x4F0A70, 0x4F0CA0 and 0x4F0D70 while CVenom owns CPlayer field_554.</summary>
public static class VenomPlayerHeldAi
{
    public static void Run(VenomPlayerAi ai, VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        ArgumentNullException.ThrowIfNull(combat);
        switch (ai)
        {
            case VenomPlayerAi.ImmediateHold:
                ImmediateHold(state, host, combat);
                break;
            case VenomPlayerAi.StretchHold:
                StretchHold(state, combat);
                break;
            case VenomPlayerAi.WebYankHold:
                WebYankHold(state, host, combat);
                break;
            default:
                throw new ArgumentOutOfRangeException(nameof(ai), ai, "Unknown CVenom player AI override.");
        }
    }

    /// <summary>SpideyAI 0x4F0A70: cycle clips 183-186, accumulate 0x3F8, snap to the hand midpoint.</summary>
    public static void ImmediateHold(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        combat.PlayerItemFlags = unchecked((ushort)(combat.PlayerItemFlags & ~0x800));
        if (combat.PlayerAnimationFinished)
        {
            int clip = combat.PlayerAnimationId;
            combat.PlayPlayerSingleAnimation(clip == 183 ? 184 : clip == 184 ? 185 : 186);
        }
        switch (host.AnimationId)
        {
            case 35:
                if (host.AnimationFrame <= 32) state.Field3F8 = unchecked(state.Field3F8 - 32);
                else if (state.Field3F8 > -1024) state.Field3F8 = -1024;
                break;
            case 36:
                if (host.AnimationFrame <= 20) state.Field3F8 = unchecked(state.Field3F8 + 51);
                else if (state.Field3F8 < 0) state.Field3F8 = 0;
                break;
            case 39:
                if (host.AnimationFrame <= 20) state.Field3F8 = unchecked(state.Field3F8 - 51);
                else if (state.Field3F8 > -2048) state.Field3F8 = -2048;
                break;
        }
        combat.SetPlayerPosition(state.HandHookPosition);
        combat.ApplyPlayerHeldFrame();
    }

    /// <summary>SpideyAI 0x4F0CA0: snap to ArmHookPosition (0x418).</summary>
    public static void StretchHold(VenomState state, IVenomCombatHost combat)
    {
        combat.PlayerItemFlags = unchecked((ushort)(combat.PlayerItemFlags & ~0x800));
        combat.SetPlayerPosition(state.ArmHookPosition);
        combat.ApplyPlayerHeldFrame();
    }

    /// <summary>SpideyAI 0x4F0D70: from substate 2, pull toward AttackHookPosition by WebReach world units.</summary>
    public static void WebYankHold(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        combat.PlayerItemFlags = unchecked((ushort)(combat.PlayerItemFlags & ~0x800));
        if (state.Substate >= 2)
        {
            AimAngles aim = FixedAim.Calculate(host.PlayerPosition, state.AttackHookPosition);
            combat.SetPlayerPosition(host.PlayerPosition + FixedAim.Velocity(state.WebReach, aim));
        }
        combat.ApplyPlayerHeldFrame();
    }
}
