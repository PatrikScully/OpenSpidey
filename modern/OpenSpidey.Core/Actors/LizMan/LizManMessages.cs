using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.LizMan;

public interface ILizManMessageHost : ILizManPerceptionHost
{
    /// <summary>CBaddy 0x2F0 route flags.</summary>
    uint RouteFlags { get; set; }
    /// <summary>Mem_RecoverPointer on a CMessage sender handle; null when the sender is gone.</summary>
    FixedVector3? RecoverSenderPosition(object? handle);
    /// <summary>CBaddy::PathCheck (0x403310) with clearance 55 and a hit point seeded with <paramref name="to"/>.</summary>
    ActorPathCheckResult PathCheckWithHit(FixedVector3 from, FixedVector3 to);
}

/// <summary>Web/pose hooks used by ProcessMessages cases 0xE/0xF/0x14. Optional until the Godot host implements ILizManWebHost.</summary>
public interface ILizManMessageWebHost : ILizManMessageHost
{
    IThugTrapWeb? RecoverTrapWeb(bool tug);
    void AttachStateSwitchMessage(int message);
    bool HasJoints { get; }
    short GetJointRoll(int index);
    void SetJointRoll(int index, short roll);
    void ApplyWebWrapPose();
}

/// <summary>CLizMan::ProcessMessages (0x450640) and RunToWhereActionIs (0x450270).</summary>
public static class LizManMessages
{
    public static void Process(LizManState state, ThugMessageQueue messages, ILizManMessageHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(messages);
        ArgumentNullException.ThrowIfNull(host);
        ILizManMessageWebHost? web = host as ILizManMessageWebHost;
        for (ThugMessage? message = messages.Head; message is not null; message = message.Next)
        {
            int current = state.State;
            if (current == 20 && message.Code < 11)
            {
                message.Flags |= 1;
                continue;
            }
            switch (message.Code)
            {
                case 5:
                    if (current != 14)
                    {
                        host.Neutralize();
                        state.State = 14;
                        state.Substate = 0;
                        break;
                    }
                    if (state.Substate is not (3 or 2)) continue;
                    state.Field1F8 = 0;
                    state.Substate = 2;
                    break;
                case 6:
                    if (current == 15) break;
                    host.Neutralize();
                    state.State = 15;
                    state.Substate = 0;
                    web?.AttachStateSwitchMessage(15);
                    break;
                case 7:
                    if (state.Field390 == 0 && current is 2 or 1 &&
                        host.RecoverSenderPosition(message.SenderHandle) is { } sender)
                        RunToWhereActionIs(state, host, sender);
                    break;
                case 0xA:
                    if (current is 2 or 1) RunToWhereActionIs(state, host, message.Vector0);
                    state.Field374 = host.TotalTime;
                    break;
                case 0xE:
                    if ((state.BehaviorFlags & 0x40) != 0) break;
                    web?.RecoverTrapWeb(false)?.Burst();
                    break;
                case 0xF:
                    if (current == 10) web?.AttachStateSwitchMessage(15);
                    else web?.RecoverTrapWeb(true)?.Burst();
                    break;
                case 0x13:
                    if (host.Body.Angles.X != 0)
                    {
                        host.Body.Angles = host.Body.Angles with { X = 0 };
                        host.Body.Position = host.Body.Position with
                        { Y = unchecked(host.Body.Position.Y + 6144 * state.Field33C) };
                    }
                    state.Field33C = 0;
                    state.BehaviorFlags &= ~0x20u;
                    break;
                case 0x14:
                    if (web is null) break;
                    if (!web.HasJoints) web.ApplyWebWrapPose();
                    if (current == 20 || message.Age++ >= 8)
                    {
                        // Pose joints are 12 bytes; +64 and +100 are RotationZ of joints 5 and 8.
                        web.SetJointRoll(5, 0);
                        web.SetJointRoll(8, 0);
                        host.ItemFlags = unchecked((ushort)(host.ItemFlags & ~4));
                        break;
                    }
                    host.ItemFlags |= 4;
                    if (message.Age >= 4)
                    {
                        web.SetJointRoll(5, unchecked((short)(web.GetJointRoll(5) >> 1)));
                        web.SetJointRoll(8, unchecked((short)(web.GetJointRoll(8) >> 1)));
                    }
                    else
                    {
                        web.SetJointRoll(5, unchecked((short)(web.GetJointRoll(5) + (800 >> message.Age))));
                        web.SetJointRoll(8, unchecked((short)(web.GetJointRoll(8) - (800 >> message.Age))));
                    }
                    web.ApplyWebWrapPose();
                    continue;
                default:
                    break;
            }
            message.Flags |= 1;
        }
        messages.Cleanup();
    }

    public static void RunToWhereActionIs(LizManState state, ILizManMessageHost host, FixedVector3 action)
    {
        FixedVector3 position = host.Body.Position;
        if (unchecked((uint)LizManJumpScan.ApproximateDistance(position, action)) > 0x5DC) return;
        if (!host.AddPointToPath(position, 0x5DC)) return;
        FixedVector3 approach = new(
            unchecked(action.X + (action.X - position.X <= 0 ? 409600 : -409600)), position.Y,
            unchecked(action.Z + (action.Z - position.Z <= 0 ? 409600 : -409600)));
        if (host.PlayerUnavailable == 0 && host.PathCheck(position, host.PlayerPosition) == 0 &&
            host.AddPointToPath(host.PlayerPosition, 0x5DC))
        {
            Commit(state, host);
            return;
        }
        ActorPathCheckResult result = host.PathCheckWithHit(position, approach);
        approach = result.HitPoint;
        if (result.Code == 0)
        {
            if (host.AddPointToPath(approach, 0x5DC)) Commit(state, host);
            return;
        }
        if (result.Code != 2 || unchecked((uint)LizManJumpScan.ApproximateDistance(approach, position)) < 0x64) return;
        FixedVector3 partial = (((approach - position) >> 12) * 3700) + position;
        if (host.AddPointToPath(partial, 0)) Commit(state, host);
    }

    private static void Commit(LizManState state, ILizManMessageHost host)
    {
        host.Neutralize();
        state.State = 2;
        state.Field374 = unchecked(host.TotalTime - 240);
        state.CombatFlags &= ~0x10000000u;
        host.RouteFlags |= 1;
        state.Substate = 0;
    }
}
