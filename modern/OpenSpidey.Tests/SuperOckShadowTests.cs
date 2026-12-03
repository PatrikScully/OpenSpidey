using System.Text.Json;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Core.Actors.SuperOck;
using OpenSpidey.Core.Mathematics;

internal static class SuperOckShadowTests
{
    public static void Run(Action<bool, string> assert)
    {
        assert(SuperOckShadow.Floor == 64 && SuperOckShadow.HookParts.SequenceEqual(new ushort[] { 3, 6, 16, 13 }) &&
            SuperOckShadow.Transparency == 0x40 && SuperOckShadow.DepthBias == 32 &&
            SuperOckShadow.TextureSlot == 0 && SuperOckShadow.TextureFrame == 0,
            "Super Ock's footprint uses hooks 3, 6, 16 and 13, a ±64 floor, transparency 64, depth bias 32 and texture 0,0.");
        using Stream stream = typeof(SuperOckShadowTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.superock-shadow.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int index = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            int[] input = test.GetProperty("input").EnumerateArray().Select(value => value.GetInt32()).ToArray();
            JsonElement expected = test.GetProperty("expected");
            FixedVector3 position = new(input[1], input[2], input[3]);
            FixedJointTransform matrix = new((short)input[4], (short)input[5], (short)input[6],
                (short)input[7], (short)input[8], (short)input[9], (short)input[10], (short)input[11], (short)input[12], 0, 0, 0);
            FixedVector3[] hooks = Enumerable.Range(0, 4).Select(part =>
                new FixedVector3(input[13 + part * 3], input[14 + part * 3], input[15 + part * 3])).ToArray();
            FixedVector3[] corners = SuperOckShadow.Corners(position, matrix, input[0], hooks);
            FixedVector3[] reference = expected[4].EnumerateArray().Select(row =>
                new FixedVector3(row[0].GetInt32(), row[1].GetInt32(), row[2].GetInt32())).ToArray();
            assert(expected[0].GetInt32() == 4 && expected[1].GetInt32() == 99 && expected[2].GetUInt32() == 0x340 &&
                expected[3].GetUInt32() == 0x404040 && corners.SequenceEqual(reference),
                $"Actual PC Super Ock shadow case {index}: ±64 floor, unshifted ShadowY, four corners and the existing quad's subtractive stores.");
            index++;
        }
    }
}
