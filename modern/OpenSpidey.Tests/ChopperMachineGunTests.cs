using System.Text.Json;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors.Choppers;
using OpenSpidey.Core.Mathematics;

internal static class ChopperMachineGunTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(ChopperMachineGunTests).Assembly.GetManifestResourceStream(
            "OpenSpidey.Tests.Fixtures.chopper-machine-gun.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int index = 0;
        foreach (JsonElement fixture in document.RootElement.EnumerateArray())
        {
            ChopperMachineGunOrder order = Order(fixture.GetProperty("prior"));
            ChopperMachineGun.FireAtWaypoint(order, File(fixture), fixture.GetProperty("waypoint").GetUInt32(),
                fixture.GetProperty("count").GetUInt32());
            int[] expected = fixture.GetProperty("expected").EnumerateArray().Select(value => value.GetInt32()).ToArray();
            assert(Snapshot(order).SequenceEqual(expected),
                $"PC FireMachineGunAtWaypoint case {index} matches field_33C, the low 16 bits of the count, the untouched neighbor registers, AI state 4 and substate 0.");
            index++;
        }
        assert(index == 10, "The machine-gun fixture covers aligned, misaligned, unrecognized and wide-count calls.");

        var missing = new ChopperMachineGunOrder { AimPoint = new(4, 5, 6), AiState = 2, AiSubstate = 3 };
        missing.Registers[0] = 11;
        missing.Registers[1] = 12;
        bool rejected = false;
        try { ChopperMachineGun.FireAtWaypoint(missing, new TriggerFile([]), 0, 9); }
        catch (InvalidDataException) { rejected = true; }
        assert(rejected && missing.AimPoint == new FixedVector3(4, 5, 6) && missing.Registers[0] == 11 &&
            missing.Registers[1] == 12 && missing.AiState == 2 && missing.AiSubstate == 3,
            "A missing machine-gun waypoint faults inside position lookup, before the register and AI stores.");

        var truncated = new ChopperMachineGunOrder { AimPoint = new(4, 5, 6), AiState = 2, AiSubstate = 3 };
        truncated.Registers[0] = 11;
        truncated.Registers[1] = 12;
        var shortNode = new TriggerNode(0, 3, 100, new byte[] { 3, 0, 0, 0 });
        bool truncatedRejected = false;
        try { ChopperMachineGun.FireAtWaypoint(truncated, new TriggerFile([shortNode]), 0, 9); }
        catch (InvalidDataException) { truncatedRejected = true; }
        assert(truncatedRejected && truncated.AimPoint == new FixedVector3(4, 5, 6) && truncated.Registers[0] == 11 &&
            truncated.AiState == 2 && truncated.AiSubstate == 3,
            "A truncated supported waypoint fails before the machine-gun command commits its stores.");
    }

    private static ChopperMachineGunOrder Order(JsonElement prior)
    {
        int Value(int index) => prior[index].GetInt32();
        var order = new ChopperMachineGunOrder
        {
            AimPoint = new(Value(0), Value(1), Value(2)),
            AiState = Value(6),
            AiSubstate = Value(7)
        };
        order.Registers[0] = (short)Value(3);
        order.Registers[1] = (short)Value(4);
        order.Registers[2] = (short)Value(5);
        return order;
    }

    private static TriggerFile File(JsonElement fixture)
    {
        var nodes = new List<TriggerNode>();
        foreach (JsonElement node in fixture.GetProperty("nodes").EnumerateArray())
        {
            byte[] data = node.GetProperty("data").EnumerateArray().Select(value => (byte)value.GetInt32()).ToArray();
            nodes.Add(new((ushort)nodes.Count, (ushort)node.GetProperty("type").GetInt32(), node.GetProperty("offset").GetInt32(), data));
        }
        return new(nodes);
    }

    private static int[] Snapshot(ChopperMachineGunOrder order) =>
    [
        order.AimPoint.X, order.AimPoint.Y, order.AimPoint.Z,
        order.Registers[0], order.Registers[1], order.Registers[2],
        order.AiState, order.AiSubstate
    ];
}
