using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.LizMan;

/// <summary>Trap/tug web contact recovery for CLizMan GetTrapped / GetYanked / ProcessMessages.</summary>
public interface ILizManWebHost : ILizManFightHost
{
    /// <summary>CAIProc_StateSwitchSendMessage (0x401E60) watching for a state change.</summary>
    void AttachStateSwitchMessage(int message);
    /// <summary>Mem_RecoverPointer on the trap (false) or tug (true) web handle.</summary>
    IThugTrapWeb? RecoverTrapWeb(bool tug);
    /// <summary>CBaddy::StruckGameObject(1, 0): player-only collision during GetYanked.</summary>
    IThugInjuryBody? StruckPlayer();
    /// <summary>new CMessage(this, struck, code, 0) applied as an ActorHit on the struck body.</summary>
    void HitStruckBody(IThugInjuryBody body, ActorHit hit);
    bool HasJoints { get; }
    short GetJointRoll(int index);
    void SetJointRoll(int index, short roll);
    /// <summary>CBody::CreatePose from unk_54B56C for web-wrap message 0x14.</summary>
    void ApplyWebWrapPose();
    /// <summary>CLizMan 0x388 mpThrowPoints sample used by GetWhipped.</summary>
    FixedVector3 GetThrowPoint(int index);
}

/// <summary>
/// CLizMan::GetTrapped (0x44DC00) and GetYankedBySpidey (0x44E550).
/// </summary>
public static class LizManWeb
{
    private const int TrapVoice = 130;
    private const int YankEntryAnim = 0x14;
    private const int YankLoopAnim = 0xE;
    private const int TrapAnim = 0x12;

    /// <summary>CLizMan::GetTrapped (0x44DC00), AI state 14.</summary>
    public static void GetTrapped(LizManState state, LizManAttackOwnership ownership, ILizManWebHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(ownership);
        ArgumentNullException.ThrowIfNull(host);
        switch (state.Substate)
        {
            case 0:
                host.AttachStateSwitchMessage(14);
                LizManPerception.WarnOtherLizMans(state, host);
                host.PlaySoundAt(unchecked((TrapVoice + host.Random(2)) | 0x8000), host.Body.Position);
                state.Field310 = 0;
                LizManAttackFlags.Clear(state, host.AttackIdentity, ownership);
                state.Field340 = 0;
                host.RunAnimation(TrapAnim);
                state.Substate++;
                break;
            case 1:
                if (LizManAnimationFollowOn.PendingAnimation == 0xFFFF) return;
                state.Field1F8 = 5;
                state.Field378 = 0;
                state.Field37C = 0;
                state.Substate = 2;
                break;
            case 2:
                TickWait(state, host.ElapsedTicks);
                state.Field1F8 = unchecked(state.Field1F8 - 1);
                if (state.Field1F8 > 0) return;
                IThugTrapWeb? web = host.RecoverTrapWeb(false);
                int strands = web?.StrandCount ?? 0;
                if (web is null || strands == state.Field378)
                {
                    state.Field37C = 0;
                    state.Substate++;
                    return;
                }
                state.Field37C = unchecked(state.Field37C + ((200 * (strands - state.Field378)) >> 12));
                state.Field1F8 = 5;
                state.Field378 = strands;
                break;
            case 3:
                TickWait(state, host.ElapsedTicks);
                if (state.Field37C > 0) return;
                host.RecoverTrapWeb(false)?.Burst();
                state.State = 25;
                state.Substate = 0;
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan GetTrapped substate {state.Substate}.");
        }
    }

