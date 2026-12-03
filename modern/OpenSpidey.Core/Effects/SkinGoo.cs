using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Effects;

/// <summary>
/// One row of the name-string goo table (SSkinGooSource2, 0x44 bytes): part, two vertices, a flip
/// bit toggled on every use, and two texture names chosen by Rnd(2).
/// </summary>
public readonly record struct SkinGooSource(byte Part, byte VertexA, byte VertexB, byte InitialFlip, string TextureA, string TextureB);

/// <summary>SSkinGooParams: step base/range (used twice), amplitude base/range, and launch-velocity range.</summary>
public readonly record struct SkinGooParams(byte StepBase, byte StepRange, byte AmplitudeBase, byte AmplitudeRange, byte VelocityRange);

/// <summary>Model-space vertex copied into the goo at construction. The part index rides along as the hook part.</summary>
public readonly record struct SkinGooVertex(short X, short Y, short Z);

/// <summary>
/// One CSkinGoo quad (0x43A9F0 / 0x43AD30). Corners are mPos, mPosB, mPosC, mPosD:
/// the flared endpoints and the two transformed skin vertices.
/// </summary>
public sealed class SkinGooParticle
{
    public ushort Part { get; internal set; }
    public SkinGooVertex LocalA { get; internal set; }
    public SkinGooVertex LocalB { get; internal set; }
    public string Texture { get; internal set; } = "";
    public int StepA { get; internal set; }
    public int StepB { get; internal set; }
    public int Amplitude { get; internal set; }
    public FixedVector3 Velocity { get; internal set; }
    public int AccumulatorA { get; internal set; }
    public int AccumulatorB { get; internal set; }
    public short Age { get; internal set; }
    public bool HasSample { get; internal set; }
    public bool Alive { get; internal set; } = true;
    public uint CodeBgr { get; internal set; }
    public uint Tint { get; internal set; }
    public FixedVector3 Position { get; internal set; }
    public FixedVector3 PositionB { get; internal set; }
    public FixedVector3 PositionC { get; internal set; }
    public FixedVector3 PositionD { get; internal set; }
    internal FixedVector3 PreviousA { get; set; }
    internal FixedVector3 PreviousB { get; set; }
}

/// <summary>
/// CSkinGoo construction and Move. Super Ock and Venom spawn through the name-string constructor.
/// Carnage uses the checksum constructor; its rows are resolved to the same part, vertex, flip and
/// texture-name fields before they reach <see cref="Create"/>.
/// </summary>
public static class SkinGoo
{
    public const int SourceCount = 19;
    public const int Saturated = 2048;
    public const int DeathAge = 5;
    public const uint InitialCode = 0x1C0001;
    public const uint InitialTint = 0x808080;

    /// <summary>
    /// Name-string constructor 0x43A9F0. <paramref name="flips"/> is the mutable byte 3 of each source.
    /// <paramref name="random"/> is Rnd, called eight times: index, texture, two steps, amplitude, three velocities.
    /// </summary>
    public static SkinGooParticle Create(ReadOnlySpan<SkinGooSource> sources, Span<byte> flips, SkinGooParams parameters,
        Func<int, int> random, Func<int, int, SkinGooVertex> vertex, bool ownerTinted, byte ownerTint)
    {
        ArgumentNullException.ThrowIfNull(random);
        ArgumentNullException.ThrowIfNull(vertex);
        if (sources.Length == 0 || flips.Length != sources.Length)
            throw new ArgumentException("CSkinGoo needs one flip byte per source.");
        int index = random(sources.Length);
        int textureChoice = random(2);
        SkinGooSource source = sources[index];
        int first = source.VertexA;
        int second = source.VertexB;
        if (flips[index] != 0) (first, second) = (second, first);
        flips[index] ^= 1;
        SkinGooVertex localA = vertex(source.Part, first);
        SkinGooVertex localB = vertex(source.Part, second);
        int velocityRange = parameters.VelocityRange;
        uint code = SemiTransparent(InitialCode) & ~0x40u;
        uint tint = InitialTint;
        if (ownerTinted)
        {
            code = SemiTransparent(code);
            tint = Grey(ownerTint);
        }
        return new SkinGooParticle
        {
            Part = source.Part,
            LocalA = localA,
            LocalB = localB,
            Texture = textureChoice == 0 ? source.TextureA : textureChoice == 1 ? source.TextureB : "",
            StepA = parameters.StepBase + random(parameters.StepRange),
            StepB = parameters.StepBase + random(parameters.StepRange),
            Amplitude = parameters.AmplitudeBase + random(parameters.AmplitudeRange),
            Velocity = new(
                (random(2 * velocityRange + 1) - velocityRange) << 12,
                (random(2 * velocityRange + 1) - velocityRange) << 12,
                (random(2 * velocityRange + 1) - velocityRange) << 12),
            CodeBgr = code,
            Tint = tint
        };
    }

