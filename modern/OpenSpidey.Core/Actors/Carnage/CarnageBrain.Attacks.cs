using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Carnage;

public sealed partial class CarnageBrain
{
    /// <summary>CCarnage::Initialise (0x41D470): ground snap, sonic bubble, then wait for the boss-camera signal.</summary>
    public void Initialise()
    {
        if (state.AiSubstate == 0)
        {
            int ground = host.GroundHeight(host.Actor.Body.Position);
            if (ground != -1) SetBodyY(unchecked(ground - (state.Field21E << 12)));
            host.CreateSonicBubble();
            state.BubblePresent = true;
            host.RunAnimation(4);
            state.AiSubstate++;
        }
        else if (state.AiSubstate != 1) return;
        if ((state.InputFlags & 1) != 0)
        {
            state.Field218 |= 0x200;
            state.InputFlags &= 0xFFFE;
        }
        if (!host.AnimationFinished) return;
        if ((state.Field218 & 0x200) != 0)
        {
            host.EnterBossCamera();
            SetState(Selecting);
        }
        else host.RunAnimation(4);
    }

    /// <summary>CCarnage::SelectAttack (0x41DB20).</summary>
    public void SelectAttack()
    {
        FixedVector3 position = host.Actor.Body.Position;
        switch (state.AiSubstate)
        {
            case 0:
                if (state.Field35C == 4 && XZDistance(position, ArenaCentre) < state.Field350)
                {
                    SetState(Burning);
                    return;
                }
                if (host.PlayerOnWall || host.PlayerOnCeiling)
                {
                    StopMoving();
                    state.Field218 &= 0xFFFFFFFE;
                    SetState(Blades);
                    return;
                }
                int delta = CalculateAngleDelta();
                int distance = Abs(delta);
                if (distance < 380)
                {
                    if (host.PlayerActionState == 0x800000) SetState(Laughing);
                    else if (XZDistance(host.PlayerPosition, ArenaCentre) >= 700 || state.Field35C == 1)
                        SetState(XZDistance(position, host.PlayerPosition) >= 180 ? AxeSlash : DoubleAxeSlash);
                    else SetState(Laughing);
                }
                else if (distance < 1000)
                {
                    if ((state.Field218 & 0x100) != 0)
                    {
                        StopMoving();
                        state.Field218 &= 0xFFFFFEFE;
                        SetState(Blades);
                        return;
                    }
                    state.Field240 = ArenaPosition(delta >= 0 ? 190 : -190, 868);
                    state.Field218 |= 1;
                    if (host.AnimationId != 2) host.RunAnimation(1);
                    state.AiSubstate++;
                }
                else if (distance < 1536)
                {
                    // Both operands are evaluated: Rnd(2) runs even when bit 0x100 is set.
                    if (((state.Field218 & 0x100) | (uint)host.Random(2)) == 0)
                    {
                        SetState(StretchAdvance);
                        return;
                    }
                    StopMoving();
                    state.Field218 &= 0xFFFFFEFE;
                    SetState(Blades);
                }
                else
                {
                    StopMoving();
                    state.Field240 = ArenaPosition(-2048, 868);
                    SetState(StretchJump);
                    state.Field218 = (state.Field218 & 0xFFFFFFFC) | 2;
                }
                break;
            case 1:
                int angle = CalculateAngleDelta();
                if (host.AnimationFinished) host.RunAnimation(2);
                int magnitude = Abs(angle);
                if (magnitude < 380 || magnitude > 1000)
                {
                    state.Field218 &= 0xFFFFFFFE;
                    state.AiSubstate--;
                }
                else
                {
                    state.Field240 = ArenaPosition(angle >= 0 ? 190 : -190, 868);
                    state.Field218 |= 1;
                }
                break;
            case 2:
                if ((uint)XZDistance(position, state.Field240) >= 0x40)
                {
                    if (host.AnimationFinished) host.RunAnimation(2);
                }
                else
                {
                    StopMoving();
                    state.Field218 &= 0xFFFFFFFE;
                    state.AiSubstate = 0;
                }
                break;
        }
    }

