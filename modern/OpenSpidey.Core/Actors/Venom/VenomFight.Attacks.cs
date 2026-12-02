using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Venom;

public static partial class VenomFight
{
    /// <summary>Redbook packed bank/track at 0x55A54C (walk/crawl start), 0x55A55C (crawling), 0x55A564 (grab) and 0x55A56C (drop).</summary>
    public static readonly int[] YankStartSpeech = [0x0001002A, 0x0002002A, 0x0003002A, 0x0004002A];
    public static readonly int[] YankStartCrawlSpeech = [0x0005002A, 0x0006002A];
    public static readonly int[] StretchGrabSpeech = [0x0007002A, 0x000F002A];
    public static readonly int[] StretchDropSpeech = [0x000E002A, 0x0008002A];
    /// <summary>ImmediateAttack choke taunts at 0x55A570 / WhatIf 0x55A580.</summary>
    public static readonly int[] ImmediateChokeSpeech = [0x0008002A, 0x000B002A, 0x000C002A, 0x000D002A];
    public static readonly int[] ImmediateChokeWhatIfSpeech = [0x0009002A, 0x000A002A];

    private static readonly ActorHook RightHand = new(0, 0, 0, 14);
    private static readonly ActorHook LeftHand = new(0, 0, 0, 11);
    private static readonly ActorHook StretchProbe = new(-1230, -500, 0, 7);
    private static readonly ActorHook StretchOrigin = new(0, 0, 0, 12);

    /// <summary>CVenom::ImmediateAttack (0x4EE7B0), AI state 64.</summary>
    public static void ImmediateAttack(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        ArgumentNullException.ThrowIfNull(combat);
        switch (state.Substate)
        {
            case 0:
                ImmediateBegin(state, host, combat);
                break;
            case 1:
                if ((combat.Actor.CompletionFlags & 0x10) != 0)
                {
                    combat.Actor.CompletionFlags &= ~0x10u;
                    combat.HitPlayer(new ActorHit(14, 0, 11, 30, host.PlayerPosition - host.Body.Position));
                    state.Substate++;
                }
                if (host.AnimationFinished) LeaveImmediate(state, host);
                break;
            case 2:
                if (host.AnimationFinished) LeaveImmediate(state, host);
                break;
            case 3:
                ImmediateGrab(state, host, combat);
                break;
            case 4:
                ImmediateCarry(state, host, combat);
                break;
            case 5:
                ImmediateChooseDrop(state, host, combat);
                break;
            case 6:
                ImmediateDrop(state, host, combat, backward: false, frameGate: 26);
                break;
            case 7:
                ImmediateDrop(state, host, combat, backward: true, frameGate: 21);
                break;
            case 8:
                if (!host.AnimationFinished) break;
                if ((state.Field218 & 0x2000) != 0)
                {
                    state.Field218 &= ~0x2000u;
                    host.Body.Angles = host.Body.Angles with
                    {
                        Y = unchecked((short)((host.Body.Angles.Y - 2048) & 0xFFF))
                    };
                    host.RunAnimation(9);
                }
                LeaveImmediate(state, host, turnHandled: true);
                break;
        }
    }

    /// <summary>CVenom::StretchGrabChokeDropAttack (0x4EFEC0), AI state 256.</summary>
    public static void StretchGrabChokeDropAttack(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        ArgumentNullException.ThrowIfNull(combat);
        switch (state.Substate)
        {
            case 0:
                StretchBegin(state, host);
                break;
            case 1:
                StretchReach(state, host, combat);
                break;
            case 2:
                StretchRetract(state, host, combat);
                break;
            case 3:
                StretchChoke(state, host, combat);
                break;
            case 4:
                StretchDrop(state, host, combat);
                break;
            case 5:
                if (host.AnimationFinished)
                {
                    state.AiState = 1;
                    state.Substate = 0;
                }
                break;
        }
    }

