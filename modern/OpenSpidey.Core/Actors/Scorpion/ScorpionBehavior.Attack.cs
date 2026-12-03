using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Player;

namespace OpenSpidey.Core.Actors.Scorpion;

public static partial class ScorpionBehavior
{
    private readonly record struct EnvironmentAttack(ushort Clip, int FrameStart, int FrameLength, int YawMin, int YawMax);

    // Clip, first active frame, window length, then the inclusive yaw pair. The selector tests only the first two rows.
    private static readonly EnvironmentAttack[] EnvironmentAttacks =
    [
        new(5, 17, 11, -1536, -512),
        new(6, 17, 11, 511, 1535),
        new(29, 17, 5, -512, 511)
    ];

    /// <summary>Environmental melee. Same-call fallthrough from the opening swing into the shout, and from the approach into its timer.</summary>
    public static void AttackEnvironmentalObject(ScorpionTargetState state, IScorpionBehaviorHost host, object target,
        int elapsedTicks, Func<int, int> random)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        ArgumentNullException.ThrowIfNull(target);
        ArgumentNullException.ThrowIfNull(random);
        ScorpionBrainState brain = state.Brain;
        ScorpionDamageState damage = brain.Damage;
        ScorpionState body = damage.Body;
        switch (body.Substate)
        {
            case 0:
                BeginEnvironmentalAttack(state, host, target, random);
                if (body.Substate == 1) goto case 1;
                break;
            case 1:
                if ((brain.SignalFlags & 2) != 0)
                {
                    brain.SignalFlags &= ~2u;
                    body.Substate = 4;
                    break;
                }
                host.PlayPositionSound(unchecked((uint)((random(3) + 157) | 0x8000)), damage.Actor.Body.Position, 0);
                if (brain.EnvironmentAttackIndex != 2) brain.SignalFlags |= 1;
                body.Substate++;
                break;
            case 2:
                ResolveEnvironmentalSwing(state, host, target);
                break;
            case 3:
                if (body.Animation.Finished != 0)
                {
                    body.State = 2;
                    body.Substate = 0;
                    host.DetermineTarget();
                }
                break;
            case 4:
                host.RunAppropriateAnimation();
                if ((damage.Actor.CompletionFlags & 2) != 0)
                {
                    damage.Actor.CompletionFlags &= ~2u;
                    ushort clip = brain.EnvironmentAttackIndex == 2 ? (ushort)27 : EnvironmentAttacks[brain.EnvironmentAttackIndex].Clip;
                    host.RunAnimation(clip, 0, -1);
                    brain.SignalFlags |= 1;
                    host.PlayPositionSound(unchecked((uint)((random(3) + 157) | 0x8000)), damage.Actor.Body.Position, 0);
                    body.Substate = 2;
                }
                break;
            case 5:
                if (body.Animation.Finished != 0)
                {
                    body.State = 18;
                    body.Substate = 0;
                }
                break;
            case 6:
                host.RunAppropriateAnimation();
                int movement = unchecked((int)body.MovementAnimations);
                if (body.Animation.ClipId != ((movement >> 16) & 0xFF) && body.Animation.ClipId != ((movement >> 24) & 0xFF))
                {
                    host.RunAnimation(27, 0, -1);
                    body.Substate++;
                }
                goto case 7;
            case 7:
                if (body.Animation.ClipId == 27 && body.Animation.Finished != 0) host.CycleAnimation(28, 1);
                int timer = unchecked(damage.SlideUpdates - elapsedTicks);
                damage.SlideUpdates = timer;
                if (timer <= 0)
                {
                    host.RunAnimation(28, body.Animation.Frame, -1);
                    body.Substate++;
                }
                break;
            case 8:
                if (body.Animation.Finished != 0)
                {
                    host.RunAnimation(EnvironmentAttacks[brain.EnvironmentAttackIndex].Clip, 0, -1);
                    brain.SignalFlags |= 1;
                    body.Substate = 1;
                }
                break;
            case 10:
                host.TryAttachTargetLookAt(host.PlayerIdentity, 2, 80, 200);
                body.Substate++;
                break;
            case 11:
                damage.ReactionFlags |= 1;
                host.RunAppropriateAnimation();
                if ((damage.Actor.CompletionFlags & 2) != 0)
                {
                    damage.Actor.CompletionFlags &= ~2u;
                    if (DistanceToPlayer(damage, host, 0) >= 250)
                    {
                        host.RunAnimation(9, 0, -1);
                        host.TryAttachMonitorAttack(6, 224, 9, 32);
                    }
                    else
                    {
                        host.RunAnimation(8, 0, -1);
                        host.TryAttachMonitorAttack(6, 1796, 9, 32);
                    }
                    body.Substate++;
                }
                break;
            case 12:
                damage.ReactionFlags |= 1;
                if ((damage.Actor.CompletionFlags & 0x20) != 0)
                {
                    damage.Actor.CompletionFlags &= ~0x20u;
                    ApplyEnvironmentalStrike(state, host, host.PlayerIdentity, null);
                    body.Substate = 15;
                }
                else if (body.Animation.Finished != 0)
                {
                    body.State = 2;
                    body.Substate = 0;
                }
                break;
            case 15:
                if (body.Animation.Finished != 0)
                {
                    FixedVector3 player = host.PlayerPosition;
                    brain.ObstaclePosition = player;
                    brain.ObstacleWaypoint = player - damage.Actor.Body.Position;
                    body.State = 20;
                    body.Substate = 0;
                }
                break;
            default:
                host.SourceDiagnostic("Unknown substate!");
                break;
        }
    }

    private static void BeginEnvironmentalAttack(ScorpionTargetState state, IScorpionBehaviorHost host, object target, Func<int, int> random)
    {
        ScorpionBrainState brain = state.Brain;
        ScorpionDamageState damage = brain.Damage;
        ScorpionState body = damage.Body;
        damage.Field310 = 100;
        damage.Actor.Neutralize(damage.Procedures);
        if (damage.TargetKind == 0) host.SourceDiagnostic("No target mode!");
        if (damage.TargetKind == 3 && (brain.SignalFlags & 0x20) != 0)
        {
            if (CachedOrFoundJonah(damage, host) is { } jonah)
            {
                host.MakeHandle(jonah);
                host.OrBodySignalFlags(jonah, 0x10);
            }
            if (random(2) != 0 && damage.FireQuipSuppressionUpdates == 0)
            {
                int slot = random(3) + 13;
                if (slot == brain.LastEnvironmentQuip && ++slot >= 16) slot = 13;
                brain.LastEnvironmentQuip = slot;
                if (host.PlayPositionSpeech(13, slot, damage.Actor.Body.Position, 0)) host.AttachSpeech(13, slot);
            }
        }
        if (damage.TargetKind == 2 && DistanceToPlayer(damage, host, 1) < 350)
        {
            body.Substate = 10;
            return;
        }
        FixedVector3 self = damage.Actor.Body.Position;
        FixedVector3 other = host.BodyPosition(target);
        if (SourceAbs(unchecked(self.X - other.X)) < 0xBE000 && SourceAbs(unchecked(self.Z - other.Z)) < 0xBE000)
        {
            brain.ObstaclePosition = other;
            brain.ObstacleWaypoint = self;
            body.State = 20;
            body.Substate = 0;
            return;
        }
        int yaw = FixedAim.Calculate(self, other).Yaw - damage.Actor.Body.Angles.Y;
        if ((brain.SignalFlags & 2) != 0) yaw += 1023;
        yaw = WrapAngle(yaw);
        int index = 2;
        for (int row = 0; row < 2; row++)
            if (yaw >= EnvironmentAttacks[row].YawMin && yaw <= EnvironmentAttacks[row].YawMax) index = row;
        brain.EnvironmentAttackIndex = index;
        EnvironmentAttack attack = EnvironmentAttacks[index];
        host.RunAnimation(attack.Clip, 0, -1);
        if ((brain.SignalFlags & 2) != 0) yaw -= 1023;
        int look = WrapAngle(unchecked(yaw - ((attack.YawMin + attack.YawMax) >> 1)));
        FillStrikeSlots(state, host);
        host.TryAttachYawLookAt(look + damage.Actor.Body.Angles.Y, 2, 80, 200);
        if (index == 2 && (brain.SignalFlags & 2) == 0 && host.BodyType(target) is 316 or 401)
        {
            body.Substate = 6;
            damage.SlideUpdates = 90;
            return;
        }
        if (index == 2) host.RunAnimation(27, 0, -1);
        body.Substate++;
    }

    private static void ResolveEnvironmentalSwing(ScorpionTargetState state, IScorpionBehaviorHost host, object target)
    {
        ScorpionBrainState brain = state.Brain;
        ScorpionDamageState damage = brain.Damage;
        ScorpionState body = damage.Body;
        if (brain.EnvironmentAttackIndex != 2)
        {
            damage.ReactionFlags |= 4;
            EnvironmentAttack attack = EnvironmentAttacks[brain.EnvironmentAttackIndex];
            int frame = body.Animation.Frame;
            if (frame >= attack.FrameStart && frame <= attack.FrameStart + attack.FrameLength)
            {
                int result = StrikeSides(state, host);
                if (result == 2)
                {
                    body.Substate = 5;
                    return;
                }
                if (result == 0) brain.SignalFlags |= 1;
                else body.Substate++;
            }
            FinishEnvironmentalSwing(state, host, target);
            return;
        }
        if (body.Animation.ClipId == 27)
        {
            if (body.Animation.Finished == 0) return;
            host.RunAnimation(EnvironmentAttacks[2].Clip, 0, -1);
            brain.SignalFlags |= 1;
            FinishEnvironmentalSwing(state, host, target);
            return;
        }
        damage.ReactionFlags |= 4;
        if (body.Animation.Frame < 5)
        {
            FinishEnvironmentalSwing(state, host, target);
            return;
        }
        int frontal = StrikeFront(state, host);
        if ((frontal & 3) != 0)
        {
            if ((frontal & 1) != 0) body.Substate = 15;
            else if ((frontal & 2) != 0) body.Substate = 5;
            return;
        }
        if (damage.TargetKind == 3 && (frontal & 4) == 0) brain.SignalFlags |= 2;
        body.Substate++;
    }

    private static void FinishEnvironmentalSwing(ScorpionTargetState state, IScorpionBehaviorHost host, object target)
    {
        ScorpionState body = state.Brain.Damage.Body;
        if (body.Animation.Finished == 0) return;
        ScorpionEnvironmentStrike[] slots = state.Brain.EnvironmentStrikes;
        for (int index = 0; index < slots.Length; index++)
        {
            if (slots[index].Status == 666) break;
            PlayerKickHandle handle = slots[index].Target;
            object? recovered = host.RecoverHandle(ref handle);
            slots[index].Target = handle;
            if (recovered is null || !ReferenceEquals(recovered, target)) continue;
            if (slots[index].Status == 0) state.Brain.SignalFlags |= 2;
            break;
        }
        body.State = 2;
        body.Substate = 0;
    }

    private static void FillStrikeSlots(ScorpionTargetState state, IScorpionBehaviorHost host)
    {
        ScorpionBrainState brain = state.Brain;
        ScorpionDamageState damage = brain.Damage;
        ScorpionEnvironmentStrike[] slots = brain.EnvironmentStrikes;
        slots[0].Status = 0;
        slots[0].Target = host.MakeHandle(host.PlayerIdentity);
        int count = 1;
        if (damage.TargetKind != 3 && CachedOrFoundJonah(damage, host) is { } jonah)
        {
            slots[1].Status = 0;
            slots[1].Target = host.MakeHandle(jonah);
            count = 2;
        }
        object? environment = host.FirstEnvironment;
        if (environment is null)
        {
            if (count < 5) slots[count].Status = 666;
            return;
        }
        FixedVector3 self = damage.Actor.Body.Position;
        while (count < 5)
        {
            if (host.BodyType(environment) == 401)
            {
                FixedVector3 item = host.BodyPosition(environment);
                if (unchecked((uint)ThugPerception.ApproximateHorizontalDistance(self, item)) < 0x226 &&
                    (host.LineOfSight(self, item, 0, 1) ||
                     host.LineOfSight(self with { Y = unchecked(self.Y - 614400) }, item with { Y = unchecked(item.Y - 614400) }, 0, 1)))
                {
                    slots[count].Status = 0;
                    slots[count].Target = host.MakeHandle(environment);
                    count++;
                }
            }
            environment = host.NextEnvironment(environment);
            if (environment is null)
            {
                if (count < 5) slots[count].Status = 666;
                return;
            }
        }
    }

    private static int StrikeSides(ScorpionTargetState state, IScorpionBehaviorHost host)
    {
        ScorpionBrainState brain = state.Brain;
        ScorpionDamageState damage = brain.Damage;
        CachedOrFoundJonah(damage, host);
        int jonahStruck = 0;
        int noLiveBody = 1;
        ReadOnlySpan<FixedVector3> trail = host.TailTrail.Span;
        FixedVector3 self = damage.Actor.Body.Position;
        for (int sample = 0; sample < 6; sample++)
        {
            FixedVector3 from = trail[sample];
            FixedVector3 to = damage.Body.TailNodes[2 + (4 * sample)];
            for (int slot = 0; slot < brain.EnvironmentStrikes.Length; slot++)
            {
                ScorpionEnvironmentStrike strike = brain.EnvironmentStrikes[slot];
                if (strike.Status == 666) break;
                if (strike.Status != 0) continue;
                PlayerKickHandle handle = strike.Target;
                object? recovered = host.RecoverHandle(ref handle);
                strike.Target = handle;
                if (recovered is null) continue;
                noLiveBody = 0;
                if ((host.BodyItemFlags(recovered) & 2) != 0)
                {
                    if (host.LineOfSight(self, host.BodyPosition(recovered), 0, 1) &&
                        host.CollideTail(recovered, from, to, 0x2000, out ScorpionTailContact contact))
                    {
                        ApplyEnvironmentalStrike(state, host, recovered, contact);
                        if (host.BodyType(recovered) == 316) jonahStruck = 1;
                        strike.Status = 1;
                    }
                }
                else if (host.BodyType(recovered) == 401)
                {
                    object? hit = host.LineStrikeItem(recovered, from, to);
                    if (hit is null) continue;
                    if (!ReferenceEquals(hit, recovered)) host.SourceDiagnostic("Just how in the name of Jeezus did zis happen?");
                    DestroyEnvironmentObject(state, host, recovered, slot);
                }
                else host.SourceDiagnostic("Unknown object type in MonitorTail( ).");
            }
        }
        return jonahStruck != 0 ? 2 : noLiveBody;
    }

    private static int StrikeFront(ScorpionTargetState state, IScorpionBehaviorHost host)
    {
        ScorpionBrainState brain = state.Brain;
        ScorpionDamageState damage = brain.Damage;
        int result = 0;
        FixedVector3 self = damage.Actor.Body.Position;
        FixedVector3 tip = damage.Body.TailNodes[22];
        for (int slot = 0; slot < brain.EnvironmentStrikes.Length; slot++)
        {
            ScorpionEnvironmentStrike strike = brain.EnvironmentStrikes[slot];
            if (strike.Status == 666) break;
            PlayerKickHandle handle = strike.Target;
            object? recovered = host.RecoverHandle(ref handle);
            strike.Target = handle;
            if (recovered is null) continue;
            FixedVector3 point = host.BodyPosition(recovered);
            bool environment = host.BodyType(recovered) == 401;
            if (environment) point = point with { Y = unchecked(self.Y + ((damage.Body.SurfaceClearance - 50) << 12)) };
            if (ApproximateDistance(tip, point) >= 0x15E || !host.LineOfSight(self, point, 0, 1)) continue;
            if (!environment) brain.SignalFlags |= 0x800;
            if ((host.BodyItemFlags(recovered) & 2) != 0)
            {
                ApplyEnvironmentalStrike(state, host, recovered, null);
                if (ReferenceEquals(recovered, host.PlayerIdentity)) result |= 1;
                else
                {
                    if (host.BodyType(recovered) == 316)
                    {
                        if (host.BodyHealth(recovered) <= 0)
                        {
                            host.PlayPositionSpeech(8, 4, self, 0);
                            brain.SignalFlags |= 0x1000;
                        }
                        result |= 2;
                    }
                }
                strike.Status = 1;
            }
            else if (environment)
            {
                result |= 4;
                DestroyEnvironmentObject(state, host, recovered, slot);
            }
        }
        return result;
    }

    private static void ApplyEnvironmentalStrike(ScorpionTargetState state, IScorpionBehaviorHost host, object target, ScorpionTailContact? contact)
    {
        ScorpionDamageState damage = state.Brain.Damage;
        if (ReferenceEquals(target, host.PlayerIdentity))
        {
            if (contact is { } hit)
            {
                FixedVector3 player = host.PlayerPosition;
                host.KnockPlayer(new(player.X + hit.X, player.Y + hit.Y, player.Z + hit.Z));
            }
            damage.PlayerTargetUpdates = 0;
            if (CachedOrFoundJonah(damage, host) is { } jonah)
            {
                state.CurrentTarget = host.MakeHandle(jonah);
                damage.TargetKind = 1;
            }
        }
        FixedVector3 origin = damage.Actor.Body.Position;
        FixedVector3 destination = host.BodyPosition(target);
        host.PlayPositionSound(16, destination, 0);
        host.HitBody(target, new(contact is null ? (byte)14 : (byte)15, contact?.Part ?? 0, 15,
            unchecked((ushort)damage.Body.PushValue), destination - origin));
    }

    private static void DestroyEnvironmentObject(ScorpionTargetState state, IScorpionBehaviorHost host, object target, int slot)
    {
        if (ReferenceEquals(target, host.PlayerHeldItemIdentity)) return;
        ScorpionBrainState brain = state.Brain;
        ScorpionDamageState damage = brain.Damage;
        host.DestroyEnvironment(target);
        brain.EnvironmentStrikes[slot].Status = 1;
        brain.EnvironmentalTargetSuppressionUpdates = 0;
        PlayerKickHandle current = state.CurrentTarget;
        if (ReferenceEquals(host.RecoverHandle(ref current), target)) damage.TargetKind = 0;
        state.CurrentTarget = current;
        if (CachedOrFoundJonah(damage, host) is { } jonah && ReferenceEquals(host.JonahHidingPlace(jonah).Target, target))
        {
            host.CallJonahRelocate(jonah);
            if (CachedOrFoundJonah(damage, host) is { } resolved)
            {
                state.CurrentTarget = host.MakeHandle(resolved);
                damage.TargetKind = 1;
            }
        }
    }

    private static object? CachedOrFoundJonah(ScorpionDamageState damage, IScorpionBehaviorHost host)
    {
        if (damage.CachedJonah is { } cached) return cached;
        object? found = host.FindJonah();
        if (found is not null) damage.CachedJonah = found;
        return found;
    }

    private static int DistanceToPlayer(ScorpionDamageState damage, IScorpionBehaviorHost host, int tolerance)
    {
        if (damage.DistanceSampleClock != 0 && unchecked(host.AttackClock - damage.DistanceSampleClock) <= tolerance)
            return damage.CachedPlayerDistance;
        damage.DistanceSampleClock = host.AttackClock;
        damage.CachedPlayerDistance = ThugPerception.ApproximateHorizontalDistance(damage.Actor.Body.Position, host.PlayerPosition);
        return damage.CachedPlayerDistance;
    }

    private static int WrapAngle(int delta)
    {
        if (delta >= -2056)
        {
            if (delta > 2056) delta -= 4096;
        }
        else delta += 4096;
        return delta;
    }

    private static int ApproximateDistance(FixedVector3 first, FixedVector3 second)
    {
        int largest = SourceAbs(unchecked(first.X - second.X));
        int middle = SourceAbs(unchecked(first.Y - second.Y));
        int smallest = SourceAbs(unchecked(first.Z - second.Z));
        if (largest < middle) (largest, middle) = (middle, largest);
        if (middle < smallest) (middle, smallest) = (smallest, middle);
        if (largest < middle) (largest, middle) = (middle, largest);
        return unchecked(largest + (middle >> 1) + (smallest >> 2)) >> 12;
    }
}