    /// <summary>CCarnage::AxeHandSlash (0x41E0C0); registers 0..2 are the monitor latch, landed-hit latch and repeat count.</summary>
    public void AxeHandSlash()
    {
        switch (state.AiSubstate)
        {
            case 0:
                host.RunAnimation(12);
                state.Field324 = 0;
                host.AttachAttackMonitor(8, 0x58000, 8, 0x10);
                state.Registers[0] = 0;
                state.Registers[1] = 0;
                state.Registers[2] = 0;
                state.AiSubstate++;
                return;
            case 1:
                break;
            case 2:
                if (host.AnimationFinished) SetState(Selecting);
                return;
            default:
                return;
        }

        state.HiddenParts = (state.HiddenParts & 0xFFF99FFF) | 0x22000;
        FixedVector3 player = host.PlayerPosition;
        if (XZDistance(player, ArenaCentre) < 700 && state.Field35C != 1) state.Registers[1] = 1;
        FixedVector3 position = host.Actor.Body.Position;
        if (XZDistance(position, player) <= 150 || state.Registers[1] != 0)
        {
            state.Field218 &= 0xFFFFFFFE;
            host.Actor.Body.Velocity /= 2;
        }
        else
        {
            state.Field218 |= 1;
            FixedVector3 direction = FixedVectorMath.Normalize(new(unchecked(player.X - position.X) >> 12, 0,
                unchecked(player.Z - position.Z) >> 12));
            FixedVector3 target = new(unchecked(player.X - 150 * direction.X), position.Y, unchecked(player.Z - 150 * direction.Z));
            state.Field240 = SnapArenaPosition(target);
        }
        if ((host.Actor.CompletionFlags & 0x10) != 0)
        {
            host.Actor.CompletionFlags &= ~0x10u;
            state.Registers[1] = 1;
            HitPlayerTowards(30);
            StopMoving();
            state.Field218 &= 0xFFFFFFFE;
        }
        int delta = host.PlayerOnWall || host.PlayerOnCeiling ? 1536 : CalculateAngleDelta();
        if (Abs(delta) > 512 && host.AnimationFinished)
        {
            EndAxeSlash();
            return;
        }
        int frame = host.AnimationFrame;
        if (frame >= 9 && (state.Field324 & 1) == 0)
        {
            state.Field324 |= 1;
            PlaySwingSound();
        }
        else if (frame >= 25 && (state.Field324 & 2) == 0)
        {
            state.Field324 |= 2;
            PlaySwingSound();
        }
        if (!host.AnimationFinished) return;
        if (state.Registers[1] != 0 || state.Registers[2] >= 2)
        {
            EndAxeSlash();
            return;
        }
        state.Registers[2]++;
        host.RunAnimation(13);
        state.Field324 = 0;
        state.HiddenParts = (state.HiddenParts & 0xFFF99FFF) | 0x22000;
        if (state.Registers[0] == 0)
        {
            state.Registers[0] = 1;
            host.AttachAttackMonitor(11, 0x5D800, 22, 0x10);
        }
    }

    private void EndAxeSlash()
    {
        StopMoving();
        state.Field218 &= 0xFFFFFFFE;
        host.RunAnimation(14);
        state.HiddenParts = (state.HiddenParts & 0xFFF99FFF) | 0x44000;
        state.AiSubstate++;
    }

