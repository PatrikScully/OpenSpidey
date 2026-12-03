using OpenSpidey.Core.Effects;

namespace OpenSpidey.Core.Actors.Carnage;

/// <summary>
/// CreateSonicBubbleVertexWobbler (0x41B9B0). One CVertexWobble on the object-region model
/// Spool_GetModel(0xE9DD4877) returns, vertices 0..36, amplitude 20+Rnd(15), phase speed 300+Rnd(300),
/// phase Rnd(600). Move (0x43BB30) writes those SModel vertices. The vtable at 0x53B7E0 is only the
/// destructor and Move; the bubble body draws the mutated model, and CVertexWobble has no Display.
/// </summary>
public static class SonicBubbleVertexWobble
{
    public const int VertexCount = 37;
    public const int AmplitudeBase = 20;
    public const int AmplitudeRange = 15;
    public const int PhaseSpeedBase = 300;
    public const int PhaseSpeedRange = 300;

    /// <summary>The bytes stored at 0x41B9CB through the qmemcpy of 0x20..0x24.</summary>
    public static ReadOnlySpan<byte> Indices => indices;

    private static readonly byte[] indices = CreateIndices();

    public static VertexWobbleState Create(VertexWobbleModel model, Func<int, int> random)
    {
        ArgumentNullException.ThrowIfNull(model);
        if (model.Count < VertexCount)
            throw new ArgumentException($"CVertexWobble indexes vertices 0..{VertexCount - 1}.", nameof(model));
        return new VertexWobbleState(model, indices, AmplitudeBase, AmplitudeRange, PhaseSpeedBase, PhaseSpeedRange, random);
    }

    private static byte[] CreateIndices()
    {
        var values = new byte[VertexCount];
        for (int index = 0; index < values.Length; index++) values[index] = (byte)index;
        return values;
    }
}
