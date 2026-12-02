using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.LizMan;

/// <summary>One other type-317 baddy as SetAttackFlags and the fight probe see it.</summary>
public readonly record struct LizManCombatant(object Identity, LizManState State, ILizManPerceptionHost Host);

/// <summary>Chase, melee and spit queries that the guard and follow hosts do not need.</summary>
public interface ILizManFightHost : ILizManFollowWaypointsHost
{
    /// <summary>CBody mPlayerDist (0xE4), written by the actor list before AI.</summary>
    int PlayerDistance { get; }
    /// <summary>MechList action state at 0xE1C.</summary>
    int PlayerActionState { get; }
    void CycleAnimation(int animation);
    void PlaySoundAt(int id, FixedVector3 position);
    /// <summary>M3d hook sample (0x453D60). Part 0 is the spit origin.</summary>
    FixedVector3 SampleHook(int part);
    void SpawnSpit(FixedVector3 position, short pitch, short yaw, int speed, int parameter);
    void AttachPlayerLook(uint completionMask, int rate, int tolerance);
    void AttachMove(FixedVector3 destination, int speed, int turn, int tolerance, uint completionMask);
    void AttachAttackMonitor(int startFrame, uint hookMask, int frameCount, uint completionMask);
    bool TryGetCombatant(object identity, out LizManCombatant combatant);
    /// <summary>One-frame claw trail at the AI epilogue. Part 3 is 0x3A2, part 2 is 0x3A3.</summary>
    void PulseClaw(int part);
    /// <summary>Reduced CPlayer::CheckSwitchToGrabbedMode (0x4BE3E0): action bit 1, then action 0x10000000 and anim 150.</summary>
    bool TryBeginTailGrab(FixedVector3 contact, FixedVector3 direction);
    /// <summary>MechList byte 0x564, set when the bite combo releases.</summary>
    void MarkPlayerBite();
    void HitPlayer(ActorHit hit);
}

/// <summary>
/// CLizMan::ChasePlayer (0x44BC70), AttackPlayer (0x44CD70), ShootPlayer (0x44D610)
/// and BackpedalPlease (0x450480), plus RunAppropriateAnim, SetAnimMode and SetAttackFlags.
/// </summary>
public static class LizManFight
{
    private const int CloseReach = 256;
    private const int HeightReach = 204800;
    private const int ClaimHeight = 0xC8000;
    private const int Voice = 134;

    /// <summary>CLizMan::BackpedalPlease (0x450480), AI state 9.</summary>
    public static void Backpedal(LizManState state, ILizManFightHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        switch (state.Substate)
        {
            case 0:
            {
                host.Neutralize();
                state.Field1F8 = 0;
                FixedVector3 position = host.Body.Position;
                FixedVector3 player = host.PlayerPosition;
                FixedVector3 retreat = new(
                    unchecked(position.X + 6 * ((position.X - player.X) >> 2)),
                    position.Y,
                    unchecked(position.Z + 6 * ((position.Z - player.Z) >> 2)));
                if (host.AddPointToPath(position, 0) && host.AddPointToPath(retreat, 0))
                {
                    FixedVector3 unit = FixedVectorMath.Normalize((position - player) with { Y = 0 });
                    host.Body.LocalVelocity = (unit * 2) >> 12;
                }
                state.Field340 = 0;
                host.RunAnimation(0xC);
                state.Substate++;
                break;
            }
            case 1:
                LizManPhysics.Advance(host.Body, host.AnimationId, host.AnimationFrame, host.ElapsedTicks, out _);
                if (state.Field1F8 <= host.ElapsedTicks) state.Field1F8 = 0;
                else state.Field1F8 = unchecked(state.Field1F8 - host.ElapsedTicks);
                if (LizManAnimationFollowOn.PendingAnimation == 0xFFFF) return;
                host.Neutralize();
                state.State = 25;
                state.Substate = 0;
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan Backpedal substate {state.Substate}.");
        }
    }