    /// <summary>CCarnage::DoubleAxeHandSlash (0x41E6A0).</summary>
    public void DoubleAxeHandSlash()
    {
        switch (state.AiSubstate)
        {
            case 0:
                StopMoving();
                state.Field218 = (state.Field218 & 0xFFFFFFFA) | 4;
                host.RunAnimation(35);
                state.Field324 = 0;
                PlayRandomXA(CarnageXaTables.DoubleAxe, CarnageXaTables.DoubleAxeWhatIf, 4, 60);
                state.HiddenParts = (state.HiddenParts & 0xFFF99FFF) | 0x22000;
                state.Registers[0] = 0;
                host.AttachAttackMonitor(5, 0x3B800, 6, 0x10);
                state.AiSubstate++;
                break;
            case 1:
                state.HiddenParts = (state.HiddenParts & 0xFFF99FFF) | 0x22000;
                if ((host.Actor.CompletionFlags & 0x10) != 0)
                {
                    host.Actor.CompletionFlags &= ~0x10u;
                    state.Registers[0] = 1;
                    HitPlayerTowards(30);
                    return;
                }
                if (host.AnimationFrame >= 5 && (state.Field324 & 1) == 0)
                {
                    state.Field324 |= 1;
                    PlaySwingSound();
                }
                if (host.AnimationFinished)
                {
                    SetState(Selecting);
                    state.Field218 &= 0xFFFFFFFB;
                    state.HiddenParts = (state.HiddenParts & 0xFFFDDFFF) | 0x44000;
                }
                break;
        }
    }

    /// <summary>CCarnage::Laugh (0x41E960).</summary>
    public void Laugh()
    {
        switch (state.AiSubstate)
        {
            case 0:
                StopMoving();
                state.Field218 = (state.Field218 & 0xFFFFFFFA) | 4;
                if (host.AnimationId != 4 || host.AnimationFinished) host.RunAnimation(4);
                state.AiSubstate++;
                break;
            case 1:
                if (!host.AnimationFinished) return;
                state.Field218 &= 0xFFFFFFFB;
                if (host.PlayerActionState == 0x800000) host.RunAnimation(4);
                else SetState(Selecting);
                break;
        }
    }

    /// <summary>CCarnage_ThrowBlades (0x41EA00): three CSymbioteBlade throws from hooks 17, 13 and 17.</summary>
    public void ThrowBlades()
    {
        switch (state.AiSubstate)
        {
            case 0:
                state.Field218 |= 4;
                if (host.AnimationId != 37)
                {
                    host.RunAnimation(37);
                    PlayRandomXA(CarnageXaTables.ThrowBlades, CarnageXaTables.ThrowBladesWhatIf, 6, 60);
                    return;
                }
                if (host.AnimationFrame >= 10) ThrowBlade(17);
                break;
            case 1:
                if (!host.AnimationFinished) return;
                host.RunAnimation(5);
                state.AiSubstate++;
                break;
            case 2:
                if (host.AnimationFrame >= 10) ThrowBlade(13);
                break;
            case 3:
                if (host.AnimationFrame >= 26) ThrowBlade(17);
                break;
            case 4:
                if (!host.AnimationFinished) return;
                if ((host.PlayerActionState & 0x800000) != 0)
                {
                    state.Field218 &= ~4u;
                    host.RunAnimation(38);
                    state.AiSubstate++;
                    return;
                }
                if (Abs(CalculateAngleDelta()) < 380 && !host.PlayerIsCrawling)
                {
                    host.RunAnimation(38);
                    state.AiSubstate++;
                    return;
                }
                if (host.Random(4) == 0)
                {
                    state.Field218 &= ~4u;
                    state.AiSubstate++;
                    return;
                }
                host.RunAnimation(5);
                state.AiSubstate -= 2;
                break;
            case 5:
                if (host.AnimationFinished) SetState(Selecting);
                break;
        }
    }

    private void ThrowBlade(ushort hook)
    {
        host.ThrowBlade(host.GetHookPosition(new(0, 0, 0, hook)), host.PlayerPosition);
        PlaySwingSound();
        state.AiSubstate++;
    }

