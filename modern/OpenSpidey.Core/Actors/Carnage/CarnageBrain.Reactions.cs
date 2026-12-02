using OpenSpidey.Core.Actors.Cinematics;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Carnage;

public sealed partial class CarnageBrain
{
    /// <summary>CCarnage::Hit (0x41BD50); the slide fields it writes back into SHitInfo are returned through <paramref name="hit"/>.</summary>
    public int Hit(ref ActorHit hit)
    {
        if (state.Health <= 0) return 0;
        int animation = host.AnimationId, frame = (short)host.AnimationFrame;
        if (animation == 20) return 0;
        if (animation == 12 && frame >= 10) return 0;
        if (animation == 13 && ((frame >= 8 && frame <= 18) || frame >= 28 || frame <= 2)) return 0;
        if (animation == 34 && frame >= 12 && frame <= 22) return 0;
        if (animation == 35 && frame >= 5 && frame <= 12) return 0;

        state.Field340 = 30;
        StopMoving();
        state.Field218 &= 0xFFFFFF80;
        state.LastHitKind = (hit.Flags & 2) != 0 ? hit.AttackKind : 0;
        state.Health = unchecked((short)(state.Health - ((hit.Damage * DifficultyValue(4096, 1024, 256, 256)) >> 12)));
        if (state.Health <= 0)
        {
            SetState(Dying);
            return 1;
        }
        if ((hit.Flags & 8) != 0)
        {
            ActorBodyMotion body = host.Actor.Body;
            if (state.AiState == Grabbed && hit.AttackKind == 2) state.Field218 |= 0x40;
            else
            {
                int turn = FixedAim.Calculate(body.Position, body.Position + (hit.Direction << 12)).Yaw - body.Angles.Y;
                if (turn < -2048) turn += 4096;
                else if (turn > 2048) turn -= 4096;
                if (turn < -256) state.Field218 |= 8;
                else if (turn > 256) state.Field218 |= 0x10;
            }
            if ((hit.Flags & 2) != 0 && hit.AttackKind is 2 or 6)
            {
                state.Field328 = 60;
                hit = hit with
                {
                    Flags = (byte)(hit.Flags | 0x10), SlideDistance = 600, SlideFrames = 16,
                    Direction = FixedVectorMath.Normalize(hit.Direction)
                };
            }
            if ((hit.Flags & 0x10) != 0)
            {
                state.Field334 = hit.Direction * hit.SlideDistance / hit.SlideFrames;
                state.Field330 = hit.SlideFrames;
                if (hit.SlideDistance > 128 && (state.Field218 & 0x40) == 0)
                {
                    state.Field218 |= 0x20;
                    short yaw = FixedAim.Calculate(body.Position, body.Position + hit.Direction * 512).Yaw;
                    body.Angles = body.Angles with { Y = (short)((yaw - 2048) & 0xFFF) };
                }
                CheckSlideParams();
            }
        }
        SetState(Hurt);
        return 1;
    }

    /// <summary>CCarnage::Grab (0x41C3B0).</summary>
    public bool Grab()
    {
        if (state.Health <= 0 || state.AiState == Dying) return false;
        SetState(Grabbed);
        host.Actor.BehaviorFlags |= 0x40;
        return true;
    }