    /// <summary>CLizMan::GetYankedBySpidey (0x44E550), AI states 10 (bobbing) and 11 (aftermath).</summary>
    public static void GetYanked(LizManState state, LizManAttackOwnership ownership, ILizManWebHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(ownership);
        ArgumentNullException.ThrowIfNull(host);
        if (state.State == 10) ApplyYankBob(state, host, 1);
        state.Field394 |= 1;
        switch (state.Substate)
        {
            case 0:
                EnterYank(state, ownership, host);
                break;
            case 1:
                state.Field394 |= 2;
                RunYankPhysics(state, host);
                TickWaitField1F8(state, host.ElapsedTicks);
                if (state.Field1F8 <= 0)
                {
                    FinishYankCollision(state, host, null);
                    break;
                }
                IThugInjuryBody? struck = host.StruckPlayer();
                if (struck is null) break;
                if (struck.Type == 50)
                {
                    host.Body.Position = state.Field2FC;
                    host.HitStruckBody(struck, new ActorHit(2, 0, 10, 0, default));
                }
                FinishYankCollision(state, host, struck);
                break;
            case 2:
                if (LizManAnimationFollowOn.PendingAnimation != 0xFFFF) state.Substate = 3;
                break;
            case 3:
                if (LizManAnimationFollowOn.PendingAnimation == 0xFFFF) break;
                state.State = state.Field1F0 != 0 || state.Field1F4 > 0 ? 2 : 1;
                state.Substate = 0;
                break;
            case 9:
                state.Field1F8 = 79;
                if (state.Health <= 0) state.CombatFlags |= 0x10;
                state.Substate = 10;
                goto case 10;
            case 10:
                state.Field394 |= 2;
                RunYankPhysics(state, host);
                state.CombatFlags &= ~0x10u;
                host.Actor.BehaviorFlags = state.CombatFlags;
                TickWaitField1F8(state, host.ElapsedTicks);
                IThugInjuryBody? body = host.StruckPlayer();
                if (body is not null && body.Type == 50)
                {
                    host.Body.Position = state.Field2FC;
                    host.HitStruckBody(body, new ActorHit(2, 0, 10, 0, default));
                    host.PlaySoundAt(32898, host.Body.Position);
                }
                if (state.Field1F8 > 0 && body is null) break;
                host.Body.Velocity = default;
                host.Body.LinearDamping = new(1, 1, 1);
                state.Field1F8 = 0;
                if (LizManHit.ShouldFall(state, host, 200, state.Field398) != 0)
                {
                    host.Neutralize();
                    state.BehaviorFlags &= ~2u;
                    state.State = 18;
                    state.Substate = 0;
                    break;
                }
                if (state.Health > 0)
                {
                    state.State = 11;
                    state.Substate = 2;
                    state.Field340 = 0;
                    host.RunAnimation(YankLoopAnim);
                }
                else
                {
                    host.Neutralize();
                    state.State = 20;
                    state.Substate = 0;
                    host.PlaySoundAt(unchecked(0x8000 | 0x7F), host.Body.Position);
                }
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan GetYanked substate {state.Substate}.");
        }
        if (state.State == 10 && state.Substate > 0)
        {
            // 0x218 bit 0x20, not the 0x2A8 combat bit the AI prologue refreshes every frame.
            if ((state.BehaviorFlags & 0x20) != 0)
            {
                if (state.Field33C != 0)
                    state.Field33C = Math.Max(0, unchecked(state.Field33C - host.ElapsedTicks));
            }
            else
            {
                state.Field33C = unchecked(state.Field33C + host.ElapsedTicks);
                if (state.Field33C >= 40) state.BehaviorFlags |= 0x20;
            }
            ApplyYankBob(state, host, -1);
        }
    }

    private static void EnterYank(LizManState state, LizManAttackOwnership ownership, ILizManWebHost host)
    {
        LizManPerception.WarnOtherLizMans(state, host);
        state.Field310 = 0;
        LizManAttackFlags.Clear(state, host.AttackIdentity, ownership);
        state.BehaviorFlags &= ~0x20u;
        state.Field33C = 0;
        host.AttachStateSwitchMessage(19);
        state.Field340 = 0;
        host.RunAnimation(YankEntryAnim);
        if (state.Field1F8 == 666)
        {
            state.Substate = 9;
            state.Field394 |= 2;
            return;
        }
        if (state.Health > 0) state.Substate++;
        else state.Substate = 10;
        state.Field394 |= 2;
    }