    public static void Chase(LizManState state, LizManAttackOwnership ownership, ILizManFightHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(ownership);
        ArgumentNullException.ThrowIfNull(host);
        int animation = host.AnimationId;
        RunAppropriate(state, host);
        if (host.AnimationId != animation) state.Field340 = 0;
        switch (state.Substate)
        {
            case 0:
                host.Neutralize();
                int counter = state.Field324;
                state.Field378 = 0;
                if (counter > 600)
                {
                    state.State = 7;
                    state.Substate = 0;
                    return;
                }
                Pursue(state, ownership, host);
                break;
            case 1:
                Pursue(state, ownership, host);
                break;
            case 2:
                AdvanceWaypoint(state, host);
                break;
            case 3:
                FollowPath(state, ownership, host);
                break;
            case 4:
                if ((state.Field39C & 1) == 0) { state.Substate = 20; return; }
                if (LizManPerception.DistanceToPlayer(state, host, 2) >= CloseReach ||
                    Abs(unchecked(host.Body.Position.Y - host.PlayerPosition.Y)) >= HeightReach)
                {
                    state.Substate = 20;
                    return;
                }
                host.Neutralize();
                state.Substate = 0;
                state.State = host.PlayerUnavailable != 0 ? 1 : 4;
                break;
            case 20:
                state.Field310 = 160;
                host.Neutralize();
                host.AttachPlayerLook(2, 128, 200);
                state.Substate++;
                break;
            case 21:
                if ((host.Actor.CompletionFlags & 2) == 0) return;
                host.Actor.CompletionFlags &= ~2u;
                state.Field1F8 = host.Random(30) + 30;
                state.Substate++;
                break;
            case 22:
                HoldFlank(state, ownership, host);
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan chase substate {state.Substate}.");
        }
    }

    public static void Attack(LizManState state, LizManAttackOwnership ownership, ILizManFightHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        _ = ownership;
        switch (state.Substate)
        {
            case 0:
                state.Field310 = 160;
                host.Neutralize();
                state.Field39E = 0;
                state.Substate++;
                FaceAttack(state, host);
                break;
            case 1:
                FaceAttack(state, host);
                break;
            case 2:
                if ((host.Actor.CompletionFlags & 2) == 0) return;
                host.Actor.CompletionFlags &= ~2u;
                host.Procedures.Mark(category: 256);
                host.Body.AngularVelocity = host.Body.AngularVelocity with { Y = 0 };
                host.Body.AngularAcceleration = host.Body.AngularAcceleration with { Y = 0 };
                host.PlayPositionalSound((host.Random(2) + Voice) | 0x8000);
                int swing = host.Random(2);
                if (swing == 0) Claw(state, host);
                else if (swing == 1)
                {
                    state.Field340 = 0;
                    host.RunAnimation(29);
                    state.Substate = 8;
                }
                break;
            case 3:
                PulseSwing(state, host);
                if (LizManAnimationFollowOn.PendingAnimation == 0xFFFF) return;
                state.Substate++;
                FinishSwing(state, host);
                break;
            case 4:
                FinishSwing(state, host);
                break;
            case 5:
                if (state.Field230 < host.ElapsedTicks)
                {
                    state.Field230 = 0;
                    state.Field39E = 0;
                    state.Substate = 1;
                }
                else state.Field230 = unchecked(state.Field230 - host.ElapsedTicks);
                break;
            case 6:
                if (state.Field1F8 <= host.ElapsedTicks)
                {
                    state.Field1F8 = 0;
                    state.Substate = 4;
                    return;
                }
                state.Field1F8 = unchecked(state.Field1F8 - host.ElapsedTicks);
                FixedVector3 point = host.PathPointPosition(state.Field1F0);
                FixedVector3 body = host.Body.Position;
                host.Body.Position = new(
                    unchecked(body.X + ((point.X - body.X) >> 1)), body.Y,
                    unchecked(body.Z + ((point.Z - body.Z) >> 1)));
                break;
            case 8:
                StrikeWithTail(state, host);
                break;
            case 9:
                Bite(state, host);
                break;
            case 10:
                if (LizManAnimationFollowOn.PendingAnimation == 0xFFFF) return;
                if (host.AnimationId != 5)
                {
                    state.Field340 = 0;
                    host.RunAnimation(5);
                }
                EnterProbe(state);
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan attack substate {state.Substate}.");
        }
    }

