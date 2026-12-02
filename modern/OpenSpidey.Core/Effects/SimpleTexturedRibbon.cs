using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Effects;

/// <summary>Texture fields CSimpleTexturedRibbon::SetTexture copies out of a Texture (u0 through TexWin).</summary>
public readonly record struct SimpleRibbonTexture(
    byte U0, byte V0, ushort Clut,
    byte U1, byte V1, ushort Page,
    byte U2, byte V2, byte U3, byte V3, uint TexWindow);

/// <summary>One 32-byte SRibbonTexture. SetNumFaces fills the first 16 bytes; SetTexture fills the page and UVs.</summary>
public struct SimpleRibbonFace
{
    public ushort Code;
    public ushort Param;
    public byte Vertex0, Vertex1, Vertex2, Vertex3;
    public byte Cross0, Cross1, Cross2, Cross3;
    public ushort Pad0, Pad1;
    public byte U0, V0;
    public ushort Clut;
    public byte U1, V1;
    public ushort Page;
    public byte U2, V2, U3, V3;
    public uint TexWindow;
}

/// <summary>
/// CSimpleTexturedRibbon (constructor 0x40A460, destructor 0x40A510).
/// SetNumFaces 0x40A5B0 builds faces+1 spine points. SetTexture 0x40A6D0, SetOpaque 0x40A6B0,
/// SetRGB 0x40A920, SetWidth 0x40A970 and SetWidthi 0x40A9B0 update that spine.
/// Callers write a point by storing three dwords at stride 28. Display 0x40AA00 reads the same spine
/// from the special-display list; this object keeps the list links and the values that pass consumes.
/// </summary>
public sealed class SimpleTexturedRibbon
{
    public int FaceCount { get; }
    public int FacesToDisplay { get; }
    public bool Protected { get; set; }
    public bool Alive { get; private set; } = true;
    public byte FrictionX { get; } = 1;
    public byte FrictionY { get; } = 1;
    public byte FrictionZ { get; } = 1;
    public SimpleTexturedRibbon? Previous { get; private set; }
    public SimpleTexturedRibbon? Next { get; private set; }
    public SimpleRibbonFace[] Faces { get; }
    public FixedVector3[] Points { get; }
    public uint[] Widths { get; }
    public uint[] Colours { get; }

    public SimpleTexturedRibbon(int faces, ref SimpleTexturedRibbon? head)
    {
        if (faces == 0) throw new InvalidOperationException("Zero NumFaces");
        if (faces is < 1 or > 65534) throw new InvalidOperationException("CSimpleTexturedRibbon face count is out of range.");
        FaceCount = faces;
        FacesToDisplay = faces;
        Faces = new SimpleRibbonFace[faces];
        Points = new FixedVector3[faces + 1];
        Widths = new uint[faces + 1];
        Colours = new uint[faces + 1];
        for (int face = 0, vertex = 0; face < faces; face++, vertex += 2)
        {
            Faces[face] = new SimpleRibbonFace
            {
                Code = 0x0A01,
                Param = 32,
                Vertex0 = unchecked((byte)vertex),
                Vertex1 = unchecked((byte)(vertex + 2)),
                Vertex2 = unchecked((byte)(vertex + 1)),
                Vertex3 = unchecked((byte)(vertex + 3)),
                Cross0 = unchecked((byte)face),
                Cross1 = unchecked((byte)(face + 1)),
                Cross2 = unchecked((byte)face),
                Cross3 = unchecked((byte)(face + 1))
            };
        }
        Previous = null;
        Next = head;
        head = this;
        if (Next is not null) Next.Previous = this;
    }

    public void SetTexture(SimpleRibbonTexture texture)
    {
        RequireAlive();
        for (int face = 0; face < Faces.Length; face++)
        {
            SimpleRibbonFace record = Faces[face];
            record.U0 = texture.U0;
            record.V0 = texture.V0;
            record.Clut = texture.Clut;
            record.U1 = texture.U1;
            record.V1 = texture.V1;
            record.Page = texture.Page;
            record.U2 = texture.U2;
            record.V2 = texture.V2;
            record.U3 = texture.U3;
            record.V3 = texture.V3;
            record.TexWindow = texture.TexWindow;
            Faces[face] = record;
        }
    }

    public void SetOpaque()
    {
        RequireAlive();
        for (int face = 0; face < Faces.Length; face++)
        {
            SimpleRibbonFace record = Faces[face];
            record.Code = unchecked((ushort)(record.Code | 0x80));
            Faces[face] = record;
        }
    }

    public void SetRgb(byte red, byte green, byte blue)
    {
        RequireAlive();
        uint packed = unchecked((uint)(red | (green << 8) | (blue << 16)));
        for (int point = 0; point < Colours.Length; point++) Colours[point] = packed;
    }

    public void SetWidth(int width)
    {
        RequireAlive();
        uint stored = unchecked((ushort)width);
        for (int point = 0; point < Widths.Length; point++) Widths[point] = stored;
    }

    /// <summary>CSimpleTexturedRibbon::SetWidthi. The original asserts index &lt; faces+1 and still stores the low 16 bits.</summary>
    public void SetWidthAt(int index, int width)
    {
        RequireAlive();
        if ((uint)index >= (uint)Widths.Length)
            throw new InvalidOperationException("Bad i in call to CSimpleTexturedRibbon::SetWidthi");
        Widths[index] = unchecked((ushort)width);
    }

    public void SetPoint(int index, FixedVector3 position)
    {
        RequirePoint(index);
        Points[index] = position;
    }

    public void SetPointY(int index, int y)
    {
        RequirePoint(index);
        Points[index] = Points[index] with { Y = y };
    }

    public void Delete(ref SimpleTexturedRibbon? head)
    {
        RequireAlive();
        if (Next is not null) Next.Previous = Previous;
        if (Previous is not null) Previous.Next = Next;
        if (ReferenceEquals(head, this)) head = Next;
        Previous = null;
        Next = null;
        Alive = false;
    }

    private void RequirePoint(int index)
    {
        RequireAlive();
        if ((uint)index >= (uint)Points.Length)
            throw new InvalidOperationException("Bad i in call to CSimpleTexturedRibbon point.");
    }

    private void RequireAlive()
    {
        if (!Alive) throw new InvalidOperationException("CSimpleTexturedRibbon was already deleted.");
    }
}
