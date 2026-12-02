using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.LizMan;

public interface ILizManHost
{
    ActorBodyMotion Body { get; }
    ActorProcedureState Actor { get; }
    ActorProcedureList Procedures { get; }
    int AnimationId { get; }
    int AnimationFrame { get; }
    bool AnimationFinished { get; }
    ushort ItemFlags { get; set; }
    int ElapsedTicks { get; }
    int AttackClock { get; }
    int TotalTime { get; }
    FixedVector3 PlayerPosition { get; }
    bool HasMessages { get; }
    bool HasLinkedClimbNode { get; }
    bool TryAdvanceWaypoint();
    int GroundHeight(FixedVector3 position, int above, int below, int flags);
    int SetHeight(bool initial, int above, int below);
    void RunAnimation(int animation);
    void Neutralize();
    void BuildTransform();
    void ProcessMessages();
    void UpdateFootstepBits();
    void PlaySounds();
    /// <summary>MechList body for CAIProc_LookAt targets; null when the player is gone.</summary>
    ActorBodyMotion? RecoverPlayerBody();
    /// <summary>CItem 0x128 frame clamp used by CLizMan::Jump.</summary>
    void SetAnimationFrame(int frame);
    /// <summary>CBody::KillShadow (0x460570).</summary>
    void KillShadow();
    int ScanNearbyNodesForJumpTarget();
    FixedVector3 TriggerPosition(int node);
    void PlayPositionalSound(int id);
    int Random(int bound);
    /// <summary>MechList animation id at 0x12A, read by the hit slide.</summary>
    int PlayerAnimationId { get; }
    /// <summary>new CMessage(this, this, code, 0) (0x458F10).</summary>
    void SendSelfMessage(int code);
    /// <summary>CPlayer::NotifyKill (0x4BBC60) with this actor's type.</summary>
    void NotifyKill(int actorType);
    /// <summary>CBaddy::Die (0x404320). True only when stage 2 has finished fading.</summary>
    bool RunDeathStage(int stage);
}

/// <summary>CLizMan constructor tail after SquirtPos/Angles and AI (0x451350) for proven states.</summary>
public sealed class LizManBrain(LizManState state, LizManStateFlags flags, LizManAttackOwnership ownership, ILizManFollowWaypointsHost host)
{
    public LizManAttackOwnership AttackOwnership { get; } = ownership;
    public FixedVector3 TrajectoryScratch { get; private set; }

    /// <summary>CLizMan::Hit (0x44BA00).</summary>
    public bool Hit(ActorHit hit) => LizManHit.Apply(state, flags, AttackOwnership, host, hit);