    public static void Shoot(LizManState state, LizManAttackOwnership ownership, ILizManFightHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(ownership);
        ArgumentNullException.ThrowIfNull(host);
        switch (state.Substate)
        {
            case 0:
                host.Neutralize();
                if (host.AnimationId == 8)
                {
                    state.Field340 = 0;
                    host.RunAnimation(9);
                    state.Substate = 6;
                    return;
                }
                if (host.AnimationId != 5)
                {
                    state.Field340 = 0;
                    host.RunAnimation(5);
                }
                state.Field374 = host.TotalTime;
                state.Field310 = 160;
                host.AttachPlayerLook(2, 130, 4);
                state.Substate++;
                break;
            case 1:
                if ((host.Actor.CompletionFlags & 2) == 0) return;
                host.Actor.CompletionFlags &= ~2u;
                state.Field230 = 10;
                state.Field38C = host.PlayerPosition.Y;
                state.Field1F8 = host.Random(3) + 1;
                state.Substate++;
                break;
            case 2:
                if (state.Field230 < host.ElapsedTicks)
                {
                    state.Field230 = 0;
                    state.Field340 = 0;
                    host.RunAnimation(10);
                    state.Substate++;
                }
                else state.Field230 = unchecked(state.Field230 - host.ElapsedTicks);
                break;
            case 3:
                if (host.AnimationFrame < 26) return;
                AimAngles aim = FixedAim.Calculate(host.Body.Position, host.PlayerPosition);
                FixedVector3 origin = host.SampleHook(0);
                host.SpawnSpit(origin, aim.Pitch, host.Body.Angles.Y, 96, 100);
                host.PlaySoundAt(32901, origin);
                state.Substate++;
                break;
            case 4:
                if (LizManAnimationFollowOn.PendingAnimation == 0xFFFF) return;
                state.Field1F8--;
                if (state.Field1F8 != 0 && LizManPerception.PlayerIsVisible(state, host))
                {
                    state.Field324 = 450 - host.Random(150);
                    int separation = ThugPerception.ApproximateHorizontalDistance(host.Body.Position, host.PlayerPosition);
                    if (ownership.GlobalLizMan is not null && !ReferenceEquals(ownership.GlobalLizMan, host.AttackIdentity))
                    {
                        EnterProbe(state);
                        return;
                    }
                    int gap = unchecked(host.PlayerPosition.Y - state.Field29C - 0x4000);
                    if (separation < 650 && Abs(gap) < ClaimHeight)
                    {
                        EnterProbe(state);
                        return;
                    }
                    state.Field340 = 0;
                    host.RunAnimation(10);
                    state.Substate--;
                    return;
                }
                state.Field324 = 450 - host.Random(150);
                int node = 0;
                if (host.Random(100) >= 4 * state.Field3AC || (node = host.ScanNearbyNodesForJumpTarget()) == 0)
                {
                    EnterProbe(state);
                    return;
                }
                state.Field1F0 = 0;
                FixedVector3 landing = host.TriggerPosition(node);
                state.Field1F4 = node;
                LizManGuard.CalculateJumpPositionArray(state, host, landing);
                state.Substate = 0;
                state.State = 23;
                break;
            case 6:
                if (LizManAnimationFollowOn.PendingAnimation != 0xFFFF) state.Substate = 0;
                break;
            default:
                throw new InvalidDataException($"Unknown LizMan shoot substate {state.Substate}.");
        }
    }

    /// <summary>CLizMan projectile (0x451B80 / 0x452120) reduced to its velocity, 1920/speed life and player hit.</summary>
    public sealed class Spit
    {
        private readonly FixedVector3 velocity;
        private int age;
        public FixedVector3 Position { get; private set; }
        public int Lifetime { get; }
        public bool Alive { get; private set; } = true;

        public Spit(FixedVector3 position, short pitch, short yaw, int speed)
        {
            Position = position;
            velocity = FixedAim.Velocity(speed, new(pitch, yaw));
            Lifetime = speed == 0 ? 0 : 1920 / speed;
        }

        /// <summary>True when the segment from the previous position reaches the player.</summary>
        public bool Advance(int elapsed, FixedVector3 player, bool playerPresent, int radius = 64)
        {
            if (!Alive) return false;
            FixedVector3 next = Position + velocity * elapsed;
            bool hit = playerPresent && Reaches(Position, next, player, radius);
            Position = next;
            age = unchecked(age + elapsed);
            if (hit || age >= Lifetime) Alive = false;
            return hit;
        }