    /// <summary>CCarnage_TugImpulse (0x41F5A0): only a web-trapped Carnage is yanked, along the eight-point path when one is given.</summary>
    public bool TugImpulse(ref FixedVector3 direction, FixedVector3[]? path)
    {
        if (state.AiState != TugTrapped) return false;
        ActorBodyMotion body = host.Actor.Body;
        host.Actor.BehaviorFlags &= ~8u;
        if (path is null)
        {
            direction = FixedVectorMath.Normalize((direction with { Y = 0 }) >> 12);
            state.Field334 = direction * 1000 / 24;
            state.Field330 = 24;
            FixedVector3 destination = body.Position + direction * 1000;
            int distance = XZDistance(destination, ArenaCentre);
            if (distance < state.Field350 && distance > 256)
            {
                FixedVector3 inside = FixedVectorMath.Normalize(new(destination.X >> 12, 0, destination.Z >> 12)) * (host.Random(96) + 128);
                state.Field334 = ((inside with { Y = destination.Y }) - body.Position) / 24;
            }
            body.Angles = Aim(body.Position, destination);
            CheckSlideParams();
        }
        else
        {
            if (path.Length != 8) throw new ArgumentException("CCarnage yank paths hold eight source points.", nameof(path));
            state.Field344 = path;
            state.Field330 = 666;
            state.Field334 = default;
            // The original aims at the end-point offset itself, not at position + offset.
            var offset = new FixedVector3(unchecked(path[7].X - body.Position.X), body.Position.Y, unchecked(path[7].Z - body.Position.Z));
            body.Angles = Aim(body.Position, offset);
        }
        SetState(Yanked);
        return true;
    }

    /// <summary>Utils_CalcAim into CItem::mAngles: pitch, yaw and a zero roll.</summary>
    private static ActorAngles Aim(FixedVector3 from, FixedVector3 to)
    {
        AimAngles aim = FixedAim.Calculate(from, to);
        return new(aim.Pitch, aim.Yaw, 0);
    }

    /// <summary>CCarnage::CheckSlideParams (0x41C0C0): shorten the slide to stop 256 units before the first item hit.</summary>
    public void CheckSlideParams()
    {
        FixedVector3 position = host.Actor.Body.Position;
        if (host.LineToItem(position, position + state.Field334 * state.Field330) is not { } line) return;
        if (line.Distance - 256 > 0) state.Field330 = unchecked(state.Field330 * (line.Distance - 256)) / line.Length;
        else
        {
            state.Field330 = 0;
            state.Field334 = default;
        }
    }

    /// <summary>CCarnage::TakeHit (0x41C1E0).</summary>
    public void TakeHit()
    {
        if (state.AiSubstate == 0)
        {
            host.BurstWeb(false);
            host.ClearWebHandle(false);
            uint flags = state.Field218;
            host.RunAnimation((flags & 0x40) != 0 ? 32 : (flags & 0x20) != 0 ? 28 : (flags & 8) != 0 ? 27 : (flags & 0x10) != 0 ? 26 : 25);
            state.AiSubstate++;
        }
        else if (state.AiSubstate != 1) return;
        ApplySlide(true);
        if (!host.AnimationFinished || state.Field330 != 0) return;
        if (state.Field35C == 4)
        {
            if (XZDistance(host.Actor.Body.Position, ArenaCentre) < state.Field350)
            {
                SetState(Burning);
                return;
            }
            PlayRandomXA(CarnageXaTables.Taunt, CarnageXaTables.TauntWhatIf, 4, 60);
        }
        SetState(Selecting);
    }

    /// <summary>The 0x330/0x334 slide step shared by TakeHit and GetYankedBySpidey.</summary>
    private void ApplySlide(bool finishSlideAnimation)
    {
        ActorBodyMotion body = host.Actor.Body;
        if (state.Field330 < host.ElapsedTicks)
        {
            body.Position += state.Field334 * state.Field330;
            state.Field330 = 0;
            if (finishSlideAnimation && host.AnimationId == 32) host.AnimationFinished = true;
        }
        else
        {
            body.Position += state.Field334 * host.ElapsedTicks;
            state.Field330 = unchecked(state.Field330 - host.ElapsedTicks);
        }
    }