    /// <summary>CVenom::WebYankAndPunchAttack (0x4EF6D0), AI state 512.</summary>
    public static void WebYankAndPunchAttack(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        ArgumentNullException.ThrowIfNull(combat);
        switch (state.Substate)
        {
            case 0:
                YankBegin(state, host, combat);
                break;
            case 1:
                host.BuildTransform();
                state.AttackHookPosition = combat.DynamicHookPosition(RightHand);
                combat.SetArmPose(default, default);
                if (host.AnimationFrame >= 4)
                {
                    state.WebHeld = false;
                    combat.DeleteWeb();
                    state.WebReach = 16;
                    state.Substate++;
                }
                break;
            case 2:
                host.BuildTransform();
                state.AttackHookPosition = combat.DynamicHookPosition(RightHand);
                int reach = unchecked(state.WebReach + 4 * host.ElapsedTicks);
                state.WebReach = reach > 96 ? 96 : reach;
                if (unchecked((uint)FixedVectorMath.OriginalDistance(state.AttackHookPosition, host.PlayerPosition)) < 0x200)
                {
                    host.RunAnimation(25);
                    state.Substate++;
                }
                break;
            case 3:
                YankPunch(state, host, combat);
                break;
            case 4:
                if (host.AnimationFinished)
                {
                    state.AiState = 1;
                    state.Substate = 0;
                }
                break;
        }
    }

    private static void ImmediateBegin(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        uint flags = state.Field218 & 0xFFFFFFFC;
        state.Field218 = flags;
        if (combat.PlayerActionState == PlayerKnockdown || combat.PlayerField36C != 0 || combat.PlayerHealth <= 0)
        {
            host.RunAnimation(10);
            host.PlayPositionalSound(33010);
            state.Field218 = flags & 0xFFFFFFFB;
            state.Substate = 8;
            return;
        }
        state.Field218 = flags | 4;
        int yaw = WrappedYawDelta(host.Body.Angles.Y, FixedAim.Calculate(host.Body.Position, host.PlayerPosition).Yaw);
        if (yaw > 128 && yaw < 512)
        {
            host.RunAnimation(17);
            host.PlayPositionalSound(unchecked(0x8000 | (host.Random(3) + 249)));
            combat.AttachAttackMonitor(3, 0x7000, 12, 16);
            state.Field218 = (flags | 4) & 0xFFFFFFFB;
            state.Substate++;
            return;
        }
        if (yaw < -128)
        {
            if (yaw <= -512) return;
            host.RunAnimation(18);
            host.PlayPositionalSound(unchecked(0x8000 | (host.Random(3) + 249)));
            combat.AttachAttackMonitor(3, 0xE00, 12, 16);
            state.Field218 = (flags | 4) & 0xFFFFFFFB;
            state.Substate++;
            return;
        }
        if (yaw > 128) return;
        host.RunAnimation(34);
        host.PlayPositionalSound(unchecked(0x8000 | (host.Random(3) + 249)));
        state.Field218 = (flags | 4) & 0xFFFFFFFB;
        state.Substate = 3;
    }

    private static void ImmediateGrab(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        if (host.AnimationFrame < 2) return;
        host.BuildTransform();
        SnapHands(state, combat);
        if (combat.PlayerActionState == PlayerWebDome ||
            unchecked((uint)FixedVectorMath.OriginalDistance(state.HandHookPosition, host.PlayerPosition)) > 0x80)
        {
            host.RunAnimation(37);
            state.Substate--;
            return;
        }
        combat.BeginPlayerHold(VenomPlayerAi.ImmediateHold, HoldDirection(host));
        state.Field218 |= 0x4000;
        state.Field3F8 = 0;
        state.WrapHeld = true;
        state.WaypointNode = 0;
        state.Substate++;
    }

    private static void ImmediateCarry(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        host.BuildTransform();
        SnapHands(state, combat);
        if (!host.AnimationFinished) return;
        int[] table = combat.WhatIf ? ImmediateChokeWhatIfSpeech : ImmediateChokeSpeech;
        PlayCombatSpeech(state, host, table, 1);
        host.RunAnimation(35);
        state.Substate++;
    }

