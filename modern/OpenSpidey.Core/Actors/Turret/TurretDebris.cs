using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Turret;

/// <summary>CTurretChunk (ctor 0x4E41F0, AI 0x4E43A0): turret model 1 thrown upward under gravity until it lands or times out.</summary>
public sealed class TurretChunkState
{
    public const short Type = 401;
    public const int ModelIndex = 1;
    public FixedVector3 Position { get; private set; }
    public ActorAngles Angles { get; private set; }
    /// <summary>0x60 / 0x6C velocity and acceleration; 0x78 friction shift 12 on every axis.</summary>
    public FixedVector3 Velocity { get; private set; }
    public FixedVector3 Acceleration { get; } = new(0, 4096, 0);
    /// <summary>0x88.</summary>
    public ActorAngles AngularVelocity { get; }
    /// <summary>0xF8, decremented by the elapsed ticks.</summary>
    public int Lifetime { get; private set; } = 120;
    public bool Alive { get; private set; } = true;

    /// <summary>The source keeps only the X/Z of <paramref name="velocity"/>, scaled by 32; Y is always -131072.</summary>
    public TurretChunkState(FixedVector3 position, ActorAngles angles, FixedVector3 velocity, Func<int, int> random)
    {
        ArgumentNullException.ThrowIfNull(random);
        Position = position; Angles = angles;
        Velocity = new(unchecked(32 * velocity.X), -131072, unchecked(32 * velocity.Z));
        short pitch = unchecked((short)(64 - random(32)));
        short yaw = unchecked((short)(64 - random(32)));
        AngularVelocity = new(pitch, yaw, 0);
    }

    /// <param name="landed">M3dZone_LineToItem(mode1) from the previous to the new position reports a hit.</param>
    public void Advance(int elapsedTicks, Func<FixedVector3, FixedVector3, bool> landed)
    {
        ArgumentNullException.ThrowIfNull(landed);
        if (!Alive) return;
        Lifetime = unchecked(Lifetime - elapsedTicks);
        if (Lifetime <= 0) { Alive = false; return; }
        FixedVector3 previous = Position;
        for (int tick = 0; tick < elapsedTicks; tick++)
        {
            Velocity += Acceleration;
            Velocity -= new FixedVector3(Velocity.X >> 12, Velocity.Y >> 12, Velocity.Z >> 12);
            Position += Velocity;
            Angles += AngularVelocity;
        }
        if (landed(previous, Position)) Alive = false;
    }
}

/// <summary>Inlined CTurretBase constructor (in CTurret::Hit) and AI (0x4E4650): turret model 0 venting steam for 300 ticks.</summary>
public sealed class TurretBaseState(FixedVector3 position, ActorAngles angles)
{
    public const short Type = 401;
    public const int ModelIndex = 0;
    public FixedVector3 Position { get; } = position;
    public ActorAngles Angles { get; } = angles;
    /// <summary>0xF8.</summary>
    public int Age { get; private set; }

    public TurretSteamState? Advance(int elapsedTicks, Func<int, int> random)
    {
        ArgumentNullException.ThrowIfNull(random);
        Age = unchecked(Age + elapsedTicks);
        if (Age >= 300) return null;
        (short sine, short cosine) = GameAngle.Heading(random(4096));
        var steam = new TurretSteamState(Position with { Y = unchecked(Position.Y - 0xBE000) },
            new(unchecked(2 * sine), -32768, unchecked(2 * cosine)));
        steam.Angle = unchecked((short)random(4096));
        return steam;
    }
}

/// <summary>CTurretSteam (CFlatBit, vtable 0x53C62C): gAnimTable[1] "SMOKE", Move 0x4E4520.</summary>
public sealed class TurretSteamState(FixedVector3 position, FixedVector3 velocity)
{
    public const int AnimationIndex = 1;
    public FixedVector3 Position { get; private set; } = position;
    public FixedVector3 Velocity { get; private set; } = velocity;
    /// <summary>CFlatBit 0x40: flag 0x2000000 with the grey from SetTransparency(64).</summary>
    public uint CodeRgb { get; private set; } = 0x2E404040;
    /// <summary>0x54, the 8.8 animation step; 0x52/0x53 the frame and fraction.</summary>
    public ushort AnimationStep { get; private set; } = 128;
    public sbyte Frame { get; private set; }
    public byte FrameFraction { get; private set; }
    /// <summary>0x56.</summary>
    public short Scale { get; private set; } = 768;
    /// <summary>0x58.</summary>
    public short Angle { get; set; }
    public uint PostScale => 0x10001000;
    public short Age { get; private set; }
    public bool Alive { get; private set; } = true;

    public void Move(int frameCount, Func<int, int> random)
    {
        ArgumentNullException.ThrowIfNull(random);
        if (!Alive) return;
        if (AnimationStep != 0)
        {
            int accumulator = unchecked((ushort)(((byte)Frame << 8) | FrameFraction) + AnimationStep);
            FrameFraction = unchecked((byte)accumulator);
            Frame = unchecked((sbyte)(accumulator >> 8));
            if (Frame >= frameCount) { AnimationStep = 0; Frame = unchecked((sbyte)(frameCount - 1)); }
        }
        Position += Velocity;
        Velocity = Velocity with { Y = unchecked(Velocity.Y - 1024) };
        Age = unchecked((short)(Age + 1));
        if (Age > 30) { Alive = false; return; }
        byte grey = unchecked((byte)(64 - 2 * Age));
        CodeRgb = (CodeRgb & 0xFF000000) | grey | ((uint)grey << 8) | ((uint)grey << 16);
        Scale = unchecked((short)(random(8) + 8 * (Age + 96)));
    }
}
