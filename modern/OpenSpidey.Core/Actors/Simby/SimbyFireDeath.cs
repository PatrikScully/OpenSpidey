using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Simby;

/// <summary>Services CSimbyFireDeath uses while it owns the burning Simby.</summary>
public interface ISimbyFireDeathHost
{
    /// <summary>Mem_RecoverPointer of the handle taken in the constructor. False retires the burn without touching flags.</summary>
    bool SimbyPresent { get; }
    FixedVector3 Position { get; set; }
    ushort ItemFlags { get; set; }
    uint BehaviorFlags { get; set; }
    uint ExtraFlags { get; set; }
    short Field156 { get; set; }
    int Rgb { get; set; }
    /// <summary>SPSXRegion ppModels vertex lists. Each inner list is one part; its index is the hook part.</summary>
    IReadOnlyList<IReadOnlyList<ActorHook>> PartVertices { get; }
    FixedVector3 DynamicHookPosition(ActorHook hook);
    int Random(int bound);
    /// <summary>new CEmber(position, 256). The implementation consumes the ember constructor's random calls.</summary>
    void SpawnEmber(FixedVector3 position, int scale);
    /// <summary>new CSimbyMeltSplat(position). The implementation consumes Rnd(50) and Rnd(4096).</summary>
    void SpawnMeltSplat(FixedVector3 position);
    /// <summary>The inlined CSymBurn at the Simby's position plus 100 units. Visual only.</summary>
    void SpawnSymBurn(FixedVector3 position);
    /// <summary>CBaddy::Die(0) on the Simby.</summary>
    void Die();
}

/// <summary>
/// CSimbyFireDeath (constructor 0x4A3640, Move 0x4A38F0, destructor 0x4A3860).
/// The constructor owns BehaviorFlags bit 0x1000; the destructor clears it after the rising Move returns.
/// </summary>
public sealed class SimbyFireDeath
{
    private readonly ISimbyFireDeathHost host;
    private readonly FixedVector3[] samples;
    public bool Alive { get; private set; } = true;
    public short Age { get; private set; }
    public int Phase { get; private set; }
    public IReadOnlyList<FixedVector3> Samples => samples;

    public SimbyFireDeath(ISimbyFireDeathHost host)
    {
        ArgumentNullException.ThrowIfNull(host);
        if (!host.SimbyPresent) throw new InvalidOperationException("CSimbyFireDeath requires its Simby.");
        this.host = host;
        host.ExtraFlags |= 8;
        host.ItemFlags = unchecked((ushort)(host.ItemFlags | 0x408));
        host.BehaviorFlags |= 0x1000;
        FixedVector3 position = host.Position;
        host.Field156 = unchecked((short)((position.Y >> 12) + 100));
        host.Rgb = 0x202020;
        IReadOnlyList<IReadOnlyList<ActorHook>> parts = host.PartVertices;
        samples = new FixedVector3[parts.Count];
        for (int part = 0; part < parts.Count; part++)
        {
            IReadOnlyList<ActorHook> vertices = parts[part];
            int index = host.Random(vertices.Count);
            samples[part] = host.DynamicHookPosition(SelectVertex(vertices, index, part));
        }
        host.SpawnSymBurn(position with { Y = unchecked(position.Y + 0x64000) });
    }

    public void Move()
    {
        if (!Alive) return;
        if (!host.SimbyPresent)
        {
            Alive = false;
            return;
        }
        int ceiling = host.Field156 << 12;
        int phase = Phase;
        int sine = GameAngle.Heading(phase).Sine;
        Phase = unchecked(phase + 0x50);
        int intensity = ((sine * 100) >> 12) + 0xCE;
        if (intensity > 255) intensity = 255;
        int scaled = unchecked(intensity * 123);
        host.Rgb = unchecked((scaled & ~0xFF) | intensity);
        host.ItemFlags = unchecked((ushort)(host.ItemFlags | 0x400));
        IReadOnlyList<IReadOnlyList<ActorHook>> parts = host.PartVertices;
        for (int spawned = 0; spawned < 2; spawned++)
        {
            int count = parts.Count;
            int part = host.Random(count);
            // A missing catalogue cannot index ppModels[Rnd(0)]. Real regions have at least one part.
            if (count == 0) continue;
            if ((uint)part >= (uint)count) throw new InvalidOperationException("CSimbyFireDeath part Rnd fell outside the region.");
            IReadOnlyList<ActorHook> vertices = parts[part];
            int index = host.Random(vertices.Count);
            FixedVector3 position = host.DynamicHookPosition(SelectVertex(vertices, index, part));
            host.SpawnEmber(position with { Y = ceiling }, 256);
        }
        Age = unchecked((short)(Age + 1));
        if (Age <= 30) return;
        FixedVector3 body = host.Position;
        int risen = unchecked(body.Y + 0x4000);
        host.Position = body with { Y = risen };
        bool dying = risen > (host.Field156 + 100) << 12;
        if (dying) host.Die();
        if (parts.Count != 0)
        {
            int count = Math.Min(parts.Count, samples.Length);
            for (int part = 0; part < count; part++)
            {
                int previous = samples[part].Y;
                int next = unchecked(previous + 0x4000);
                samples[part] = samples[part] with { Y = next };
                if (previous <= ceiling && next > ceiling)
                    host.SpawnMeltSplat(new(samples[part].X, ceiling, samples[part].Z));
            }
        }
        if (!dying) return;
        // CBit::Die only marks the bit. Bit_RemoveDeadBits runs the destructor after this Move returns.
        if (host.SimbyPresent)
        {
            host.ItemFlags = unchecked((ushort)(host.ItemFlags & 0xFBF7));
            host.BehaviorFlags &= ~0x1000u;
            host.ExtraFlags &= ~8u;
        }
        Alive = false;
    }

    private static ActorHook SelectVertex(IReadOnlyList<ActorHook> vertices, int index, int part)
    {
        if (vertices.Count == 0) return new(0, 0, 0, unchecked((ushort)part));
        if ((uint)index >= (uint)vertices.Count)
            throw new InvalidOperationException("CSimbyFireDeath vertex Rnd fell outside the part.");
        ActorHook source = vertices[index];
        return new(source.X, source.Y, source.Z, unchecked((ushort)part));
    }
}