    /// <summary>CCarnage_GettingGrabbed (0x41CFD0).</summary>
    public void GettingGrabbed()
    {
        ActorBodyMotion body = host.Actor.Body;
        switch (state.AiSubstate)
        {
            case 0:
                StopMoving();
                state.Field218 &= 0xFFFFFFF8;
                host.RunAnimation(29);
                PlayRandomXA(CarnageXaTables.GettingGrabbed, CarnageXaTables.GettingGrabbedWhatIf, 6, 60);
                state.AiSubstate++;
                break;
            case 1:
                if (host.AnimationFinished && host.PlayerActionState != 0x8000000) host.RunAnimation(30);
                body.Angles = body.Angles with { Y = host.PlayerYaw };
                state.AiSubstate++;
                break;
            case 2:
                FixedVector3 position = body.Position;
                short yaw = body.Angles.Y;
                bool held = host.PlayerGrabUpdate(ref position, ref yaw);
                body.Position = position;
                body.Angles = body.Angles with { Y = yaw };
                if (!held || (host.Actor.BehaviorFlags & 0x40) == 0)
                {
                    host.Actor.BehaviorFlags &= ~0x40u;
                    host.RunAnimation(34);
                    state.Field324 = 0;
                    host.AttachAttackMonitor(13, 0x38000, 6, 0x10);
                    PlayRandomXA(CarnageXaTables.GrabbedRelease, CarnageXaTables.GrabbedReleaseWhatIf, 4, 60);
                    state.AiSubstate++;
                    return;
                }
                uint action = host.PlayerActionState;
                if ((action & 0x4000000) != 0)
                {
                    if (host.AnimationId != 31) host.RunAnimation(31);
                }
                else if (host.AnimationFinished && action != 0x8000000) host.RunAnimation(30);
                break;
            case 3:
                if ((host.Actor.CompletionFlags & 0x10) != 0)
                {
                    host.Actor.CompletionFlags &= ~0x10u;
                    HitPlayerTowards(30);
                }
                int frame = (short)host.AnimationFrame;
                if (frame >= 12)
                {
                    if ((state.Field324 & 1) == 0)
                    {
                        state.Field324 |= 1;
                        PlaySwingSound();
                    }
                }
                else
                {
                    FixedVector3 player = host.PlayerPosition;
                    var away = new FixedVector3(unchecked(body.Position.X - player.X), 0, unchecked(body.Position.Z - player.Z));
                    FixedVector3 whole = away >> 12;
                    if (FixedVectorMath.OriginalSquareRoot(unchecked(whole.X * whole.X + whole.Y * whole.Y + whole.Z * whole.Z)) < 128)
                        body.Position += FixedVectorMath.Normalize(whole) * 12;
                }
                if (frame > 10 && (state.HiddenParts & 0x40000) != 0)
                    state.HiddenParts = (state.HiddenParts & 0xFFF9FFFF) | 0x20000;
                if (!host.AnimationFinished) return;
                state.HiddenParts = (state.HiddenParts & 0xFFF9FFFF) | 0x40000;
                host.RunAnimation(0);
                SetState(Selecting);
                body.Angles = body.Angles with { Y = (short)((body.Angles.Y - 2048) & 0xFFF) };
                break;
        }
    }

    /// <summary>CCarnage::GetTrapped (0x41FCB0): waits until the trap web stops growing (register 3 holds its segment count).</summary>
    public void GetTrapped()
    {
        switch (state.AiSubstate)
        {
            case 0:
                state.Field328 = 16;
                host.AttachStateSwitchMessage(state, 14);
                host.RunAnimation(9);
                state.AiSubstate++;
                break;
            case 1:
                state.Field328 = 16;
                if (!host.AnimationFinished) return;
                host.RunAnimation(10);
                state.Registers[3] = 0;
                state.Field1F8 = 2;
                state.AiSubstate++;
                break;
            case 2:
                state.Field328 = 16;
                int animation = host.AnimationId;
                if ((animation != 10 && animation != 9) || host.AnimationFinished) host.RunAnimation(10);
                state.Field1F8 = unchecked(state.Field1F8 - 1);
                if (state.Field1F8 > 0) return;
                if (host.TrapWebSegmentCount() is not { } segments || segments == state.Registers[3]) state.AiSubstate++;
                else
                {
                    state.Registers[3] = unchecked((short)segments);
                    state.Field1F8 = 2;
                }
                break;
            case 3:
                state.Field328 = 16;
                if (host.AnimationId == 11)
                {
                    if (host.AnimationFinished) SetState(Selecting);
                    return;
                }
                host.RunAnimation(11);
                host.BurstWeb(false);
                break;
        }
    }