        private static bool Reaches(FixedVector3 from, FixedVector3 to, FixedVector3 point, int radius)
        {
            long dx = (long)to.X - from.X, dy = (long)to.Y - from.Y, dz = (long)to.Z - from.Z;
            long length = dx * dx + dy * dy + dz * dz;
            long weight = 0;
            if (length > 0)
            {
                weight = ((long)point.X - from.X) * dx + ((long)point.Y - from.Y) * dy + ((long)point.Z - from.Z) * dz;
                if (weight < 0) weight = 0;
                else if (weight > length) weight = length;
            }
            var closest = length == 0 ? from : new FixedVector3(
                (int)(from.X + dx * weight / length), (int)(from.Y + dy * weight / length), (int)(from.Z + dz * weight / length));
            return unchecked((uint)FixedVectorMath.OriginalDistance(closest, point)) <= (uint)radius;
        }
    }

    /// <summary>CBaddy::RunAppropriateAnim (0x404B60) over the 0x294/0x298 words.</summary>
    public static void RunAppropriate(LizManState state, ILizManFightHost host)
    {
        uint movement = host.Body.MovementFlags;
        uint word = state.MovementAnimations;
        int first = (byte)word;
        int second = (byte)(word >> 8);
        if ((movement & 0x40000) != 0)
        {
            if (first != second && host.AnimationId != second && host.AnimationId != first)
            {
                host.RunAnimation(first);
                return;
            }
            if (first == second || host.AnimationId != first || host.AnimationFinished) host.CycleAnimation(second);
            return;
        }
        if ((movement & 0x10000) != 0) Turn((byte)(word >> 16));
        else if ((movement & 0x20000) != 0) Turn((byte)(word >> 24));
        else host.CycleAnimation((byte)state.IdleAnimations);
        return;

        void Turn(int clip)
        {
            if (host.AnimationId != clip || host.AnimationFinished) host.RunAnimation(clip);
        }
    }

    /// <summary>CLizMan::SetAnimMode (0x44AE80). The mode lives in byte 1 of the idle word.</summary>
    public static int SetAnimMode(LizManState state, ILizManFightHost host, int mode, bool play)
    {
        int current = (byte)(state.IdleAnimations >> 8);
        if (current == mode) return 0;
        int transition = -1;
        switch (mode)
        {
            case 0:
                if (current == 1) transition = 1;
                else if (current == 4) transition = 7;
                state.MovementAnimations = 0x02020201;
                state.IdleAnimations = 0;
                break;
            case 1:
            case 2:
            case 3:
                state.MovementAnimations = 0x08080807;
                state.IdleAnimations = 0x00000105;
                return 0;
            case 4:
                if (current is 1 or 5) transition = 0;
                state.MovementAnimations = 0x08080807;
                state.IdleAnimations = 0x00000400;
                break;
            case 5:
                if (current == 4) transition = 0;
                state.MovementAnimations = 0x00000807;
                state.IdleAnimations = 0x00000500;
                break;
            default:
                return 0;
        }
        if (transition == -1) return 0;
        if (play)
        {
            state.Field340 = 0;
            host.RunAnimation(transition);
        }
        return 1;
    }

    /// <summary>CLizMan::SetAttackFlags (0x44AFC0). The cmp-eax-eax branch at 0x44B095 is dead.</summary>
    public static bool Claim(LizManState state, LizManAttackOwnership ownership, ILizManFightHost host)
    {
        LizManAttackFlags.Clear(state, host.AttackIdentity, ownership);
        if (host.PlayerUnavailable != 0) return false;
        int mine = LizManPerception.DistanceToPlayer(state, host, 2);
        if (mine < ClaimHeight && ownership.GlobalLizMan is { } global)
        {
            if (!host.TryGetCombatant(global, out LizManCombatant other))
                throw new InvalidDataException("gGlobalLizMan is not a live type317 baddy.");
            int occupied = unchecked(host.PlayerPosition.Y - other.State.Field29C - 0x4000);
            if (Abs(occupied) < ClaimHeight)
            {
                int theirs = LizManPerception.DistanceToPlayer(other.State, other.Host, 2);
                if (mine < unchecked(theirs - 150))
                {
                    if (other.State.State is 3 or 4)
                        LizManPerception.DetermineFightState(other.State, ownership, other.Host);
                    if (ownership.GlobalLizMan is { } displaced &&
                        host.TryGetCombatant(displaced, out LizManCombatant released))
                    {
                        ownership.GlobalLizMan = null;
                        released.State.Field39C = 0;
                        released.State.Field39D = 0;
                    }
                }
            }
        }
        if (mine < ClaimHeight && ownership.GlobalLizMan is null)
        {
            int own = unchecked(host.PlayerPosition.Y - state.Field29C - 0x4000);
            if (Abs(own) < ClaimHeight)
            {
                ownership.GlobalLizMan = host.AttackIdentity;
                state.Field39C = 1;
                return true;
            }
        }
        return Flank(state, ownership, host);
    }

