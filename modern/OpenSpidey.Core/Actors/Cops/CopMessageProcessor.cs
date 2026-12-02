using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Cops;

public interface ICopMessageHost
{
    ushort ItemFlags { get; set; }
    /// <summary>CBaddy 0x2F0.</summary>
    uint RouteFlags { get; set; }
    FixedVector3 PlayerPosition { get; }
    /// <summary>CPlayer byte 0x57C.</summary>
    int PlayerUnavailableFlag { get; }
    void Neutralize();
    void PlayPositionSound(ushort sound, FixedVector3 position, int pitch);
    void SendSelfMessage(int code);
    /// <summary>Mem_RecoverPointer on the message's 0x18 handle; the sender's CBody position.</summary>
    bool TryGetMessageSenderPosition(ThugMessage message, out FixedVector3 position);
    /// <summary>CSuper::ApplyPose (0x460E80) with 0x549264 (police) or 0x549344 (SWAT); it creates 0x188 joints.</summary>
    void ApplyFallPose(bool police);
    bool HasJoints { get; }
    /// <summary>Word 2 of the twelve-byte joint <paramref name="index"/> under 0x188.</summary>
    short GetJointRoll(int index);
    void SetJointRoll(int index, short roll);
    /// <summary>Mem_RecoverPointer(0x104) then CTrapWebEffect::Burst (0x4F8600).</summary>
    void BurstTrapWeb();
    /// <summary>Mem_RecoverPointer(0x10C) then CTrapWebEffect::Burst (0x4F8600).</summary>
    void BurstTugWeb();
    /// <summary>Deletes the 0x380 CGPolyLine laser sight.</summary>
    void ClearLaser();
    /// <summary>CBaddy::PathCheck (0x403310); <paramref name="initialHit"/> is the output buffer's prior contents.</summary>
    ActorPathCheckResult CheckMessagePath(FixedVector3 from, FixedVector3 to, bool wantHitPoint, int clearance, FixedVector3 initialHit);
    bool AddPointToPath(FixedVector3 point, int argument);
}

/// <summary>CCop::ProcessMessages (0x42F470) and CCop::RunToWhereTheActionIs (0x42EFC0).</summary>
public static class CopMessageProcessor
{
    public static void Process(CopState state, ActorProcedureState actor, ActorProcedureList procedures,
        CopCombatCoordinator combat, ThugMessageQueue messages, ICopMessageHost host)
    {
        ArgumentNullException.ThrowIfNull(state); ArgumentNullException.ThrowIfNull(actor);
        ArgumentNullException.ThrowIfNull(procedures); ArgumentNullException.ThrowIfNull(combat);
        ArgumentNullException.ThrowIfNull(messages); ArgumentNullException.ThrowIfNull(host);
        for (ThugMessage? message = messages.Head; message is not null; message = message.Next)
        {
            int current = state.State;
            if (current != 26 || message.Code >= 11)
            {
                switch (message.Code)
                {
                    case 5:
                        if (current != 18)
                        {
                            host.Neutralize();
                            state.State = 18; state.Substate = 0;
                            break;
                        }
                        if (state.Substate is not (3 or 2)) continue;
                        state.ActionCounter = 0;
                        state.Substate = 2;
                        break;
                    case 6:
                        if (current == 19) break;
                        host.Neutralize();
                        host.PlayPositionSound(0x800E, actor.Body.Position, 0);
                        state.State = 19; state.Substate = 0;
                        AttachStateMessage();
                        break;
                    case 7:
                        if ((current is 2 or 1) && host.TryGetMessageSenderPosition(message, out FixedVector3 sender))
                            RunToWhereTheActionIs(state, actor, sender, host);
                        break;
                    case 10:
                        if (current is 2 or 1) RunToWhereTheActionIs(state, actor, message.Vector0, host);
                        state.AlertTicks = 300;
                        break;
                    case 12:
                        host.ApplyFallPose(state.IsPolice);
                        if (state.State != 26)
                        {
                            host.SetJointRoll(1, unchecked((short)(host.GetJointRoll(1) >> 1)));
                            if (host.GetJointRoll(1) > 1) continue;
                        }
                        host.SetJointRoll(1, 0);
                        if (ReferenceEquals(combat.FightOwner, state) && state.State != 9) combat.FightOwner = null;
                        host.ItemFlags = unchecked((ushort)(host.ItemFlags & ~4));
                        break;
                    case 14:
                        if ((state.CombatFlags & 0x40) == 0)
                        {
                            host.BurstTrapWeb();
                            host.PlayPositionSound(0x802D, actor.Body.Position, 0);
                        }
                        break;
                    case 15:
                        if (current == 14) AttachStateMessage();
                        else host.BurstTugWeb();
                        break;
                    case 17:
                        host.ClearLaser();
                        break;
                    case 19:
                        if (actor.Body.Angles.X != 0)
                        {
                            actor.Body.Angles = actor.Body.Angles with { X = 0 };
                            actor.Body.Position = actor.Body.Position with
                            { Y = unchecked(actor.Body.Position.Y + 6144 * state.YankOscillationTicks) };
                        }
                        state.YankOscillationTicks = 0;
                        state.CombatFlags &= ~0x20u;
                        break;
                    case 20:
                        if (!host.HasJoints) host.ApplyFallPose(state.IsPolice);
                        if (state.State == 26 || message.Age++ >= 8)
                        {
                            host.SetJointRoll(3, 0);
                            host.SetJointRoll(7, 0);
                            host.ItemFlags = unchecked((ushort)(host.ItemFlags & ~4));
                            break;
                        }
                        host.ItemFlags |= 4;
                        if (message.Age >= 4)
                        {
                            host.SetJointRoll(3, unchecked((short)(host.GetJointRoll(3) >> 1)));
                            host.SetJointRoll(7, unchecked((short)(host.GetJointRoll(7) >> 1)));
                        }
                        else
                        {
                            host.SetJointRoll(3, unchecked((short)(host.GetJointRoll(3) + (800 >> message.Age))));
                            host.SetJointRoll(7, unchecked((short)(host.GetJointRoll(7) - (800 >> message.Age))));
                        }
                        host.ApplyFallPose(state.IsPolice);
                        continue;
                }
            }
            message.Flags |= 1;
        }
        messages.Cleanup();

        void AttachStateMessage() => procedures.Attach(new CopStateSwitchMessageProcedure(state, 15, host.SendSelfMessage));
    }