    /// <summary>CCarnage::TugWebTrapped (0x41FB30): register 0 counts struggle ticks.</summary>
    public void TugWebTrapped()
    {
        if (state.AiSubstate == 0)
        {
            state.Field328 = 16;
            host.RunAnimation(9);
            state.Field218 &= 0xFFFFFFF8;
            StopMoving();
            state.Registers[0] = 0;
            state.AiSubstate++;
        }
        else if (state.AiSubstate == 2)
        {
            state.Field328 = 16;
            if (host.AnimationFinished) SetState(Selecting);
            return;
        }
        else if (state.AiSubstate != 1) return;
        state.Field328 = 16;
        if (host.AnimationFinished) host.RunAnimation(10);
        int ticks = state.Registers[0] + host.ElapsedTicks;
        if (ticks > 60)
        {
            host.RunAnimation(11);
            ReleaseTugWeb();
            state.AiSubstate++;
            return;
        }
        state.Registers[0] = unchecked((short)ticks);
        if ((state.Field218 & 0x80) == 0) return;
        state.Field218 &= 0xFFFFFF7F;
        ReleaseTugWeb();
        SetState(Selecting);
    }

    private void ReleaseTugWeb()
    {
        if (!host.WebHandleSet(true)) return;
        host.BurstWeb(true);
        host.ClearWebHandle(true);
    }

    /// <summary>CCarnage::GetYankedBySpidey (0x41F800): follow the yank path or slide, smacking the player on the way.</summary>
    public void GetYankedBySpidey()
    {
        if (state.AiSubstate == 0)
        {
            state.Field328 = 16;
            host.RunAnimation(33);
            state.Registers[0] = 0;
            state.AiSubstate++;
        }
        else if (state.AiSubstate != 1) return;
        state.Field328 = 16;
        if (host.AnimationFinished) host.RunAnimation(33);
        ActorBodyMotion body = host.Actor.Body;
        FixedVector3 previous = body.Position;
        if (state.Field344 is { } path)
        {
            uint step = unchecked((uint)(state.Registers[0] + host.ElapsedTicks / 2));
            if (step < 7)
            {
                state.Registers[0] = unchecked((short)step);
                body.Position = path[step];
            }
            else
            {
                state.Field330 = 0;
                int ground = host.GroundHeight(path[7]);
                body.Position = new(path[7].X, unchecked(ground - (state.Field21E << 12)), path[7].Z);
            }
        }
        else ApplySlide(false);

        bool smacked = false;
        if (host.SweepHitsPlayer(previous, body.Position))
        {
            FixedVector3 delta = (body.Position - previous) >> 12;
            host.HitPlayer(new ActorHit(14, 0, 11, 30, FixedVectorMath.Normalize(delta with { Y = 0 })));
            state.Field330 = 0;
            smacked = true;
            body.Position = previous;
        }
        if (state.Field330 != 0) return;
        host.BurstWeb(true);
        if (state.Field35C == 4 && (uint)XZDistance(body.Position, ArenaCentre) < (uint)state.Field350) SetState(Burning);
        else SetState(smacked ? Laughing : Selecting);
    }