    private static void ImmediateChooseDrop(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        host.BuildTransform();
        SnapHands(state, combat);
        if (host.AnimationFrame >= 50 && state.WaypointNode == 0)
        {
            host.PlayPositionalSound(33011);
            state.WaypointNode = 1;
        }
        if (!host.AnimationFinished) return;
        state.Field3F4 = 0;
        ActorBodyMotion body = host.Body;
        FixedVector3 forward = FixedAim.Velocity(2048, new AimAngles(body.Angles.X, body.Angles.Y));
        VenomLineHit? first = combat.LineToItem(body.Position, body.Position + forward);
        if (first is null)
        {
            host.RunAnimation(36);
            state.Substate++;
            return;
        }
        VenomLineHit? second = combat.LineToItem(body.Position, body.Position - forward);
        if (second is null || first.Value.Distance <= second.Value.Distance)
        {
            if (second is { Distance: < 1024 }) state.Field3F4 = 1;
            host.RunAnimation(39);
            state.Substate += 2;
            return;
        }
        if (first.Value.Distance < 1024) state.Field3F4 = 1;
        host.RunAnimation(36);
        state.Substate++;
    }

    private static void ImmediateDrop(VenomState state, IVenomHost host, IVenomCombatHost combat, bool backward, int frameGate)
    {
        host.BuildTransform();
        SnapHands(state, combat);
        if (host.AnimationFrame < frameGate) return;
        int magnitude = state.Field3F4 != 0 ? 150 : 300;
        FixedVector3 velocity = FixedAim.Velocity(magnitude, new AimAngles(host.Body.Angles.X, host.Body.Angles.Y));
        if (backward)
        {
            velocity = new(unchecked(-velocity.X), velocity.Y, unchecked(-velocity.Z));
            state.Field218 |= 0x2000;
        }
        velocity = velocity with { Y = -65536 };
        combat.EndPlayerHold(new ActorHit(4, 0, 0, 20, default), PlayerKnockdown, 176, velocity);
        state.Field218 &= ~0x4000u;
        state.WrapHeld = false;
        state.Substate = backward ? unchecked(state.Substate + 1) : unchecked(state.Substate + 2);
    }

    private static void LeaveImmediate(VenomState state, IVenomHost host, bool turnHandled = false)
    {
        if (!turnHandled) state.Field218 &= ~4u;
        state.AiState = 32;
        state.Substate = 0;
        _ = host;
    }

    private static void StretchBegin(VenomState state, IVenomHost host)
    {
        state.Field218 = (state.Field218 & 0xFFFFFFFAu) | 4;
        host.Body.Velocity = default;
        if (host.AnimationId == 26)
        {
            if (host.AnimationFrame >= 5)
            {
                state.Substate++;
                host.PlayPositionalSound(33012);
            }
            return;
        }
        host.ItemFlags |= 4;
        state.Field218 &= ~1u;
        host.Body.Velocity = default;
        host.RunAnimation(26);
        state.StretchTimer = 0;
        PlayStartSpeech(state, host);
    }

    private static void StretchReach(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        FixedVector3 probe = combat.DynamicHookPosition(StretchProbe);
        if (!host.LineOfSight(probe, host.PlayerPosition))
        {
            if (state.StretchTimer == 0) state.StretchTimer = 1;
            state.Substate++;
            return;
        }
        int stretch = state.StretchTimer + host.ElapsedTicks;
        if (stretch > 32) stretch = 32;
        state.StretchTimer = stretch;
        FixedVector3 playerChest = host.PlayerPosition with { Y = unchecked(host.PlayerPosition.Y - 0x40000) };
        FixedVector3 localHook = combat.DynamicHookPosition(StretchOrigin) - host.Body.Position;
        FixedVector3 blend = ((playerChest - host.Body.Position) - localHook) >> 12;
        FixedVector3 joints = blend * stretch / 32 * 8;
        combat.SetArmPose(joints, joints);
        if (stretch != 32) return;
        state.Field218 &= ~4u;
        state.AttackHookPosition = combat.DynamicHookPosition(RightHand);
        state.StretchVector = joints;
        if (unchecked((uint)FixedVectorMath.OriginalDistance(state.AttackHookPosition, playerChest)) >= 0x80 ||
            combat.PlayerActionState == PlayerWebDome)
        {
            host.PlayPositionalSound(33012);
            state.Substate++;
            return;
        }
        state.Substate += 2;
        combat.BeginPlayerHold(VenomPlayerAi.StretchHold, HoldDirection(host));
        state.Field224 = 30;
        state.Field218 |= 0x4000;
        FixedVector3 hold = combat.DynamicHookPosition(RightHand);
        state.ArmHookPosition = hold with { Y = unchecked(hold.Y + 0x40000) };
        int grab = StretchGrabSpeech[host.Random(2)];
        host.PlayPositionSpeech(grab & 0xFFFF, (int)((uint)grab >> 16), host.Body.Position);
    }

