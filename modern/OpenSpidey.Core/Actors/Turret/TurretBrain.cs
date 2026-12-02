using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Turret;

/// <summary>gPlayer as CTurret reads it: position, CBody::IsDead and the 0x57C unavailable byte.</summary>
public readonly record struct TurretPlayer(object Identity, FixedVector3 Position, bool Dead, bool Unavailable);

public interface ITurretHost
{
    ActorBodyMotion Body { get; }
    /// <summary>CBody 0x44.</summary>
    ushort InputFlags { get; set; }
    /// <summary>CItem 0x04.</summary>
    ushort ItemFlags { get; set; }
    /// <summary>CBody 0x80.</summary>
    int ElapsedTicks { get; }
    /// <summary>CItem 0xE4, the cached player distance compared unsigned with 4500.</summary>
    uint PlayerDistance { get; }
    TurretPlayer? Player { get; }
    bool HasMessages { get; }
    /// <summary>CBaddy::CleanUpMessages(1, 0).</summary>
    void DeleteAllMessages();
    /// <summary>CSuper::RunAnim(0, 0, -1).</summary>
    void RunFirstAnimation();
    /// <summary>Utils_GetGroundHeight with no support output; -1 when nothing is below.</summary>
    int GroundHeight(FixedVector3 position, int above, int below);
    FixedVector3 PositionOf(object target);
    /// <summary>M3dUtils_GetHookPosition with the 0x55984C hooks.</summary>
    FixedVector3 HookPosition(int hook);
    /// <summary>M3d_BuildTransform.</summary>
    void BuildTransform();
    bool HasJoints { get; }
    /// <summary>CSuper::ApplyPose(0x559870): allocates the two joints on first use, then rebuilds the pose.</summary>
    void ApplyPose();
    /// <summary>Joint 1 words 0 and 1.</summary>
    void SetHeadJoint(short pitch, short yaw);
    /// <summary>Mem_RecoverPointer on the 0x370 CTurretLaser handle.</summary>
    bool LaserPresent { get; }
    /// <summary>new CTurretLaser (0x4E3BD0) and Mem_MakeHandle into 0x370.</summary>
    void CreateLaser();
    /// <summary>The laser's virtual destructor, then 0x370 is cleared.</summary>
    void DeleteLaser();
    /// <summary>CTurretLaser::SetPos (0x4E3DF0).</summary>
    void SetLaserPosition(FixedVector3 start, ActorAngles direction);
    uint PlayPositionSound(ushort sound, FixedVector3 position);
    void StopSound(uint handle);
}

public interface ITurretDeathHost
{
    ActorBodyMotion Body { get; }
    FixedVector3 HookPosition(int hook);
    /// <summary>new CWibbling3DExplosion after a successful allocation.</summary>
    void CreateExplosion(ExplosionModelParameters parameters);
    /// <summary>new CTurretChunk (0x4E41F0) with the turret's position and angles.</summary>
    void CreateChunk(FixedVector3 position, ActorAngles angles, FixedVector3 velocity);
    /// <summary>The inlined CTurretBase constructor: a type401 CBody showing turret model 0.</summary>
    void CreateBase(FixedVector3 position, ActorAngles angles);
    uint PlayPositionSound(ushort sound, FixedVector3 position);
    /// <summary>CBaddy::Die(0) (0x404320).</summary>
    void Die();
}