    private static void Pursue(LizManState state, LizManAttackOwnership ownership, ILizManFightHost host)
    {
        state.Field310 = 160;
        Claim(state, ownership, host);
        FixedVector3 target = host.PlayerPosition;
        if ((state.Field39C & 1) == 0 && (state.Field39C & 2) != 0)
        {
            int slot = state.Field39D;
            int lateral = (slot & 0xAA) != 0 ? 1228800 : 1638400;
            if ((slot & 0xEE) != 0) target = target with { X = unchecked(target.X + (slot > 8 ? -1 : 1) * lateral) };
            if ((slot & 0xBB) != 0)
                target = target with { Z = unchecked(target.Z + lateral * ((slot & 0x83) != 0 ? 1 : -1)) };
        }
        if (LizManPerception.DistanceToPlayer(state, host, 2) >= CloseReach ||
            Abs(unchecked(host.Body.Position.Y - host.PlayerPosition.Y)) >= HeightReach)
        {
            if (host.Random(100) < state.Field3AC && host.ScanNearbyNodesForJumpTarget() is int node and > 0)
            {
                state.Field1F0 = 0;
                host.PlayPositionalSound((host.Random(2) + Voice) | 0x8000);
                FixedVector3 landing = host.TriggerPosition(node);
                state.Field1F4 = node;
                LizManGuard.CalculateJumpPositionArray(state, host, landing);
                state.State = 23;
                state.Substate = 0;
                return;
            }
            int ground = host.GroundHeight(target, 0, CloseReach, 0);
            bool grounded = ground != -1;
            if (grounded && unchecked((uint)host.PlayerDistance) < 0x5DC)
            {
                target = target with { Y = unchecked(ground - (state.SurfaceClearance << 12)) };
                bool placed = host.PathCheck(host.Body.Position, target) == 0 &&
                    (host.AddPointToPath(target, 1500) ||
                        host.AddPointToPath(host.Body.Position, 1500) && host.AddPointToPath(target, 1500));
                if (placed)
                {
                    state.Substate++;
                    host.Body.Acceleration = host.Body.Acceleration with { Z = 0 };
                    host.Body.LocalVelocity = host.Body.LocalVelocity with { Z = 0 };
                    host.PlayPositionalSound((host.Random(2) + Voice) | 0x8000);
                    return;
                }
            }
            state.Field39F = unchecked((byte)(state.Field39F + 1));
            host.Neutralize();
            if (host.PlayerUnavailable != 0 || (state.Field39C & 1) == 0 || ownership.Shooter is not null ||
                LizManPerception.DistanceToPlayer(state, host, 0) <= 650)
                state.State = grounded && (state.Field1F0 != 0 || state.Field1F4 > 0) ? 2 : 1;
            else
            {
                host.PlayPositionalSound((host.Random(2) + Voice) | 0x8000);
                ownership.Shooter = host.AttackIdentity;
                state.State = 7;
            }
            state.Substate = 0;
            LizManAttackFlags.Clear(state, host.AttackIdentity, ownership);
            return;
        }
        if ((state.Field39C & 1) != 0)
        {
            state.Substate = 0;
            state.State = host.PlayerUnavailable != 0 ? 1 : 4;
        }
        else state.Substate = 20;
    }

    private static void AdvanceWaypoint(LizManState state, ILizManFightHost host)
    {
        FixedVector3 point = host.PathPointPosition(state.Field1F0);
        int distance = ThugPerception.ApproximateHorizontalDistance(host.Body.Position, point);
        if (unchecked((uint)distance) >= 50)
        {
            host.AttachMove(point, 96, 70, 193, 1);
            state.Substate++;
            state.Field2FC = host.Body.Position;
        }
        else state.Substate = 20;
    }