    private static void RunYankPhysics(LizManState state, ILizManWebHost host)
    {
        state.Field2FC = host.Body.Position;
        LizManPhysics.Advance(host.Body, host.AnimationId, host.AnimationFrame, host.ElapsedTicks, out _);
    }

    private static void FinishYankCollision(LizManState state, ILizManWebHost host, IThugInjuryBody? struck)
    {
        _ = struck;
        state.State = 11;
        host.Body.Velocity = default;
        host.Body.LinearDamping = new(1, 1, 1);
        host.PlaySoundAt(unchecked((TrapVoice + host.Random(2)) | 0x8000), host.Body.Position);
        if (LizManHit.ShouldFall(state, host, 200, state.Field398) != 0)
        {
            state.BehaviorFlags &= ~2u;
            state.State = 18;
            state.Substate = 0;
            return;
        }
        state.Field340 = 0;
        host.RunAnimation(YankLoopAnim);
        state.Substate++;
    }

    private static void ApplyYankBob(LizManState state, ILizManWebHost host, int sign)
    {
        int ticks = state.Field33C;
        host.Body.Position = host.Body.Position with { Y = unchecked(host.Body.Position.Y + sign * 6144 * ticks) };
        host.Body.Angles = host.Body.Angles with { X = unchecked((short)(host.Body.Angles.X - sign * 8 * ticks)) };
    }

    private static void TickWait(LizManState state, int elapsed)
    {
        if (state.Field37C <= elapsed) state.Field37C = 0;
        else state.Field37C = unchecked(state.Field37C - elapsed);
    }

    private static void TickWaitField1F8(LizManState state, int elapsed)
    {
        if (state.Field1F8 <= elapsed) state.Field1F8 = 0;
        else state.Field1F8 = unchecked(state.Field1F8 - elapsed);
    }

    /// <summary>CLizMan::GetWhipped (0x44E2D0), AI state 12. Entered by TugImpulse when the web supplies throw points.</summary>
    public static void GetWhipped(LizManState state, ILizManWebHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        switch (state.Substate)
        {
            case 0:
                host.Neutralize();
                state.Field340 = 0;
                host.RunAnimation(YankEntryAnim);
                state.Field1F8 = 0;
                state.Substate++;
                goto case 1;
            case 1:
            {
                state.Field394 |= 2;
                FixedVector3 point = host.GetThrowPoint(state.Field1F8);
                int path = host.PathCheck(host.Body.Position, point);
                bool stop = path != 0 || !host.AddPointToPath(point, 0);
                if (!stop)
                {
                    state.Field1F8 = unchecked(state.Field1F8 + 1);
                    stop = state.Field1F8 >= 8;
                }
                if (stop)
                {
                    int fall = LizManHit.ShouldFall(state, host, 200, state.Field398);
                    if (fall != 0)
                    {
                        if (fall == -1 || fall > 1024000)
                        {
                            state.BehaviorFlags |= 2;
                            state.State = 18;
                            state.Substate = 0;
                        }
                        else state.Substate = 4;
                    }
                    else
                    {
                        if (path != 0)
                        {
                            state.Field340 = 0;
                            host.RunAnimation(YankLoopAnim);
                        }
                        state.Substate++;
                    }
                }
                else host.Body.Position = host.GetThrowPoint(unchecked(state.Field1F8 - 1));
                break;
            }
            case 2:
                state.Field340 = 0;
                host.RunAnimation(0x10);
                state.Substate++;
                break;
            case 3:
                if (LizManAnimationFollowOn.PendingAnimation == 0xFFFF) break;
                state.State = 0;
                state.Substate = 0;
                break;
            case 4:
                host.Body.Position = host.Body.Position with { Y = unchecked(host.Body.Position.Y + 409600) };
                if (host.Body.Position.Y > state.LandingY)
                {
                    host.PlaySoundAt(32898, host.Body.Position);
                    host.Body.Position = host.Body.Position with { Y = state.LandingY };
                    state.Substate = 2;
                }
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan GetWhipped substate {state.Substate}.");
        }
    }
}