    /// <summary>CCarnage_DoPhysics (0x41CD40): steer to 0x240 (bit 1, speed from turn rate), to 0x240 (bit 2) or the player (bit 4).</summary>
    public void DoPhysics()
    {
        ActorBodyMotion body = host.Actor.Body;
        if ((state.Field218 & 1) != 0)
        {
            AimAngles aim = FixedAim.Calculate(body.Position, state.Field240);
            CinematicActorMotion.TurnTowards(body, aim with { Pitch = 0 }, 10);
            int turnRate = Abs(body.AngularVelocity.Y);
            int speed = turnRate < 64 ? (64 - turnRate) << 6 : 0;
            int scaled = host.AnimationId switch { 7 => 17 * speed, 16 => 6 * speed, _ => 8 * speed };
            body.Velocity = FixedAim.Velocity((int)((uint)scaled >> 12), aim);
        }
        else if ((state.Field218 & 2) != 0)
            CinematicActorMotion.TurnTowards(body, FixedAim.Calculate(body.Position, state.Field240) with { Pitch = 0 }, 8);
        else if ((state.Field218 & 4) != 0)
            CinematicActorMotion.TurnTowards(body, FixedAim.Calculate(body.Position, host.PlayerPosition) with { Pitch = 0 }, 8);
        else
        {
            body.AngularVelocity = default;
            body.AngularAcceleration = default;
        }
        ActorAngles velocity = body.AngularVelocity, acceleration = body.AngularAcceleration;
        short x = unchecked((short)(velocity.X + acceleration.X));
        short y = unchecked((short)(velocity.Y + acceleration.Y));
        body.AngularVelocity = new ActorAngles(unchecked((short)(x - (x >> 2))), unchecked((short)(y - (y >> 2))), velocity.Z).KillSmall();
        for (int tick = 0; tick < host.ElapsedTicks; tick++)
        {
            body.Position += body.Velocity;
            body.Angles += body.AngularVelocity;
        }
        body.Angles = body.Angles.Mask();
    }

    /// <summary>CCarnage::DoSonicBubbleProcessing (0x41C400): bubble phases, player burns at full size, and Carnage's own burn.</summary>
    public void DoSonicBubbleProcessing()
    {
        int elapsed = host.ElapsedTicks;
        switch (state.Field35C)
        {
            case 1:
                state.Field354 = unchecked(state.Field354 + elapsed);
                if (state.Field354 > 240)
                {
                    state.Field35C = 2;
                    state.Field354 = 0;
                    host.SignalControlNode(state.Field358);
                }
                break;
            case 2:
                state.Field350 = unchecked(state.Field350 + 20 * elapsed);
                state.Field354 = unchecked(state.Field354 + elapsed);
                bool growing = host.SetSonicBubbleScale((state.Field354 << 12) / 30);
                if (state.Field354 > 30)
                {
                    state.Field35C = 4;
                    state.Field354 = 0;
                    state.Field350 = 600;
                    if (growing) host.SetSonicBubbleScale(4096);
                }
                break;
            case 4:
                if (state.Field354 > 300)
                {
                    state.Field35C = 8;
                    state.Field354 = 0;
                    host.SignalControlNode(state.Field358);
                }
                else if ((host.PlayerCollisionFlags & 2) != 0 && XZDistance(host.PlayerPosition, ArenaCentre) < state.Field350)
                {
                    bool knock = host.PlayerHealth > 1;
                    host.HitPlayer(new ActorHit((byte)(knock ? 6 : 4), 0, knock ? 16 : 0, 1, default));
                }
                break;
            case 8:
                state.Field36C = 0;
                state.Field350 = unchecked(state.Field350 - 20 * elapsed);
                state.Field354 = unchecked(state.Field354 + elapsed);
                bool shrinking = host.SetSonicBubbleScale(4096 - (state.Field354 << 12) / 30);
                if (state.Field354 > 30)
                {
                    state.Field35C = 1;
                    state.Field354 = 0;
                    state.Field350 = 0;
                    if (shrinking) host.SetSonicBubbleScale(0);
                }
                break;
            default:
                // "Error" through nullsub_1.
                break;
        }
        if (state.Field350 == 0 || state.AiState == Dying ||
            XZDistance(host.Actor.Body.Position, ArenaCentre) >= state.Field350)
        {
            state.Field360 = 0;
            return;
        }
        state.Health = unchecked((short)(state.Health - 2 * elapsed));
        if (state.Health <= 0)
        {
            state.Health = 0;
            SetState(Dying);
        }
        state.Field360 = unchecked(state.Field360 + elapsed);
        if (state.Field360 > DifficultyValue(300, 300, 240, 120) && state.Field35C == 4) state.Field354 = 301;
    }
}