    public static void RunToWhereTheActionIs(CopState state, ActorProcedureState actor, FixedVector3 target, ICopMessageHost host)
    {
        FixedVector3 position = actor.Body.Position;
        if (CrapDistance(position, target) > 3500) return;
        if (!host.AddPointToPath(position, 0)) return;
        FixedVector3 farPoint = new(
            unchecked(target.X + (unchecked(target.X - position.X) <= 0 ? 409600 : -409600)), position.Y,
            unchecked(target.Z + (unchecked(target.Z - position.Z) <= 0 ? 409600 : -409600)));
        bool added;
        if (host.PlayerUnavailableFlag == 0 && host.CheckMessagePath(position, host.PlayerPosition, false, 55, default).Code == 0 &&
            host.AddPointToPath(host.PlayerPosition, 0))
            added = true;
        else
        {
            // The far point is both destination and hit output.
            ActorPathCheckResult path = host.CheckMessagePath(position, farPoint, true, 55, farPoint);
            farPoint = path.HitPoint;
            if (path.Code == 0)
            {
                if (!host.AddPointToPath(farPoint, 0)) return;
                added = true;
            }
            else if (path.Code == 2)
            {
                if (CrapDistance(farPoint, position) < 100) return;
                added = host.AddPointToPath(((farPoint - position) >> 12) * 3700 + position, 0);
            }
            else return;
        }
        if (!added) return;
        host.Neutralize();
        host.RouteFlags |= 1;
        actor.BehaviorFlags &= ~0x10000000u;
        state.AlertTicks = 60;
        state.State = 2; state.Substate = 0;
    }

    /// <summary>Utils_CrapDist (0x4E6220).</summary>
    private static uint CrapDistance(FixedVector3 first, FixedVector3 second)
    {
        int largest = ThugPerception.SourceAbs(unchecked(first.X - second.X));
        int middle = ThugPerception.SourceAbs(unchecked(first.Y - second.Y));
        int smallest = ThugPerception.SourceAbs(unchecked(first.Z - second.Z));
        if (largest < middle) (largest, middle) = (middle, largest);
        if (middle < smallest) (middle, smallest) = (smallest, middle);
        if (largest < middle) (largest, middle) = (middle, largest);
        return unchecked((uint)(unchecked(largest + (middle >> 1) + (smallest >> 2)) >> 12));
    }
}