    /// <summary>CCarnage::StretchJumpAdvance (0x41EEE0): register 0 counts advance ticks.</summary>
    public void StretchJumpAdvance()
    {
        switch (state.AiSubstate)
        {
            case 0:
                state.Field240 = ArenaPosition(CalculateAngleDelta() >= 0 ? 190 : -190, 868);
                state.Field218 |= 1;
                host.RunAnimation(6);
                state.Registers[0] = 0;
                state.AiSubstate++;
                break;
            case 1:
                state.Registers[0] = unchecked((short)(state.Registers[0] + host.ElapsedTicks));
                int delta = CalculateAngleDelta();
                FixedVector3 velocity = host.Actor.Body.Velocity, playerVelocity = host.PlayerVelocity;
                if (unchecked((velocity.X >> 12) * (playerVelocity.X >> 12) + (velocity.Z >> 12) * (playerVelocity.Z >> 12)) < 0 &&
                    XZDistance(host.Actor.Body.Position, host.PlayerPosition) < 768) delta = 0;
                int magnitude = Abs(delta);
                if (magnitude < 380 || magnitude > 1536)
                {
                    StopMoving();
                    state.Field218 &= ~1u;
                    host.RunAnimation(8);
                    state.AiSubstate++;
                    return;
                }
                if (state.Registers[0] > 300)
                {
                    StopMoving();
                    state.Field218 &= 0xFFFFFFFE;
                    host.RunAnimation(8);
                    state.Field218 |= 0x100;
                    state.AiSubstate++;
                    return;
                }
                state.Field240 = ArenaPosition(delta >= 0 ? 190 : -190, 868);
                state.Field218 |= 1;
                if (host.AnimationFinished) host.RunAnimation(7);
                if (host.XaIdle && host.XaCooldown == 0)
                    PlayRandomXA(CarnageXaTables.StretchAdvance, CarnageXaTables.StretchAdvanceWhatIf, 20, 60);
                break;
            case 2:
                if (host.AnimationFinished) SetState(Selecting);
                break;
        }
    }

    /// <summary>CCarnage::StretchJumpFlow (0x41F320): sin² ease from 0x370 to 0x240 over frames 9..38.</summary>
    public void StretchJumpFlow()
    {
        switch (state.AiSubstate)
        {
            case 0:
                state.Field370 = host.Actor.Body.Position;
                state.Field328 = 16;
                host.RunAnimation(20);
                state.BodyFlags &= ~0x10u;
                state.MinorRadius = 0;
                if ((state.Field218 & 0x400) == 0)
                {
                    state.Field218 |= 0x400;
                    PlayRandomXA(CarnageXaTables.StretchJump, CarnageXaTables.StretchJumpWhatIf, 4, 100);
                }
                state.AiSubstate++;
                break;
            case 1:
                int frame = (short)host.AnimationFrame;
                state.Field328 = 16;
                if (frame <= 8) return;
                if (frame > 38)
                {
                    state.AiSubstate = 2;
                    host.Actor.Body.Position = state.Field240;
                    state.Field218 &= 0xFFFFFFFD;
                    return;
                }
                FixedVector3 travel = (state.Field240 - state.Field370) >> 12;
                int sine = GameAngle.Heading(((frame - 8) << 10) / 30 & 0xFFF).Sine;
                host.Actor.Body.Position = state.Field370 + travel * ((sine * sine) >> 12);
                break;
            case 2:
                state.Field328 = 16;
                if (!host.AnimationFinished) return;
                state.BodyFlags |= 0x10;
                state.MinorRadius = 160;
                SetState(Selecting);
                break;
        }
    }

