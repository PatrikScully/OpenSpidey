using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.LizMan;

/// <summary>CLizMan::Hit (0x44BA00), SlideFromHit (0x44B5B0) and the states a hit enters.</summary>
public static class LizManHit
{
    private sealed class Landing(LizManState state) : IActorFallHost
    {
        public int LandingY => state.LandingY;
    }

    /// <summary>CLizMan::Hit. Returns the original non-zero result, except a guarded state whose health is still above zero.</summary>
    public static bool Apply(LizManState state, LizManStateFlags flags, LizManAttackOwnership ownership,
        ILizManFollowWaypointsHost host, ActorHit hit)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(flags);
        ArgumentNullException.ThrowIfNull(ownership);
        ArgumentNullException.ThrowIfNull(host);
        if ((hit.Flags & 4) != 0) state.Health = unchecked((short)(state.Health - hit.Damage));
        int kind = (hit.Flags & 2) != 0 ? hit.AttackKind : 0;
        state.Field318 = kind;
        state.Field374 = host.TotalTime;
        state.BehaviorFlags &= ~0xC00u;
        if (kind == 3 && state.Health > 0)
        {
            host.SendSelfMessage(20);
            return true;
        }

        LizManPerception.WarnOtherLizMans(state, host);
        if (state.Health <= 0)
        {
            if (state.State != 20)
            {
                host.Neutralize();
                state.State = 20;
                state.Substate = 0;
                if ((hit.Flags & 0x10) != 0) Slide(state, host, hit.SlideDistance, hit.SlideFrames, hit.Direction);
            }
            return true;
        }