    private static void StretchRetract(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        if (state.StretchTimer != 0)
        {
            int remaining = state.StretchTimer - host.ElapsedTicks;
            if (remaining < 0)
            {
                host.ItemFlags = unchecked((ushort)(host.ItemFlags & ~4));
                host.RunAnimation(29);
                state.StretchTimer = 0;
                combat.SetArmPose(default, default);
            }
            else
            {
                ApplyRetractPose(state, combat, remaining);
                state.StretchTimer = remaining;
            }
            return;
        }
        if (host.AnimationFinished)
        {
            state.AiState = 32;
            state.Substate = 0;
        }
    }

    private static void StretchChoke(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        int ticks = host.ElapsedTicks;
        if (state.Field224 <= ticks)
        {
            if (state.Field224 != 0) host.PlayPositionalSound(33012);
            state.Field224 = 0;
            int remaining = state.StretchTimer - ticks;
            if (remaining < 0) remaining = 0;
            ApplyRetractPose(state, combat, remaining);
            state.StretchTimer = remaining;
            if (remaining != 0)
            {
                if (combat.PlayerAnimationId == 183) combat.PlayPlayerSingleAnimation(184);
            }
            else
            {
                host.RunAnimation(27);
                combat.PlayPlayerSingleAnimation(188);
                host.ItemFlags = unchecked((ushort)(host.ItemFlags & ~4));
                state.Field224 = unchecked((short)(host.Random(2) + 1));
                state.Substate++;
            }
        }
        else state.Field224 = unchecked((short)(state.Field224 - ticks));
        state.ArmHookPosition = combat.DynamicHookPosition(RightHand);
        state.ArmHookPosition = state.ArmHookPosition with { Y = unchecked(state.ArmHookPosition.Y + 0x40000) };
    }

    private static void StretchDrop(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        combat.HitPlayer(new ActorHit(6, 0, 16, 1, default));
        host.BuildTransform();
        state.ArmHookPosition = combat.DynamicHookPosition(RightHand);
        state.ArmHookPosition = state.ArmHookPosition with { Y = unchecked(state.ArmHookPosition.Y + 0x40000) };
        if (!host.AnimationFinished) return;
        if (state.Field224 != 0)
        {
            state.Field224 = unchecked((short)(state.Field224 - 1));
            host.RunAnimation(27);
            combat.PlayPlayerSingleAnimation(188);
            return;
        }
        host.RunAnimation(28);
        combat.SetPlayerVelocity(default);
        combat.RestorePlayerAi();
        int drop = StretchDropSpeech[host.Random(1)];
        host.PlayPositionSpeech(drop & 0xFFFF, (int)((uint)drop >> 16), host.Body.Position);
        if (combat.PlayerHealth > 0)
        {
            combat.SetPlayerActionState(PlayerKnockdown);
            combat.PlayPlayerSingleAnimation(172);
        }
        else
        {
            combat.SetPlayerActionState(1);
            combat.HitPlayer(new ActorHit(6, 0, 11, 666, default));
        }
        state.Field218 &= ~0x4000u;
        state.Substate++;
    }