    private static void FollowPath(LizManState state, LizManAttackOwnership ownership, ILizManFightHost host)
    {
        int distance = LizManPerception.DistanceToPlayer(state, host, 0);
        if ((state.Field39C & 1) != 0 && distance < 120)
        {
            host.Procedures.Mark(ordinary: true);
            host.Body.Acceleration = default;
            state.State = 4;
            state.Substate = 0;
            return;
        }
        if ((host.Actor.CompletionFlags & 1) != 0)
        {
            host.Actor.CompletionFlags &= ~1u;
            int ground = host.GroundHeight(host.Body.Position, 0, state.SurfaceClearance + 64, 0);
            if (ground == -1)
            {
                state.State = 18;
                state.Substate = 0;
            }
            state.Substate++;
            return;
        }
        int previous = state.Field1F8;
        state.Field1F8 = unchecked(previous + 1);
        bool stalled = false;
        if (previous <= 6)
        {
            if (distance >= 384) return;
        }
        else stalled = true;
        Claim(state, ownership, host);
        if (distance < 800)
        {
            if (stalled) state.Field378++;
            if (state.Field378 >= 5)
            {
                state.Field378--;
                if (host.PlayerUnavailable == 0 && ownership.Shooter is null)
                {
                    if ((state.Field39C & 1) != 0)
                    {
                        ClaimShoot(state, ownership, host);
                        return;
                    }
                    state.Field1F8 = 0;
                    return;
                }
            }
        }
        if ((state.Field39C & 1) == 0)
        {
            state.Field1F8 = 0;
            return;
        }
        if (distance < CloseReach && Abs(unchecked(host.Body.Position.Y - host.PlayerPosition.Y)) < HeightReach)
        {
            state.Substate = 0;
            state.Field1F8 = 0;
            state.State = host.PlayerUnavailable != 0 ? 1 : 4;
            return;
        }
        FixedVector3 point = host.PathPointPosition(state.Field1F0);
        uint waypoint = unchecked((uint)ThugPerception.ApproximateHorizontalDistance(host.Body.Position, point));
        if (unchecked((uint)(LizManPerception.DistanceToPlayer(state, host, 2) + 50)) >= waypoint)
        {
            state.Field1F8 = 0;
            return;
        }
        if (host.PlayerUnavailable != 0 || ownership.Shooter is not null || (state.Field39C & 1) == 0 ||
            distance <= 650 || host.Random(5) != 0)
        {
            host.Procedures.Mark(ordinary: true);
            host.Body.Acceleration = default;
            state.Substate = 1;
            state.Field1F8 = 0;
            return;
        }
        ClaimShoot(state, ownership, host);
    }

    private static void HoldFlank(LizManState state, LizManAttackOwnership ownership, ILizManFightHost host)
    {
        if (LizManPerception.DistanceToPlayer(state, host, 3) < CloseReach)
        {
            EnterProbe(state);
            return;
        }
        if (state.Field1F8 > host.ElapsedTicks)
        {
            state.Field1F8 = unchecked(state.Field1F8 - host.ElapsedTicks);
            return;
        }
        state.Field1F8 = 0;
        int gap = unchecked(host.PlayerPosition.Y - state.Field29C - 0x4000);
        bool crowded = host.PlayerUnavailable != 0 || ownership.Shooter is not null ||
            ((state.Field39C & 1) == 0 && ownership.GlobalLizMan is not null) ||
            (LizManPerception.DistanceToPlayer(state, host, 2) <= 650 && Abs(gap) <= ClaimHeight);
        if (crowded) EnterProbe(state);
        else ClaimShoot(state, ownership, host);
    }

    private static void FaceAttack(LizManState state, ILizManFightHost host)
    {
        host.AttachPlayerLook(2, 128, 91);
        state.Substate++;
        if (host.PlayerHealth <= 0) EnterProbe(state);
    }

    private static void Claw(LizManState state, ILizManFightHost host)
    {
        int variant = host.Random(3);
        state.Field340 = 0;
        state.Field3A1 = variant != 0 ? (byte)1 : (byte)0;
        host.RunAnimation(17);
        host.AttachAttackMonitor(4, 320, 10, 0);
        state.Substate++;
    }

    private static void PulseSwing(LizManState state, ILizManFightHost host)
    {
        int animation = host.AnimationId;
        int frame = host.AnimationFrame;
        if (animation == 17 && frame is >= 4 and <= 9) state.Field3A3 = 1;
        else if (animation == 28 && frame is >= 4 and <= 10) state.Field3A2 = 1;
        if (animation == 17 && state.Field3A1 != 0 && frame >= 9)
        {
            state.Field340 = 0;
            host.RunAnimation(28);
            host.AttachAttackMonitor(4, 40, 10, 0);
        }
    }