        if ((flags.Check(state.State) & 0x10) != 0) return false;
        host.Neutralize();
        host.PlayPositionalSound((host.Random(2) + 130) | 0x8000);
        state.State = 8;
        state.Substate = 0;
        int animation = 0;
        short distance = hit.SlideDistance;
        if (kind == 1)
        {
            state.MinorRadius = 0;
            animation = 14;
        }
        if (kind == 21) distance = unchecked((short)(distance >> 1));
        if ((hit.Flags & 8) != 0) AimFromHit(state, host, hit.Direction);
        if ((hit.Flags & 0x18) != 0)
        {
            Slide(state, host, distance, hit.SlideFrames, hit.Direction);
            if (animation == 0) animation = 13;
        }
        else if (animation == 0) animation = 12;
        state.Field340 = 0;
        host.RunAnimation(animation);
        return true;
    }

    /// <summary>
    /// CLizMan slide setup (0x44B5B0). A zero frame count is diagnosed and then divides by zero;
    /// the reaction stays on the state Hit already chose.
    /// </summary>
    public static void Slide(LizManState state, ILizManFollowWaypointsHost host, int distance, int frames, FixedVector3 direction)
    {
        state.CombatFlags &= ~0x10u;
        state.Field1F8 = frames;
        host.Actor.BehaviorFlags = state.CombatFlags;
        if (frames == 0) return;
        FixedVector3 offset = new(unchecked(direction.X * distance), 0, unchecked(direction.Z * distance));
        ActorBodyMotion body = host.Body;
        FixedVector3 position = body.Position;
        FixedVector3 start = position with { Y = unchecked(position.Y + ((state.SurfaceClearance - 40) << 12)) };
        FixedVector3 target = position + offset;
        FixedVector3 velocity = new(offset.X / frames, 0, offset.Z / frames);
        ActorPathCheckResult path = host.PathCheckWithHit(start, target);
        if (path.Code == 2)
        {
            int alongX = Abs(unchecked(path.HitPoint.X - start.X));
            int alongZ = Abs(unchecked(path.HitPoint.Z - start.Z));
            int span = alongX > alongZ ? alongX : alongZ;
            int step = alongX > alongZ ? Abs(velocity.X) : Abs(velocity.Z);
            int clipped = step == 0 ? 0 : span / step;
            state.Field1F8 = clipped;
            if (clipped < 4) return;
            state.Field1F8 = clipped - 2;
            target = position + velocity * state.Field1F8;
        }
        else if (path.Code == 4) return;

        if (host.AddPointToPath(position, 0) && host.AddPointToPath(target, 0)) state.CombatFlags &= ~0x10000000u;
        else state.Health = 0;
        host.Actor.BehaviorFlags = state.CombatFlags;
        host.Neutralize();
        if (state.Health <= 0 && state.Field1F8 >= 8)
        {
            if ((state.BehaviorFlags & 0xC00) != 0)
            {
                state.BehaviorFlags |= 0x1000;
                int delta = Normalize(FixedAim.Calculate(target, position).Yaw - body.Angles.Y);
                state.SlidePitchRate = 0;
                state.SlideYawRate = unchecked((short)(((state.BehaviorFlags & 0x400) != 0 ? delta - 4096 : delta + 4096) / state.Field1F8));
            }
            else if (host.PlayerAnimationId is 106 or 113 or 284)
            {
                state.BehaviorFlags |= 0x1000;
                state.Field1F8 = unchecked(state.Field1F8 * 2);
                velocity = new(velocity.X / 2, 0, velocity.Z / 2);
                state.SlideYawRate = 0;
                state.SlidePitchRate = unchecked((short)(4096 / state.Field1F8));
                FixedVector3 look;
                if (host.Random(2) != 0)
                {
                    state.SlidePitchRate = unchecked((short)-state.SlidePitchRate);
                    look = position - velocity * unchecked(2 * state.Field1F8);
                }
                else look = position + velocity * unchecked(2 * state.Field1F8);
                host.Procedures.Attach(ActorLookAtProcedure.ForPoint(host.Actor, look, 0, 80, 200));
            }
        }

        body.Velocity = velocity;
        body.LinearDamping = new(31, 31, 31);
        state.State = 13;
        state.Substate = 0;
    }

    /// <summary>CLizMan::TakeHit (0x44DAA0), AI state 8.</summary>
    public static void TakeHit(LizManState state, LizManAttackOwnership ownership, ILizManFollowWaypointsHost host)
    {
        switch (state.Substate)
        {
            case 0:
                state.Field310 = 0;
                LizManAttackFlags.Clear(state, host.AttackIdentity, ownership);
                if (state.Field318 == 1)
                {
                    state.MinorRadius = 0;
                    state.Substate = 2;
                    return;
                }
                host.Procedures.Attach(ActorLookAtProcedure.ForBody(host.Actor, host.RecoverPlayerBody, 0, 80, 200));
                state.Substate = 1;
                break;
            case 1:
                if (LizManAnimationFollowOn.PendingAnimation != 0xFFFF)
                {
                    state.Field318 = 0;
                    state.State = 25;
                    state.Substate = 0;
                }
                break;
            case 2:
                if (LizManAnimationFollowOn.PendingAnimation == 14)
                {
                    state.MinorRadius = 0x80;
                    state.Substate = 1;
                }
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan TakeHit substate {state.Substate}.");
        }
    }

    /// <summary>CLizMan::DieLizMan (0x44EBB0). State 21 calls it with the instant argument set.</summary>
    public static void Die(LizManState state, LizManAttackOwnership ownership, ILizManFollowWaypointsHost host, bool instant)
    {
        ActorBodyMotion body = host.Body;
        if (body.Velocity.X != 0 || body.Velocity.Z != 0)
        {
            if (state.Field1F8 <= host.ElapsedTicks)
            {
                state.Field1F8 = 0;
                body.Velocity = default;
                body.LinearDamping = new(1, 1, 1);
                if (host.SetHeight(true, 100, 600) == 0)
                {
                    body.Velocity = default;
                    state.State = 18;
                    state.Substate = 0;
                    return;
                }
            }
            else state.Field1F8 = unchecked(state.Field1F8 - host.ElapsedTicks);
        }

        state.Field394 |= 1;
        switch (state.Substate)
        {
            case 0:
                host.NotifyKill(LizManState.Type);
                LizManAttackFlags.Clear(state, host.AttackIdentity, ownership);
                state.CombatFlags |= 0x1000;
                host.Actor.BehaviorFlags = state.CombatFlags;
                state.Field310 = 0;
                if (instant)
                {
                    host.RunDeathStage(0);
                    state.Substate = 3;
                    return;
                }
                host.PlayPositionalSound(32895);
                if ((state.BehaviorFlags & 0x80) == 0)
                {
                    if (host.AnimationId != 14)
                    {
                        CheckFallBack(state, host);
                        state.Field340 = 0;
                        host.RunAnimation(14);
                    }
                    state.Substate++;
                }
                else state.Substate = 5;
                break;
            case 1:
                if (!host.AnimationFinished && LizManAnimationFollowOn.PendingAnimation == 0xFFFF) return;
                if (host.AnimationId == 16)
                {
                    state.Field340 = 0;
                    host.RunAnimation(15);
                }
                state.Field1F8 = 0;
                state.MinorRadius = 0;
                host.RunDeathStage(1);
                state.Field1F8 = 0;
                state.Substate++;
                break;
            case 2:
                if (!host.RunDeathStage(2)) return;
                host.RunDeathStage(3);
                state.Substate++;
                break;
            case 3:
                return;
            case 4:
                int age = state.Field1F8;
                state.Field1F8 = unchecked(age + 1);
                if (age <= 32)
                {
                    if ((unchecked(age + 1) & 4) != 0) host.ItemFlags = unchecked((ushort)(host.ItemFlags & ~1));
                    else host.ItemFlags |= 1;
                }
                else
                {
                    host.RunDeathStage(0);
                    state.Substate = 3;
                }
                break;
            case 5:
                if (LizManAnimationFollowOn.PendingAnimation == 0xFFFF) return;
                state.Field1F8 = 0;
                state.Substate = 6;
                break;
            case 6:
                state.Field1F8 = unchecked(state.Field1F8 + host.ElapsedTicks);
                if (state.Field1F8 >= 0) state.Substate = 1;
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan Die substate {state.Substate}.");
        }
    }

    /// <summary>CLizMan::FlyAcrossRoom (0x44DEC0), AI state 13. A slide lands here.</summary>
    public static void FlyAcrossRoom(LizManState state, LizManAttackOwnership ownership, ILizManFollowWaypointsHost host)
    {
        switch (state.Substate)
        {
            case 0:
                state.Field394 |= 2;
                LizManAttackFlags.Clear(state, host.AttackIdentity, ownership);
                state.Field310 = 0;
                if (state.Field318 is 1 or 2) state.MinorRadius = 0;
                ActorBodyMotion launched = host.Body;
                int dominant = launched.Velocity.X > launched.Velocity.Z ? launched.Velocity.X : launched.Velocity.Z;
                int product = unchecked(state.Field1F8 * dominant);
                int magnitude = unchecked((product ^ (product >> 31)) - (product >> 31));
                state.Field340 = 0;
                if (magnitude < 0x100000)
                {
                    int clip = (state.BehaviorFlags & 0x400) != 0 ? 0x22
                        : (state.BehaviorFlags & 0x800) != 0 ? 33 : 12;
                    host.RunAnimation(clip);
                }
                else host.RunAnimation(0x15);
                if (state.Field1F8 == 666) state.Field1F8 = 20;
                if (state.Health <= 0)
                {
                    state.Substate = 10;
                    state.Field394 |= 1;
                }
                else state.Substate++;
                break;
            case 1:
                state.Field394 |= 2;
                LizManPhysics.Advance(host.Body, host.AnimationId, host.AnimationFrame, host.ElapsedTicks, out _);
                if (state.Field1F8 > host.ElapsedTicks)
                {
                    state.Field1F8 = unchecked(state.Field1F8 - host.ElapsedTicks);
                    return;
                }
                state.Field1F8 = 0;
                StopSlide(host);
                if (ShouldFall(state, host, 200, state.Field398) != 0)
                {
                    state.BehaviorFlags &= ~2u;
                    state.State = 18;
                    state.Substate = 0;
                    return;
                }
                host.SetHeight(true, 100, 600);
                if (state.Field318 is 1 or 2)
                {
                    CheckFallBack(state, host);
                    state.Field340 = 0;
                    host.RunAnimation(14);
                    state.Substate++;
                }
                else if (host.AnimationId == 21)
                {
                    state.Field340 = 0;
                    host.RunAnimation(5);
                    state.State = 25;
                    state.Substate = 0;
                }
                else state.Substate = 5;
                break;
            case 2:
                host.SetHeight(false, 100, 600);
                if (LizManAnimationFollowOn.PendingAnimation == 0xFFFF) return;
                state.MinorRadius = 0x80;
                state.Substate++;
                break;
            case 3:
                if (host.SetHeight(false, 100, 600) != 2 || LizManAnimationFollowOn.PendingAnimation == 0xFFFF) return;
                state.State = state.Field1F0 != 0 || state.Field1F4 > 0 ? 2 : 1;
                state.Substate = 0;
                break;
            case 5:
                if (host.SetHeight(false, 100, 600) != 2 || LizManAnimationFollowOn.PendingAnimation == 0xFFFF) return;
                state.State = 25;
                state.Substate = 0;
                break;
            case 10:
                state.Field394 |= 3;
                LizManPhysics.Advance(host.Body, host.AnimationId, host.AnimationFrame, host.ElapsedTicks, out _);
                if ((state.BehaviorFlags & 0x1000) != 0)
                {
                    short speed = unchecked((short)host.ElapsedTicks);
                    ActorBodyMotion spinning = host.Body;
                    spinning.Angles = new(
                        unchecked((short)(spinning.Angles.X + state.SlidePitchRate * speed)),
                        unchecked((short)(spinning.Angles.Y + state.SlideYawRate * speed)),
                        spinning.Angles.Z);
                }
                if (state.Field1F8 > host.ElapsedTicks)
                {
                    state.Field1F8 = unchecked(state.Field1F8 - host.ElapsedTicks);
                    return;
                }
                state.Field1F8 = 0;
                StopSlide(host);
                if (ShouldFall(state, host, 200, state.Field398) != 0)
                {
                    state.BehaviorFlags &= ~2u;
                    state.State = 18;
                    state.Substate = 0;
                    return;
                }
                host.Neutralize();
                host.SetHeight(true, 100, 600);
                state.State = 20;
                state.Substate = 0;
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan FlyAcrossRoom substate {state.Substate}.");
        }
    }

    /// <summary>CLizMan::Fall (0x44EFA0), AI state 18.</summary>
    public static void Fall(LizManState state, LizManAttackOwnership ownership, ILizManFollowWaypointsHost host)
    {
        state.Field394 |= 3;
        switch (state.Substate)
        {
            case 0:
                LizManAttackFlags.Clear(state, host.AttackIdentity, ownership);
                state.Field310 = 0;
                goto case 1;
            case 1:
                host.Body.Acceleration = host.Body.Acceleration with { Y = 147456 };
                host.Procedures.Attach(new ActorFallProcedure(host.Actor, new Landing(state), 4));
                if ((state.BehaviorFlags & 2) == 0)
                {
                    state.Field340 = 0;
                    host.RunAnimation(0x15);
                }
                state.Substate++;
                host.PlayPositionalSound(32895);
                state.Field1F8 = 120;
                break;
            case 2:
                if (host.Body.Velocity.Y >= 0x80000) host.Body.Velocity = host.Body.Velocity with { Y = 0x80000 };
                if ((host.Actor.CompletionFlags & 4) != 0)
                {
                    host.Actor.CompletionFlags &= ~4u;
                    state.Health = 0;
                    state.Field29C = host.Body.Position.Y;
                    int ground = unchecked(host.Body.Position.Y + (state.SurfaceClearance << 12));
                    state.ShadowGroundY = ground;
                    host.ShadowGroundY = ground;
                    host.Neutralize();
                    state.State = 20;
                    state.Substate = 0;
                }
                else if (state.Field1F8 <= host.ElapsedTicks)
                {
                    state.Field1F8 = 0;
                    state.Health = 0;
                    host.Neutralize();
                    state.State = 21;
                    state.Substate = 0;
                }
                else state.Field1F8 = unchecked(state.Field1F8 - host.ElapsedTicks);
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan Fall substate {state.Substate}.");
        }
    }

    /// <summary>CLizMan::CheckFallBack (0x44EAD0).</summary>
    public static void CheckFallBack(LizManState state, ILizManFollowWaypointsHost host)
    {
        int forward = ((state.CombatFlags & 0x10) != 0 ? -75 : 75) << 12;
        (short sine, short cosine) = GameAngle.Heading(host.Body.Angles.Y);
        FixedVector3 offset = new(unchecked((forward >> 3) * sine) >> 9, 0, unchecked((forward >> 3) * cosine) >> 9);
        if (host.PathCheck(host.Body.Position, host.Body.Position + offset) == 2)
            host.Procedures.Attach(new ActorYawRotationProcedure(host.Actor, 2047, 4, 0));
    }

    /// <summary>CBaddy::ShouldFall (0x404810). The 0x400 bit it writes is CBaddy 0x2A8.</summary>
    public static int ShouldFall(LizManState state, ILizManHost host, int above, int maximumDrop)
    {
        int ground = host.GroundHeight(host.Body.Position, above, 4096, 0);
        if (ground == -1)
        {
            state.LandingY = unchecked(host.Body.Position.Y - 100);
            host.KillShadow();
            state.CombatFlags &= ~0x400u;
            host.Actor.BehaviorFlags = state.CombatFlags;
            return -1;
        }
        int target = unchecked(ground - (state.SurfaceClearance << 12));
        if (unchecked(target - host.Body.Position.Y) <= maximumDrop) return 0;
        host.KillShadow();
        state.CombatFlags |= 0x400;
        state.LandingY = target;
        host.Actor.BehaviorFlags = state.CombatFlags;
        return unchecked(target - host.Body.Position.Y);
    }

    private static void StopSlide(ILizManHost host)
    {
        host.Body.Velocity = default;
        host.Body.LinearDamping = new(1, 1, 1);
    }

    private static void AimFromHit(LizManState state, ILizManHost host, FixedVector3 direction)
    {
        ActorBodyMotion body = host.Body;
        int delta = Normalize(FixedAim.Calculate(body.Position + (direction << 12), body.Position).Yaw - body.Angles.Y);
        if (delta < -256) state.BehaviorFlags |= 0x800;
        else if (delta > 256) state.BehaviorFlags |= 0x400;
    }

    private static int Normalize(int delta)
    {
        if (delta < -2048) return delta + 4096;
        if (delta > 2048) return delta - 4096;
        return delta;
    }

    private static int Abs(int value) => value < 0 ? unchecked(-value) : value;
}