    private static void YankBegin(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        state.Field218 = (state.Field218 & 0xFFFFFFFE) | 4;
        host.Body.Velocity = default;
        if (host.AnimationId == 23)
        {
            if (!host.AnimationFinished) return;
            state.Field218 &= ~4u;
            bool sight = combat.PlayerActionState != PlayerWebDome && host.LineOfSight(host.Body.Position, host.PlayerPosition);
            if (!sight)
            {
                host.RunAnimation(30);
                state.Substate = 4;
                return;
            }
            state.AttackHookPosition = combat.DynamicHookPosition(RightHand);
            state.Field218 |= 0x4000;
            state.WebHeld = true;
            host.PlayPositionalSound(21);
            combat.PlaySoundAt(24, host.PlayerPosition);
            combat.BeginPlayerHold(VenomPlayerAi.WebYankHold, HoldDirection(host));
            host.RunAnimation(24);
            state.Substate++;
            return;
        }
        host.RunAnimation(23);
        PlayStartSpeech(state, host);
    }

    private static void YankPunch(VenomState state, IVenomHost host, IVenomCombatHost combat)
    {
        host.BuildTransform();
        state.AttackHookPosition = combat.DynamicHookPosition(RightHand);
        if (host.AnimationFrame <= 4) return;
        combat.HitPlayer(new ActorHit(4, 0, 0, 20, default));
        host.PlayPositionalSound(17);
        VenomLineHit? blocked = combat.LineToItem(host.Body.Position, state.AttackHookPosition);
        combat.SetPlayerPosition(blocked is null ? state.AttackHookPosition : host.Body.Position);
        combat.RestorePlayerAi();
        state.Field218 &= ~0x4000u;
        FixedVector3 throwVelocity = YankThrowVelocity(host, combat);
        combat.SetPlayerActionState(PlayerKnockdown);
        combat.PlayPlayerSingleAnimation(176);
        combat.SetPlayerVelocity(throwVelocity with { Y = -524288 });
        state.Substate++;
    }

    private static FixedVector3 YankThrowVelocity(IVenomHost host, IVenomCombatHost combat)
    {
        int best = 16;
        FixedVector3 chosen = default;
        ActorBodyMotion body = host.Body;
        for (int offset = -768; ; offset += 256)
        {
            short yaw = unchecked((short)((offset + body.Angles.Y) & 0xFFF));
            FixedVector3 direction = FixedAim.Velocity(4096, new AimAngles(0, yaw));
            VenomLineHit? hit = combat.LineToItem(body.Position, body.Position + direction);
            FixedVector3 velocity = direction / 4096 * 128;
            if (hit is null) return velocity;
            if (hit.Value.Distance > best)
            {
                best = hit.Value.Distance;
                chosen = velocity;
            }
            if (offset >= 768) return chosen;
        }
    }

    private static void SnapHands(VenomState state, IVenomCombatHost combat)
    {
        FixedVector3 right = combat.DynamicHookPosition(RightHand);
        FixedVector3 left = combat.DynamicHookPosition(LeftHand);
        state.HandHookPosition = left + (right - left) / 2;
    }

    private static FixedVector3 HoldDirection(IVenomHost host)
    {
        AimAngles aim = FixedAim.Calculate(host.Body.Position, host.PlayerPosition);
        return FixedAim.Velocity(4096, new AimAngles(0, aim.Yaw)) >> 12;
    }

    private static void ApplyRetractPose(VenomState state, IVenomCombatHost combat, int remaining)
    {
        FixedVector3 pose = state.StretchVector * remaining / 32;
        combat.SetArmPose(pose, pose);
    }

    private static void PlayStartSpeech(VenomState state, IVenomHost host)
    {
        IVenomCombatHost? combat = host.Combat;
        int[] table = combat is { PlayerCrawling: true } ? YankStartCrawlSpeech : YankStartSpeech;
        PlayCombatSpeech(state, host, table, 0);
    }

    private static void PlayCombatSpeech(VenomState state, IVenomHost host, int[] table, int slot)
    {
        int entry;
        do entry = table[host.Random(table.Length)];
        while (entry == state.LastCombatSpeech[slot]);
        state.LastCombatSpeech[slot] = entry;
        host.PlayPositionSpeech(entry & 0xFFFF, (int)((uint)entry >> 16), host.Body.Position);
    }

    private static int WrappedYawDelta(int current, int target)
    {
        int delta = unchecked(target - current);
        if (delta >= -2048)
        {
            if (delta > 2048) delta -= 4096;
        }
        else delta += 4096;
        return delta;
    }
}