    private static void FinishSwing(LizManState state, ILizManFightHost host)
    {
        if (LizManPerception.DistanceToPlayer(state, host, 0) >= CloseReach ||
            Abs(unchecked(host.Body.Position.Y - host.PlayerPosition.Y)) >= HeightReach)
        {
            EnterProbe(state);
            return;
        }
        state.Field39E = unchecked((byte)(state.Field39E + 1));
        if (state.Field39E < 3) state.Substate = 1;
        else
        {
            state.Substate = 5;
            state.Field230 = host.Random(30) + 20;
        }
    }

    private static void StrikeWithTail(LizManState state, ILizManFightHost host)
    {
        int pending = LizManAnimationFollowOn.PendingAnimation;
        if (pending == 30)
        {
            FixedVector3 direction = FixedAim.Velocity(128, new(host.Body.Angles.X, host.Body.Angles.Y)) >> 7;
            FixedVector3 contact = host.Body.Position + direction * 136;
            if (unchecked((uint)FixedVectorMath.OriginalDistance(contact, host.PlayerPosition)) <= 0x82 &&
                host.TryBeginTailGrab(contact, direction))
            {
                state.BehaviorFlags &= ~0x4000u;
                state.Field1F8 = 0;
                state.Substate++;
            }
            else
            {
                state.Field340 = 0;
                host.RunAnimation(32);
            }
        }
        else if (pending == 32) EnterProbe(state);
    }

    private static void Bite(LizManState state, ILizManFightHost host)
    {
        if (host.PlayerAnimationId == 153)
        {
            state.Field340 = 0;
            host.RunAnimation(13);
            state.Substate++;
            return;
        }
        if (host.PlayerHealth <= 0)
        {
            state.Substate = 10;
            return;
        }
        if (LizManAnimationFollowOn.PendingAnimation == 31) state.Field391 = 0;
        if (host.AnimationId == 31 && state.Field391 == 0 && host.AnimationFrame >= 15)
        {
            state.Field391 = 1;
            host.PlayPositionalSound(32894);
            host.HitPlayer(new ActorHit(6, 0, 17, 8, default));
        }
        if ((state.BehaviorFlags & 0x4000) != 0)
        {
            state.BehaviorFlags &= ~0x4000u;
            state.Field1F8++;
        }
        if (state.Field1F8 >= 3)
        {
            if (LizManAnimationFollowOn.PendingAnimation != 31) return;
            state.Field340 = 0;
            host.RunAnimation(32);
            host.MarkPlayerBite();
            state.Substate++;
            return;
        }
        if (host.PlayerActionState != 0x10000000)
        {
            state.Field340 = 0;
            host.RunAnimation(32);
            state.Substate++;
        }
    }

    private static bool Flank(LizManState state, LizManAttackOwnership ownership, ILizManFightHost host)
    {
        int bit = 1 << (state.Field39F & 7);
        int east = unchecked(host.Body.Position.X - host.PlayerPosition.X);
        int north = unchecked(host.Body.Position.Z - host.PlayerPosition.Z);
        if (east > 0)
        {
            if (north > 0) { if ((bit & 0x70) != 0) state.Field39F = 7; }
            else if ((bit & 0xC1) != 0) state.Field39F = 1;
        }
        else if (north > 0) { if ((bit & 0x1C) != 0) state.Field39F = 5; }
        else if ((bit & 7) != 0) state.Field39F = 3;
        int slot = state.Field39F;
        for (int tried = 0; tried < 8; tried++, slot++)
        {
            int index = slot & 7;
            if ((ownership.AttackFlag & (1 << index)) != 0) continue;
            state.Field39F = (byte)index;
            byte mask = (byte)(1 << index);
            state.Field39D = mask;
            ownership.AttackFlag = unchecked((byte)(ownership.AttackFlag | mask));
            state.Field39C = 2;
            SetAnimMode(state, host, 4, false);
            return true;
        }
        state.Field39C = 0;
        return false;
    }

    private static void ClaimShoot(LizManState state, LizManAttackOwnership ownership, ILizManFightHost host)
    {
        host.Neutralize();
        ownership.Shooter = host.AttackIdentity;
        state.State = 7;
        state.Substate = 0;
    }

    private static void EnterProbe(LizManState state)
    {
        state.State = 25;
        state.Substate = 0;
    }

    private static int Abs(int value)
    {
        int sign = value >> 31;
        return unchecked((value ^ sign) - sign);
    }
}
