using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.LizMan;

/// <summary>CLizMan state 16 (0x44FAF0): ride the player's zip-dive path.</summary>
public static class LizManZip
{
    private const int ZipAction = 0x8000000;

    public static void Advance(LizManState state, ILizManFightHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        switch (state.Substate)
        {
            case 0:
                host.Neutralize();
                state.Field340 = 0;
                host.RunAnimation(0x16);
                state.Substate++;
                break;
            case 1:
                if (LizManAnimationFollowOn.PendingAnimation != 0xFFFF)
                    ApplyZipPose(state, host);
                if (!TryStepAlongPath(state, host)) break;
                host.Body.AngularVelocity = host.Body.AngularVelocity with { Y = 0 };
                host.Body.AngularAcceleration = host.Body.AngularAcceleration with { Y = 0 };
                if (host.RecoverPlayerBody() is { } player)
                    host.Body.Angles = host.Body.Angles with { Y = player.Angles.Y };
                state.Field1F0 = unchecked(state.Field1F0 - 1);
                state.Substate++;
                break;
            case 2:
                // CPlayer helper 0x4BB810: keep zip bit while the player still owns the dive.
                if (host.PlayerActionState != ZipAction)
                    state.CombatFlags &= ~0x40u;
                if (LizManAnimationFollowOn.PendingAnimation != 0xFFFF)
                    ApplyZipPose(state, host);
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan zip substate {state.Substate}.");
        }
    }

    private static void ApplyZipPose(LizManState state, ILizManFightHost host)
    {
        if (host.PlayerActionState == ZipAction)
        {
            if (host.AnimationId is not (23 or 24))
            {
                state.Field340 = 0;
                host.RunAnimation(0x17);
            }
            state.BehaviorFlags |= 4;
        }
        else
        {
            if (host.AnimationId != 25)
            {
                state.Field340 = 0;
                host.RunAnimation(0x19);
            }
            state.BehaviorFlags &= ~4u;
        }
    }

    private static bool TryStepAlongPath(LizManState state, ILizManFightHost host)
    {
        if (state.JumpPositions is null || state.Field1F0 < 0 || state.Field1F0 >= state.JumpPositions.Length)
            return true;
        FixedVector3 target = state.JumpPositions[state.Field1F0];
        FixedVector3 position = host.Body.Position;
        int dx = Abs(unchecked(position.X - target.X));
        int dz = Abs(unchecked(position.Z - target.Z));
        if (dx >= 16 || dz >= 16)
        {
            // CBaddy::TurnToFace (0x4030C0) toward the player yaw, then half-step to the point.
            if (host.RecoverPlayerBody() is { } player)
                host.Body.Angles = host.Body.Angles with { Y = player.Angles.Y };
            host.Body.Position = new(
                unchecked(position.X + ((target.X - position.X) >> 1)),
                position.Y,
                unchecked(position.Z + ((target.Z - position.Z) >> 1)));
            return false;
        }
        return true;
    }

    private static int Abs(int value)
    {
        int sign = value >> 31;
        return unchecked((value ^ sign) - sign);
    }
}