    /// <summary>
    /// CSkinGoo::Move (0x43AD30) after the two skin vertices have been run through
    /// M3dUtils_GetDynamicHookPosition. Both endpoints flare along the normalized
    /// (midpoint - body + launch velocity), scaled by amplitude * sin(accumulator).
    /// After the first sample the endpoints ease a quarter of the way toward the new target.
    /// Once both accumulators sit at 2048, five more ticks and the quad dies.
    /// </summary>
    public static void Advance(SkinGooParticle particle, FixedVector3 worldA, FixedVector3 worldB, FixedVector3 bodyPosition,
        bool ownerTinted, byte ownerTint)
    {
        ArgumentNullException.ThrowIfNull(particle);
        if (!particle.Alive) return;
        if (ownerTinted)
        {
            particle.CodeBgr |= 0x40;
            particle.Tint = Grey(ownerTint);
        }
        particle.PositionC = worldA;
        particle.PositionD = worldB;
        FixedVector3 direction = ((worldA + worldB) >> 1) - bodyPosition + particle.Velocity;
        int length = DirectionLength(direction);
        if (length != 0) direction = direction / length;
        particle.AccumulatorA = Clamp(particle.AccumulatorA + particle.StepA);
        particle.AccumulatorB = Clamp(particle.AccumulatorB + particle.StepB);
        if (particle.AccumulatorA == Saturated && particle.AccumulatorB == Saturated)
        {
            particle.Age = unchecked((short)(particle.Age + 1));
            if (particle.Age >= DeathAge) particle.Alive = false;
        }
        int scaleA = unchecked(particle.Amplitude * GameAngle.Heading(particle.AccumulatorA & 0xFFF).Sine) >> 12;
        int scaleB = unchecked(particle.Amplitude * GameAngle.Heading(particle.AccumulatorB & 0xFFF).Sine) >> 12;
        particle.Position = worldA + direction * scaleA;
        particle.PositionB = worldB + direction * scaleB;
        if (particle.HasSample)
        {
            particle.Position = particle.PreviousA + ((particle.Position - particle.PreviousA) >> 2);
            particle.PositionB = particle.PreviousB + ((particle.PositionB - particle.PreviousB) >> 2);
        }
        particle.HasSample = true;
        particle.PreviousA = particle.Position;
        particle.PreviousB = particle.PositionB;
    }

    private static int Clamp(int accumulator) => accumulator > Saturated ? Saturated : accumulator;

    private static int DirectionLength(FixedVector3 vector)
    {
        FixedVector3 shifted = vector >> 12;
        int sum = unchecked(shifted.X * shifted.X + shifted.Y * shifted.Y + shifted.Z * shifted.Z);
        return FixedVectorMath.OriginalSquareRoot(sum);
    }

    // PC 0x409390 clears bit 8, then ORs 0x2C0. The low bit of the quad ctor's 0x1C0001 stays set.
    private static uint SemiTransparent(uint code) => (code & ~0x100u) | 0x2C0;

    private static uint Grey(byte value) => (uint)(value | (value << 8) | (value << 16));
}

/// <summary>
/// CNonRenderedBit Move (0x4CBE80, 0x4E9540 and 0x41B910): every tick, while the owner is alive, spawn one
/// goo and let it move. The gate increments and clears because the threshold is only <c>&gt; 0</c>.
/// <see cref="Spawning"/> clear is the bit's delete: quads already born keep moving until they die.
/// </summary>
public sealed class SkinGooEmitter
{
    private readonly SkinGooSource[] sources;
    private readonly byte[] flips;
    private readonly SkinGooParams parameters;
    private readonly List<SkinGooParticle> particles = [];
    private int gate;

    public SkinGooEmitter(IReadOnlyList<SkinGooSource> sources, SkinGooParams parameters)
    {
        ArgumentNullException.ThrowIfNull(sources);
        this.sources = sources.ToArray();
        flips = sources.Select(source => source.InitialFlip).ToArray();
        this.parameters = parameters;
    }

    public IReadOnlyList<SkinGooParticle> Particles => particles;

    /// <summary>False after CVenomElectrified is deleted. Flip bytes stay on this emitter, matching the global table.</summary>
    public bool Spawning { get; set; } = true;

    public void Tick(Func<int, int> random, Func<int, int, SkinGooVertex> vertex, FixedVector3 bodyPosition,
        bool ownerTinted, byte ownerTint, Func<SkinGooParticle, (FixedVector3 A, FixedVector3 B)> world)
    {
        ArgumentNullException.ThrowIfNull(world);
        if (Spawning)
        {
            gate++;
            if (gate > 0)
            {
                particles.Add(SkinGoo.Create(sources, flips, parameters, random, vertex, ownerTinted, ownerTint));
                gate = 0;
            }
        }
        foreach (SkinGooParticle particle in particles)
        {
            if (!particle.Alive) continue;
            (FixedVector3 a, FixedVector3 b) = world(particle);
            SkinGoo.Advance(particle, a, b, bodyPosition, ownerTinted, ownerTint);
        }
        particles.RemoveAll(particle => !particle.Alive);
    }

    public void Clear() => particles.Clear();
}