    public static void Construct(LizManState state, ILizManHost host, int totalTime, Action attachToBaddyList)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        ArgumentNullException.ThrowIfNull(attachToBaddyList);
        state.Field338 = 0x1000;
        state.AttackRelatedSnapshot = host.AttackClock;
        state.ShadowScale = 0x30;
        state.Field3AC = 0x21;
        state.Field374 = unchecked(totalTime - 0x131);
        attachToBaddyList();
        state.Field1F4 = state.SourceNode;
        state.MinorRadius = 0x80;
        state.Field1F8 = 0;
        state.State = 0;
        state.Substate = 0;
        state.ApplyLevelDefaults();
    }

    public void Advance()
    {
        if (state.LevelId == 0x1103 && state.State != 4)
            state.Field324 = unchecked(state.Field324 + host.ElapsedTicks);

        int followOn = LizManAnimationFollowOn.Resolve(host.AnimationFinished, host.AnimationId);
        if (followOn == 31) state.BehaviorFlags |= 0x4000;
        if (followOn >= 0)
        {
            state.Field340 = 0;
            host.RunAnimation(followOn);
        }
        if (ReferenceEquals(AttackOwnership.Shooter, host.AttackIdentity) && state.State != 7)
            AttackOwnership.Shooter = null;
        state.Field3A2 = 0;
        state.Field3A3 = 0;

        host.UpdateFootstepBits();
        if ((flags.Check(state.State) & 4) == 0)
            LizManPhysics.Advance(host.Body, host.AnimationId, host.AnimationFrame, host.ElapsedTicks, out var scratch);
        else
            TrajectoryScratch = default;
        if ((host.ItemFlags & 4) == 0) host.BuildTransform();
        host.PlaySounds();
        UpdateShadow();
        if (host.HasMessages) host.ProcessMessages();
        // Procedures run after physics, so locomotion flags are visible to the state leaf.
        host.Procedures.Execute(host.ElapsedTicks);
        if (state.State != 0) LizManPerception.DoAiSwitchLogic(state, AttackOwnership, host);

        byte climb = state.Field390;
        state.Field394 = 0;
        state.CombatFlags &= ~0x20u;
        if (climb == 0 && ((flags.Check(state.State) & 0x80) != 0 ||
            ((state.BehaviorFlags & 0x8000) != 0 && (flags.Check(state.State) & 0x100) != 0)))
            host.SetHeight(false, 100, 600);

        switch (state.State)
        {
            case 0: Initialize(); break;
            case 1: LizManGuard.Guard(state, host); break;
            case 2:
                LizManFollowWaypoints.Advance(state, AttackOwnership, host.AttackIdentity, host);
                break;
            case 3:
                BeginCombat();
                LizManFight.Chase(state, AttackOwnership, FightHost);
                break;
            case 4:
                BeginCombat();
                LizManFight.Attack(state, AttackOwnership, FightHost);
                break;
            case 7:
                BeginCombat();
                LizManFight.Shoot(state, AttackOwnership, FightHost);
                break;
            case 9:
                BeginCombat();
                LizManFight.Backpedal(state, FightHost);
                break;
            case 8:
                state.CombatFlags |= 0x20;
                state.Field374 = host.TotalTime;
                LizManHit.TakeHit(state, AttackOwnership, host);
                break;
            case 10:
            case 11:
                state.CombatFlags |= 0x20;
                state.Field374 = host.TotalTime;
                LizManWeb.GetYanked(state, AttackOwnership, WebHost);
                break;
            case 12:
                state.CombatFlags |= 0x20;
                state.Field374 = host.TotalTime;
                LizManWeb.GetWhipped(state, WebHost);
                break;
            case 13:
                state.CombatFlags |= 0x20;
                state.Field374 = host.TotalTime;
                LizManHit.FlyAcrossRoom(state, AttackOwnership, host);
                break;
            case 14:
                state.CombatFlags |= 0x20;
                state.Field374 = host.TotalTime;
                LizManWeb.GetTrapped(state, AttackOwnership, WebHost);
                break;
            case 15: StandStill(); break;
            case 16:
                state.CombatFlags |= 0x20;
                state.Field374 = host.TotalTime;
                LizManZip.Advance(state, FightHost);
                break;
            case 17:
                state.CombatFlags |= 0x20;
                state.Field374 = host.TotalTime;
                LizManDrop.Acknowledge(state, host);
                break;
            case 18: LizManHit.Fall(state, AttackOwnership, host); break;
            case 19:
                state.CombatFlags |= 0x20;
                state.Field374 = host.TotalTime;
                LizManDrop.ControlledDrop(state, AttackOwnership, host);
                break;
            case 20: LizManHit.Die(state, AttackOwnership, host, instant: false); break;
            case 21: LizManHit.Die(state, AttackOwnership, host, instant: true); break;
            case 22:
                state.CombatFlags |= 0x20;
                state.Field374 = host.TotalTime;
                LizManDrop.ClimbUp(state, FightHost);
                break;
            case 23: LizManGuard.Jump(state, host); break;
            case 24:
                state.CombatFlags |= 0x20;
                state.Field374 = host.TotalTime;
                LizManDrop.SubwayFlyback(state, AttackOwnership, host);
                break;
            case 25:
                // CLizMan::AI has no case 25; DoAISwitchLogic resolves it and the switch only asserts.
                break;
            default:
                throw new NotSupportedException(
                    $"CLizMan::AI state {state.State} (substate {state.Substate}) is not ported yet: {UnportedState(state.State)}.");
        }
        AfterState();
        if ((state.Field3A2 | state.Field3A3) != 0 && host is ILizManFightHost claws)
        {
            if (state.Field3A2 != 0) claws.PulseClaw(3);
            if (state.Field3A3 != 0) claws.PulseClaw(2);
        }
    }

    private ILizManFightHost FightHost => host as ILizManFightHost ??
        throw new NotSupportedException("CLizMan chase, attack and shoot require the fight host.");

    private ILizManWebHost WebHost => host as ILizManWebHost ??
        throw new NotSupportedException("CLizMan GetTrapped/GetYanked require the web host.");

    private void BeginCombat()
    {
        state.CombatFlags |= 0x20;
        state.Field374 = host.TotalTime;
    }

    private void Initialize()
    {
        switch (state.Substate)
        {
            case 0:
                if ((state.Field2F0 & 0x20) != 0)
                {
                    if (!host.HasLinkedClimbNode)
                        throw new InvalidDataException("No linked climb node");
                    state.State = 2;
                    state.Substate = 0;
                    return;
                }
                if (unchecked(host.AttackClock - state.AttackRelatedSnapshot) > 10 && (host.AttackClock & 15) != 0)
                    return;
                int ground = host.GroundHeight(host.Body.Position, 300, 300, 0);
                if (ground == -1) return;
                int height = unchecked(ground - (state.SurfaceClearance << 12));
                host.Body.Position = host.Body.Position with { Y = height };
                state.Field29C = height;
                state.ShadowGroundY = ground;
                host.SetHeight(true, 100, 600);
                state.Substate++;
                state.Field340 = 0;
                host.RunAnimation(0);
                break;
            case 1:
                if (state.Field1F0 == 0 && !host.TryAdvanceWaypoint())
                {
                    state.State = 1;
                    state.Substate = 0;
                }
                else
                {
                    state.State = 2;
                    state.Substate = 0;
                }
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan initialization substate {state.Substate}.");
        }
    }

    /// <summary>CLizMan::AI case 15 (inline StandStill): needs 0x2A8 bit 8, else hands back to the fight probe.</summary>
    private void StandStill()
    {
        state.Field374 = host.TotalTime;
        state.CombatFlags |= 0x20;
        if ((state.CombatFlags & 8) == 0)
        {
            state.State = 25;
            state.Substate = 0;
            return;
        }
        if (state.Substate != 0) return;
        host.Neutralize();
        state.Field340 = 0;
        host.RunAnimation(19);
        state.Substate++;
    }

    private static string UnportedState(int value) => value switch
    {
        _ => "original dispatch 0x451350"
    };

    private void AfterState()
    {
        ushort flag = flags.Check(state.State);
        if ((flag & 0x40) != 0 || state.Field390 != 0)
        {
            state.Field394 |= 1;
            state.CombatFlags |= 0x10200;
        }
        else
            state.CombatFlags &= ~0x10200u;

        if ((state.Field394 & 1) != 0)
            state.BodyFlags &= ~0x10u;
        else
        {
            state.BodyFlags |= 0x10;
            state.MinorRadius = 0x80;
        }
    }

    private void UpdateShadow()
    {
        if ((state.Field394 & 2) != 0)
        {
            if (state.ShadowScale < 5) state.ShadowScale = 0;
            else state.ShadowScale -= 5;
        }
        else
        {
            state.ShadowScale += 10;
            if (state.ShadowScale > 0x30) state.ShadowScale = 0x30;
            state.ShadowPosition = new(host.Body.Position.X,
                unchecked(host.Body.Position.Y + (state.SurfaceClearance << 12)), host.Body.Position.Z);
        }
    }
}
