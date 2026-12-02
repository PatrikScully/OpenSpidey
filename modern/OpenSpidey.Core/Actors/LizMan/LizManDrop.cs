using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.LizMan;

/// <summary>CLizMan::ControlledDrop (0x44F850) and ClimbUp (0x44F640).</summary>
public static class LizManDrop
{
    /// <summary>CLizMan::ControlledDrop (0x44F850), AI state 19.</summary>
    public static void ControlledDrop(LizManState state, LizManAttackOwnership ownership, ILizManFollowWaypointsHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(ownership);
        ArgumentNullException.ThrowIfNull(host);
        switch (state.Substate)
        {
            case 0:
                state.Field394 |= 1;
                if (LizManAnimationFollowOn.PendingAnimation != 37) return;
                LizManAttackFlags.Clear(state, host.AttackIdentity, ownership);
                state.Field310 = 0;
                host.Body.Acceleration = host.Body.Acceleration with { Y = 0x10000 };
                state.Field1F8 = 120;
                if ((host.Body.MovementFlags & 1) != 0)
                {
                    host.Body.MovementFlags &= ~1u;
                    host.Body.Angles = host.Body.Angles with { X = 0, Z = 0 };
                }
                state.Substate++;
                break;
            case 1:
                if (host.Body.Velocity.Y >= 0x80000)
                    host.Body.Velocity = host.Body.Velocity with { Y = 0x80000 };
                int ground = host.GroundHeight(host.Body.Position, 128,
                    unchecked(state.SurfaceClearance + (host.Body.Velocity.Y >> 12)), 0);
                if (ground == -1)
                {
                    if (state.Field1F8 <= host.ElapsedTicks)
                    {
                        state.Field1F8 = 0;
                        state.Health = 0;
                        host.Neutralize();
                        state.State = 21;
                        state.Substate = 0;
                    }
                    else state.Field1F8 = unchecked(state.Field1F8 - host.ElapsedTicks);
                    return;
                }
                int height = unchecked(ground - (state.SurfaceClearance << 12));
                host.Body.Position = host.Body.Position with { Y = height };
                state.Field29C = height;
                state.ShadowGroundY = ground;
                host.ShadowGroundY = ground;
                host.SetHeight(true, 100, 600);
                host.Neutralize();
                state.MinorRadius = 0x80;
                host.PlayPositionalSound(32900);
                state.Field340 = 0;
                host.RunAnimation(0x27);
                host.KillShadow();
                state.Substate++;
                break;
            case 2:
                if (LizManAnimationFollowOn.PendingAnimation == 0xFFFF) return;
                if ((host.Body.MovementFlags & 1) != 0)
                {
                    host.Body.MovementFlags &= ~1u;
                    host.Body.Angles = host.Body.Angles with { X = 0, Z = 0 };
                }
                state.Field390 = 0;
                state.Field1F4 = -1;
                host.PlayPositionalSound(unchecked((135 - (host.Random(2) != 0 ? 1 : 0)) | 0x8000));
                state.Substate = 0;
                state.State = host.PlayerUnavailable != 0 ? 1 : 3;
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan ControlledDrop substate {state.Substate}.");
        }
    }

    /// <summary>CLizMan::SubwayFlyback (0x44EE60), AI state 24.</summary>
    public static void SubwayFlyback(LizManState state, LizManAttackOwnership ownership, ILizManPerceptionHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(ownership);
        ArgumentNullException.ThrowIfNull(host);
        if (state.Substate == 0)
        {
            LizManAttackFlags.Clear(state, host.AttackIdentity, ownership);
            state.Field340 = 0;
            host.RunAnimation(0x15);
            host.PlayPositionalSound(32895);
            state.Field310 = 0;
            state.MinorRadius = 0;
            host.Body.Acceleration = host.Body.Acceleration with { Y = 0 };
            host.Body.Velocity = default;
            state.Field1F8 = 90;
            host.Body.AngularVelocity = new ActorAngles(
                unchecked((short)(host.Random(128) - 64)),
                unchecked((short)(host.Random(128) - 64)),
                host.Body.AngularVelocity.Z);
            state.Substate++;
        }
        else if (state.Substate != 1)
            throw new InvalidDataException($"Unknown LizMan SubwayFlyback substate {state.Substate}.");

        if (state.Field1F8 <= host.ElapsedTicks)
        {
            state.Field1F8 = 0;
            state.State = 20;
            state.Substate = 0;
            return;
        }
        int elapsed = host.ElapsedTicks;
        state.Field1F8 = unchecked(state.Field1F8 - elapsed);
        host.Body.Angles = new ActorAngles(
            unchecked((short)(host.Body.Angles.X + elapsed * host.Body.AngularVelocity.X)),
            unchecked((short)(host.Body.Angles.Y + elapsed * host.Body.AngularVelocity.Y)),
            host.Body.Angles.Z).Mask();
        host.Body.Position = host.Body.Position with
        { Z = unchecked(host.Body.Position.Z - 393216 * elapsed) };
    }

    /// <summary>CLizMan::Acknowledge (0x44FFE0), AI state 17.</summary>
    public static void Acknowledge(LizManState state, ILizManHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        switch (state.Substate)
        {
            case 0:
                host.Neutralize();
                state.Field340 = 0;
                host.RunAnimation(0);
                host.Procedures.Attach(ActorLookAtProcedure.ForBody(host.Actor, host.RecoverPlayerBody, 2, 70, 200));
                state.Substate++;
                break;
            case 1:
                // Binary waits on CBody byte 0x142; climb latch Field390 covers the authored climb-exit path.
                if (state.Field390 == 0 && LizManAnimationFollowOn.PendingAnimation == 0xFFFF) return;
                state.State = 25;
                state.Substate = 0;
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan Acknowledge substate {state.Substate}.");
        }
    }

    /// <summary>CLizMan::ClimbUp (0x44F640), AI state 22. Requires Field390 climb latch.</summary>
    public static void ClimbUp(LizManState state, ILizManFightHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        state.Field394 |= 1;
        if (state.Substate != 0 || state.Field390 == 0) return;
        FixedVector3 hook = host.SampleHook(1);
        int ground = host.GroundHeight(hook, 128, 512, 0);
        if (ground == -1) ground = hook.Y;
        int height = unchecked(ground - (state.SurfaceClearance << 12));
        host.Body.Position = hook with { Y = height };
        state.Field29C = height;
        state.ShadowGroundY = ground;
        host.ShadowGroundY = ground;
        host.Body.Velocity = default;
        state.Field340 = 0;
        host.RunAnimation(5);
        if ((host.Body.MovementFlags & 1) != 0)
        {
            host.Body.MovementFlags &= ~1u;
            host.Body.Angles = host.Body.Angles with { X = 0, Z = 0 };
        }
        state.Field390 = 0;
        state.Field1F4 = -1;
        state.MinorRadius = 0x80;
        host.KillShadow();
        state.Field374 = unchecked(host.TotalTime - 240);
        if (host.PlayerUnavailable != 0 || !host.LineOfSight(host.Body.Position, host.PlayerPosition))
        {
            state.State = 1;
            state.Substate = 0;
            return;
        }
        host.PlaySoundAt(unchecked((135 - (host.Random(2) != 0 ? 1 : 0)) | 0x8000), host.Body.Position);
        state.State = 3;
        state.Substate = 0;
    }
}
