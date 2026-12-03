using System.Text.Json;
using OpenSpidey.Core.Actors.Carnage;
using OpenSpidey.Core.Effects;

internal static class SonicBubbleWobbleTests
{
    public static void Run(Action<bool, string> assert)
    {
        assert(SonicBubbleVertexWobble.VertexCount == 37 && SonicBubbleVertexWobble.AmplitudeBase == 20 &&
            SonicBubbleVertexWobble.AmplitudeRange == 15 && SonicBubbleVertexWobble.PhaseSpeedBase == 300 &&
            SonicBubbleVertexWobble.PhaseSpeedRange == 300 &&
            SonicBubbleVertexWobble.Indices.ToArray().SequenceEqual(Enumerable.Range(0, 37).Select(index => (byte)index)),
            "CreateSonicBubbleVertexWobbler uses vertices 0..36 with amplitude 20+Rnd(15), phase speed 300+Rnd(300) and phase Rnd(600).");
        using Stream stream = typeof(SonicBubbleWobbleTests).Assembly.GetManifestResourceStream(
            "OpenSpidey.Tests.Fixtures.carnage-sonic-bubble-wobble.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int index = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            int[] input = Words(test.GetProperty("input"));
            int count = input[0];
            uint seed = unchecked((uint)input[1]);
            int frames = input[2];
            var source = new List<(short X, short Y, short Z)>(count);
            for (int vertex = 0; vertex < count; vertex++)
            {
                int offset = 3 + vertex * 3;
                source.Add(((short)input[offset], (short)input[offset + 1], (short)input[offset + 2]));
            }
            int Random(int bound)
            {
                seed = unchecked(seed * 1664525u + 1013904223u);
                return bound == 0 ? 0 : (int)(seed % (uint)bound);
            }
            var model = new VertexWobbleModel(source);
            VertexWobbleState state = SonicBubbleVertexWobble.Create(model, Random);
            JsonElement expected = test.GetProperty("expected");
            AssertSnapshot(assert, index, "constructor", state, model, expected[0], expected[1]);
            JsonElement moves = expected[2];
            assert(moves.GetArrayLength() == frames, $"Sonic bubble case {index}: Move frame count.");
            for (int frame = 0; frame < frames; frame++)
            {
                state.Move();
                AssertVerts(assert, index, $"move{frame}", model, moves[frame]);
            }
            index++;
        }
        assert(index == 6, "Actual PC sonic-bubble CVertexWobble fixture keeps the six L8A5_O seeds.");
    }

    private static void AssertSnapshot(Action<bool, string> assert, int index, string label, VertexWobbleState state,
        VertexWobbleModel model, JsonElement entryBlock, JsonElement verts)
    {
        int[] header = [state.CentreX, state.CentreY, state.CentreZ, state.Entries.Count];
        int[] expectedHeader = Words(entryBlock).Take(4).ToArray();
        assert(header.SequenceEqual(expectedHeader),
            $"Sonic bubble case {index} {label} centre/count actual=[{string.Join(',', header)}] expected=[{string.Join(',', expectedHeader)}].");
        JsonElement entries = entryBlock[4];
        assert(entries.GetArrayLength() == state.Entries.Count, $"Sonic bubble case {index} {label} entry count.");
        for (int entryIndex = 0; entryIndex < state.Entries.Count; entryIndex++)
        {
            VertexWobbleEntry entry = state.Entries[entryIndex];
            int[] actual = [entry.Vx, entry.Vy, entry.Vz, entry.Dx, entry.Dy, entry.Dz, entry.VertexIndex, entry.Distance,
                entry.Amplitude, entry.PhaseSpeed, entry.Phase];
            int[] expected = Words(entries[entryIndex]);
            assert(actual.SequenceEqual(expected),
                $"Sonic bubble case {index} {label} entry{entryIndex} actual=[{string.Join(',', actual)}] expected=[{string.Join(',', expected)}].");
        }
        AssertVerts(assert, index, label, model, verts);
    }

    private static void AssertVerts(Action<bool, string> assert, int index, string label, VertexWobbleModel model, JsonElement verts)
    {
        assert(verts.GetArrayLength() == model.Count, $"Sonic bubble case {index} {label} vertex count.");
        for (int vertex = 0; vertex < model.Count; vertex++)
        {
            (short x, short y, short z) = model[vertex];
            int[] actual = [x, y, z];
            int[] expected = Words(verts[vertex]);
            assert(actual.SequenceEqual(expected),
                $"Sonic bubble case {index} {label} vertex{vertex} actual=[{string.Join(',', actual)}] expected=[{string.Join(',', expected)}].");
        }
    }

    private static int[] Words(JsonElement element) => element.ValueKind == JsonValueKind.Array
        ? element.EnumerateArray().SelectMany(value => value.ValueKind == JsonValueKind.Array ? Words(value)
            : [checked((int)value.GetInt64())]).ToArray()
        : throw new InvalidDataException("Fixture words require a JSON array.");
}