    /// <summary>CCarnage::BurnInBubble (0x41D680): register 0 counts burn loops.</summary>
    public void BurnInBubble()
    {
        state.Field340 = 30;
        switch (state.AiSubstate)
        {
            case 0:
                state.Field328 = 16;
                host.RunAnimation(18);
                state.Registers[0] = 0;
                PlayRandomXA(CarnageXaTables.BurnInBubble, CarnageXaTables.BurnInBubbleWhatIf, 32, 100);
                if (state.Field36C == 0)
                {
                    host.SignalControlNode(state.Field358);
                    state.Field36C = 1;
                }
                state.AiSubstate++;
                break;
            case 1:
                state.Field328 = 16;
                if (!host.AnimationFinished) return;
                if (state.Registers[0] == 2)
                {
                    host.RunAnimation(15);
                    state.AiSubstate++;
                }
                else
                {
                    state.Registers[0]++;
                    host.RunAnimation(19);
                }
                break;
            case 2:
                state.Field328 = 16;
                if (!host.AnimationFinished || host.AnimationId != 15) return;
                host.RunAnimation(16);
                // The original searches without a bound until a line of sight is found.
                short offset = 2048;
                do
                {
                    AimAngles aim = FixedAim.Calculate(ArenaCentre, host.PlayerPosition);
                    aim = aim with { Yaw = (short)((aim.Yaw + offset) & 0xFFF) };
                    state.Field240 = SnapArenaPosition(FixedAim.Velocity(768, aim));
                    offset = unchecked((short)(offset + 256));
                }
                while (!host.LineOfSight(host.Actor.Body.Position, state.Field240));
                state.Field218 |= 1;
                state.AiSubstate++;
                break;
            case 3:
                state.Field328 = 16;
                if (host.AnimationFinished) host.RunAnimation(16);
                if ((uint)XZDistance(host.Actor.Body.Position, state.Field240) < 0x20)
                {
                    StopMoving();
                    state.Field218 &= ~1u;
                    host.RunAnimation(17);
                    state.AiSubstate++;
                }
                break;
            case 4:
                state.Field328 = 16;
                if (!host.AnimationFinished) return;
                if (host.AnimationId == 17)
                {
                    if (CalculateAngleDelta() < 1536) SetState(Selecting);
                    else host.RunAnimation(22);
                }
                else if (host.AnimationId == 22) host.RunAnimation(23);
                else
                {
                    host.RunAnimation(24);
                    state.AiSubstate++;
                }
                break;
            case 5:
                state.Field328 = 16;
                if (host.AnimationFinished) SetState(Selecting);
                break;
        }
    }

    /// <summary>CCarnage::CalculateAngleDelta, inlined: wrapped yaw from the arena centre to the player minus to this body.</summary>
    private int CalculateAngleDelta()
    {
        int self = FixedAim.Calculate(ArenaCentre, host.Actor.Body.Position).Yaw;
        int delta = FixedAim.Calculate(ArenaCentre, host.PlayerPosition).Yaw - self;
        if (delta > 2048) delta -= 4096;
        else if (delta < -2048) delta += 4096;
        return delta;
    }

    /// <summary>CCarnage::GetArenaPositionFromAngleOffset, inlined: Utils_GetVecFromMagDir at this body's arena aim plus the offset, then snapped.</summary>
    private FixedVector3 ArenaPosition(int offset, int radius)
    {
        AimAngles aim = FixedAim.Calculate(ArenaCentre, host.Actor.Body.Position);
        aim = aim with { Yaw = (short)((aim.Yaw + offset) & 0xFFF) };
        return SnapArenaPosition(FixedAim.Velocity(radius, aim));
    }

    /// <summary>CCarnage::SnapArenaPosition (0x41FF50).</summary>
    private FixedVector3 SnapArenaPosition(FixedVector3 position)
    {
        int ground = host.GroundHeight(position);
        return ground == -1 ? position : position with { Y = unchecked(ground - (state.Field21E << 12)) };
    }

    /// <summary>The SHitInfo {flags 14, kind 11, damage, horizontal unit direction to the player} every Carnage strike sends.</summary>
    private void HitPlayerTowards(ushort damage)
    {
        FixedVector3 delta = (host.PlayerPosition - host.Actor.Body.Position) >> 12;
        host.HitPlayer(new ActorHit(14, 0, 11, damage, FixedVectorMath.Normalize(delta with { Y = 0 })));
    }

    private void SetBodyY(int y) => host.Actor.Body.Position = host.Actor.Body.Position with { Y = y };
}
