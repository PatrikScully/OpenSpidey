using System.Text.Json;
using OpenSpidey.Core.Actors.Venom;

internal static class VenomWaterTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(VenomWaterTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.venom-water.json")
            ?? throw new InvalidOperationException("Missing the CVenom::AdjustWaterModel fixture.");
        using JsonDocument document = JsonDocument.Parse(stream);
        int index = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            VenomWaterBody[] bodies = test.GetProperty("bodies").EnumerateArray()
                .Select(body => new VenomWaterBody(body[0].GetInt32(), body[1].GetInt32(), body[2].GetInt32())).ToArray();
            VenomWaterDecision decision = VenomWater.Adjust(test.GetProperty("recovered").GetInt32(), test.GetProperty("base").GetInt32(),
                test.GetProperty("level").GetInt32(), test.GetProperty("region").GetInt32(), test.GetProperty("model").GetInt32(), bodies);
            int[] actual = [decision.Adjusted ? 1 : 0, decision.BodyIndex, decision.BaseY,
                ..bodies.Select((body, bodyIndex) => decision.Adjusted && decision.BodyIndex == bodyIndex ? decision.PositionY : body.PositionY)];
            int[] expected = test.GetProperty("expected").EnumerateArray().Select(value => value.GetInt32()).ToArray();
            assert(actual.SequenceEqual(expected),
                $"PC AdjustWaterModel case {index}: actual=[{string.Join(',', actual)}] expected=[{string.Join(',', expected)}].");
            index++;
        }
        assert(index == 20 && VenomWater.ModelChecksum == 0x26D2DBB7,
            "AdjustWaterModel covers a missed search, the first object-region match, a live handle and 32-bit 18x wrap.");
    }

    public static void VerifyOriginalObjectRegion(IEnumerable<uint?> checksums, Action<bool, string> assert)
    {
        ArgumentNullException.ThrowIfNull(checksums);
        int found = -1, index = 0;
        foreach (uint? checksum in checksums)
        {
            if (checksum == VenomWater.ModelChecksum) { found = index; break; }
            index++;
        }
        assert(found >= 0, "L6A4_O.psx contains the Venom water body model 0x26D2DBB7.");
    }
}