/// <summary>CTurret constructor tail, AI (0x4E49F0), ProcessPattern (0x4E5200), CalculateBurstCharacteristics (0x4E4F20),
/// PointAtTarget (0x4E55C0) and Hit (0x4E4C70).</summary>
public static class TurretBrain
{
    public static void Construct(TurretState state, Action attachToBaddyList)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(attachToBaddyList);
        attachToBaddyList();
        state.CombatFlags |= 0x10200;
        state.Field20C = 1;
    }

    public static void Advance(TurretState state, ITurretHost host, Func<int, int> random)
    {
        ArgumentNullException.ThrowIfNull(state); ArgumentNullException.ThrowIfNull(host); ArgumentNullException.ThrowIfNull(random);
        ushort input = host.InputFlags;
        state.SignalSnapshot = input;
        if ((input & 1) != 0)
        {
            state.PulsesReceived = unchecked((byte)(state.PulsesReceived + 1));
            host.InputFlags = unchecked((ushort)(input & 0xFFFE));
        }
        if (host.HasMessages) host.DeleteAllMessages();
        if (!state.AnimationStarted)
        {
            host.ItemFlags |= 4;
            state.AnimationStarted = true;
            host.RunFirstAnimation();
        }
        ProcessPattern(state, host, random);
        if ((host.ItemFlags & 4) == 0) { host.BuildTransform(); return; }
        if ((state.TargetFlags & 0x10) != 0)
        {
            state.AimPoint = host.PositionOf(state.Target ?? throw new InvalidOperationException("CTurret 0x378 target is null."));
            PointAtTarget(state, host);
        }
        else if ((state.TargetFlags & 4) != 0) PointAtTarget(state, host);
        state.HeadAngles = (state.HeadAngles + state.HeadVelocity).Mask();
        ActorAngles velocity = state.HeadVelocity + state.HeadAcceleration;
        AxisDamping damping = host.Body.AngularDamping;
        state.HeadVelocity = new ActorAngles(Damp(velocity.X, damping.X), Damp(velocity.Y, damping.Y), Damp(velocity.Z, damping.Z)).KillSmall();
        host.ApplyPose();
        if (state.LaserOn)
        {
            if (!host.LaserPresent)
            {
                host.CreateLaser();
                state.LaserSound = host.PlayPositionSound(0x81C3, host.Body.Position);
            }
            var direction = new ActorAngles(state.HeadAngles.X, unchecked((short)(state.HeadAngles.Y + host.Body.Angles.Y)), 0);
            host.SetLaserPosition(host.HookPosition(1), direction);
        }
        else if (host.LaserPresent)
        {
            host.DeleteLaser();
            if (state.LaserSound != 0) { host.StopSound(state.LaserSound); state.LaserSound = 0; }
        }
    }

    public static void ProcessPattern(TurretState state, ITurretHost host, Func<int, int> random)
    {
        if (state.Pattern != 0)
        {
            if (state.Pattern != 1) throw new InvalidOperationException("Bad pattern");
            return;
        }
        switch (state.Subpattern)
        {
            case 0:
            {
                int ground = host.GroundHeight(host.Body.Position, 0, 4096);
                if (ground != -1) host.Body.Position = host.Body.Position with { Y = unchecked(ground - 0xDC000) };
                state.Counter = 0;
                state.Subpattern++;
                goto case 1;
            }
            case 1:
            {
                TurretPlayer? player = host.Player;
                if (player is not { } live || host.PlayerDistance >= 4500 || live.Unavailable)
                {
                    state.TargetFlags &= ~0x1Cu;
                    state.Counter = 0;
                    return;
                }
                if (!live.Dead) { state.Target = live.Identity; state.TargetFlags |= 0x10; }
                int counter = state.Counter + host.ElapsedTicks;
                if (counter <= 120) { state.Counter = unchecked((short)counter); return; }
                CalculateBurstCharacteristics(state, host.Body.Position, live.Position, random);
                state.AimPoint = state.SweepStart;
                state.TargetFlags = (state.TargetFlags & ~0x1Cu) | 4;
                state.Subpattern++;
                state.Counter = 30;
                state.BurstIndex = 0;
                return;
            }
            case 2:
            {
                state.AimPoint = state.SweepStart;
                state.TargetFlags |= 4;
                int counter = state.Counter - host.ElapsedTicks;
                if (counter > 0) { state.Counter = unchecked((short)counter); return; }
                state.Counter = 0;
                state.LaserOn = true;
                state.Subpattern++;
                return;
            }
            case 3:
            {
                int counter = state.Counter + host.ElapsedTicks;
                if (counter <= 90)
                {
                    state.Counter = unchecked((short)counter);
                    state.AimPoint = state.SweepStart + state.SweepStep * counter;
                    state.TargetFlags |= 4;
                    return;
                }
                state.LaserOn = false;
                state.Counter = 0;
                int burst = state.BurstIndex + 1;
                if (burst >= 1)
                {
                    state.Counter = 0;
                    state.Subpattern -= 2;
                    return;
                }
                // One burst per salvo: the source keeps this reload path although 0x224 starts at zero.
                state.BurstIndex = unchecked((short)burst);
                TurretPlayer player = host.Player ?? throw new InvalidOperationException("CTurret burst requires gPlayer.");
                CalculateBurstCharacteristics(state, host.Body.Position, player.Position, random);
                state.AimPoint = state.SweepStart;
                state.TargetFlags = (state.TargetFlags & ~0x1Cu) | 4;
                state.Counter = 30;
                state.Subpattern--;
                return;
            }
            default: throw new InvalidOperationException("Bad subpattern");
        }
    }

    /// <summary>Picks a random diameter of the 256-unit circle around the player, perpendicular to the turret's line of fire.</summary>
    public static void CalculateBurstCharacteristics(TurretState state, FixedVector3 turretPosition, FixedVector3 playerPosition,
        Func<int, int> random)
    {
        FixedVector3 line = FixedVectorMath.Normalize((playerPosition - turretPosition) >> 12);
        (FixedVector3 first, FixedVector3 second) = OriginalPerpendiculars.Calculate(line);
        int angle = random(4096);
        (short sine, short cosine) = GameAngle.Heading(angle);
        FixedVector3 secondArm = ((second * 256) >> 12) * cosine;
        FixedVector3 firstArm = ((first * 256) >> 12) * sine;
        state.SweepStart = playerPosition + firstArm + secondArm;
        (short endSine, short endCosine) = GameAngle.Heading(angle - 2048);
        FixedVector3 endSecond = ((second * 256) >> 12) * endCosine;
        FixedVector3 endFirst = ((first * 256) >> 12) * endSine;
        FixedVector3 end = playerPosition + endFirst + endSecond;
        state.SweepStep = (end - state.SweepStart) / 90;
    }

    public static void PointAtTarget(TurretState state, ITurretHost host)
    {
        FixedVector3 origin = host.HookPosition(0);
        AimAngles aim = FixedAim.Calculate(origin, state.AimPoint);
        short yaw = (short)((aim.Yaw - host.Body.Angles.Y) & 0xFFF);
        short pitchDelta = Wrap(aim.Pitch - state.HeadAngles.X), yawDelta = Wrap(yaw - state.HeadAngles.Y);
        if (pitchDelta != 0 || yawDelta != 0)
            state.HeadAcceleration = state.HeadAcceleration with
            { X = unchecked((short)(50 * pitchDelta >> 8)), Y = unchecked((short)(50 * yawDelta >> 8)) };
        else state.HeadVelocity = state.HeadVelocity with { X = 0, Y = 0 };
        if (!host.HasJoints) host.ApplyPose();
        host.SetHeadJoint(state.HeadAngles.X, state.HeadAngles.Y);
    }

    /// <summary>Returns the source's constant 1.</summary>
    public static bool Hit(TurretState state, byte flags, ushort damage, ITurretDeathHost host)
    {
        ArgumentNullException.ThrowIfNull(state); ArgumentNullException.ThrowIfNull(host);
        if (state.Health <= 0 || (flags & 4) == 0) return true;
        state.Health = unchecked((short)(state.Health - damage));
        if (state.Health > 0) return true;
        FixedVector3 position = host.Body.Position;
        FixedVector3 explosion = position with { Y = unchecked(position.Y + 0x80000) };
        host.CreateExplosion(new(explosion, "expgrnd", 1, 0, 2250, 800, 192, 2, 8, 0, 0));
        host.CreateExplosion(new(explosion, "expgrnd", 1, 0, 2250, 400, 128, 2, 10, 10, 8));
        host.CreateExplosion(new(explosion, "expgrnd", 1, 2, 2250, 400, 128, 2, 10, 10, 8));
        _ = host.HookPosition(3);
        host.CreateChunk(host.Body.Position, host.Body.Angles, new(0, -65536, 0));
        host.CreateBase(host.HookPosition(2), host.Body.Angles);
        host.PlayPositionSound(0x81C2, host.Body.Position);
        host.Die();
        return true;
    }

    private static short Damp(short value, byte shift) => unchecked((short)(value - (value >> shift)));
    private static short Wrap(int value)
    {
        short delta = unchecked((short)value);
        if (delta < -2048) delta = unchecked((short)(delta + 4096));
        if (delta > 2048) delta = unchecked((short)(delta - 4096));
        return delta;
    }
}
