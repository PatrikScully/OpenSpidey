using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Effects;

/// <summary>CSmokeGenerator (ctor 0x412A30, Move 0x412AF0): emits CMotionBlur puffs for a fixed number of updates.</summary>
public sealed class SmokeGeneratorState
{
    public FixedVector3 Position { get; }
    /// <summary>0x0E; 0xFFFF never expires.</summary>
    public ushort Duration { get; }
    /// <summary>0x3C puffs per Move.</summary>
    public int Count { get; }
    /// <summary>0x40..0x42, passed to each puff's SetRGB.</summary>
    public byte Red { get; }
    public byte Green { get; }
    public byte Blue { get; }
    /// <summary>0x44 / 0x48 upward speed base and random range, whole units.</summary>
    public int RiseBase { get; }
    public int RiseRange { get; }
    /// <summary>0x4C / 0x50 puff scale base and random range.</summary>
    public int ScaleBase { get; }
    public int ScaleRange { get; }
    /// <summary>0x38, copied to every puff (100 unless the creator overrides it).</summary>
    public short PuffWord38 { get; set; } = 100;
    public short Age { get; private set; }
    public bool Alive { get; private set; } = true;

    public SmokeGeneratorState(FixedVector3 position, ushort duration, int count, byte red, byte green, byte blue,
        int riseBase, int riseRange, int scaleBase, int scaleRange)
    {
        if (duration == 0) throw new ArgumentOutOfRangeException(nameof(duration), "Smoke duration must be non zero");
        Position = position; Duration = duration; Count = count; Red = red; Green = green; Blue = blue;
        RiseBase = riseBase; RiseRange = riseRange; ScaleBase = scaleBase; ScaleRange = scaleRange;
    }

    public IReadOnlyList<MotionBlurState> Move(Func<int, int> random)
    {
        ArgumentNullException.ThrowIfNull(random);
        var puffs = new List<MotionBlurState>();
        if (!Alive) return puffs;
        for (int index = 0; index < Count; index++)
        {
            int rise = unchecked(-4096 * (RiseBase + random(RiseRange)));
            int scale = unchecked(ScaleBase + (short)random(ScaleRange));
            var puff = new MotionBlurState(Position, new(0, rise, 0), unchecked((ushort)scale), 0, 10)
            { Word38 = PuffWord38, Angle = unchecked((short)random(4096)) };
            puff.SetRgb(Red, Green, Blue);
            puffs.Add(puff);
        }
        Age = unchecked((short)(Age + 1));
        // Signed 0x0C against unsigned 0x0E, as at 0x412AF0: durations above 0x7FFF never expire.
        if (Age == Duration && Duration != 0xFFFF) Alive = false;
        return puffs;
    }
}

/// <summary>CMotionBlur (ctor 0x40FA80, Move 0x40FC70): a gAnimTable[1] "SMOKE" flat bit that drifts, shrinks and fades.</summary>
public sealed class MotionBlurState(FixedVector3 position, FixedVector3 velocity, ushort scale, short shrink, short fade)
{
    public const int AnimationIndex = 1;
    public FixedVector3 Position { get; private set; } = position;
    public FixedVector3 Velocity { get; } = velocity;
    /// <summary>0x56, reduced by 0x3E per Move.</summary>
    public short Scale { get; private set; } = unchecked((short)scale);
    public short Shrink { get; } = shrink;
    /// <summary>0x3C, subtracted from each colour byte per Move.</summary>
    public short Fade { get; } = fade;
    public uint CodeRgb { get; private set; } = 0x2E808080;
    public short Word38 { get; set; }
    public short Angle { get; set; }
    public uint PostScale => 0x10001000;
    public sbyte Frame { get; private set; }
    public short Age { get; private set; }
    public bool Alive { get; private set; } = true;

    public void SetRgb(byte red, byte green, byte blue) =>
        CodeRgb = (CodeRgb & 0xFF000000) | red | ((uint)green << 8) | ((uint)blue << 16);

    public void Move(int frameCount)
    {
        if (!Alive) return;
        Position += Velocity;
        Scale = unchecked((short)(Scale - Shrink));
        if (Scale < 0) { Scale = 0; Alive = false; return; }
        byte red = Faded((byte)CodeRgb), green = Faded((byte)(CodeRgb >> 8)), blue = Faded((byte)(CodeRgb >> 16));
        CodeRgb = (CodeRgb & 0xFF000000) | red | ((uint)green << 8) | ((uint)blue << 16);
        if ((CodeRgb & 0xFFFFFF) == 0) { Alive = false; return; }
        Age = unchecked((short)(Age + 1));
        if ((Age & 1) != 0)
        {
            Frame = unchecked((sbyte)(Frame + 1));
            if (Frame >= frameCount) Frame = 0;
        }
    }

    private byte Faded(byte channel) => Fade <= channel ? unchecked((byte)(channel - Fade)) : (byte)0;
}
