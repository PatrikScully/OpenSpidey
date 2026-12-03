using System.Text.Json;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors.Choppers;
using OpenSpidey.Core.Mathematics;

internal static class ChopperMachineGunFlightTests
{
    private static readonly string[] Names =
    [
        "approach-far", "arrive-on-entry", "spin-zero", "spin-half", "spin-at-limit", "spin-over-limit",
        "spin-negative-limit", "spin-past-negative-limit", "negative-speed-arrives", "zero-speed-holds",
        "no-target", "empty-links", "zero-index-target-is-missed", "acquire-and-lerp", "capture-later-link",
        "lerp-already-clear", "lerp-zero", "lerp-one", "lerp-two", "lerp-complete", "lerp-negative", "unknown-substate"
    ];

    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(ChopperMachineGunFlightTests).Assembly.GetManifestResourceStream(
            "OpenSpidey.Tests.Fixtures.chopper-machine-gun-flight.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        var seen = new List<string>();
        foreach (JsonElement fixture in document.RootElement.EnumerateArray())
        {
            string name = fixture.GetProperty("name").GetString()!;
            ChopperMachineGunOrder order = Order(fixture.GetProperty("prior"));
            var pulses = new List<int>();
            ChopperMachineGun.Step(order, File(fixture), pulses.Add);
            int[] expected = fixture.GetProperty("expected").EnumerateArray().Select(value => value.GetInt32()).ToArray();
            int[] actual = Snapshot(order);
            assert(actual.SequenceEqual(expected),
                $"PC FireMachineGunAtWaypointV {name} matches flight, aim, speed, velocity, spin, registers, state and the shot aim. actual[{string.Join(',', actual)}]");
            int[] wantedPulses = fixture.GetProperty("pulses").EnumerateArray().Select(value => value.GetInt32()).ToArray();
            assert(pulses.SequenceEqual(wantedPulses),
                $"PC FireMachineGunAtWaypointV {name} pulses every link except the first live type-1002 target.");
            seen.Add(name);
        }
        assert(seen.SequenceEqual(Names), "The flight fixture covers approach, arrival, spin, missed node 0, link capture and the four-step aim lerp.");

        var missing = new ChopperMachineGunOrder { AiState = 4, AiSubstate = 2, Speed = 45 };
        missing.Registers[0] = 0;
        missing.Registers[1] = 4;
        bool rejected = false;
        try { ChopperMachineGun.Step(missing, new TriggerFile([]), _ => { }); }
        catch (InvalidDataException) { rejected = true; }
        assert(rejected && missing.AiState == 4 && missing.AiSubstate == 2 && missing.Registers[1] == 4 && missing.ShootingMode == 0,
            "A missing machine-gun link node faults before the flight state commits.");

        var moving = new ChopperMachineGunOrder { FlightPosition = new(10, 20, 30), Velocity = new(32, -16, 4096) };
        ChopperMachineGun.IntegrateApproach(moving, 1);
        assert(moving.Velocity == new FixedVector3(0, 0, 3584) && moving.FlightPosition == new FixedVector3(10, 20, 3614),
            "Approach friction 3 and KillSmall run before field_330 consumes the surviving velocity.");

        var quiet = new ChopperMachineGunOrder { ShootingMode = 0, GunAim = new(1, 2, 3), ShotAim = new(4, 5, 6), LerpArmed = 1 };
        assert(!ChopperMachineGun.PrepareShot(quiet, 0, out _) && quiet.GunAim == default && quiet.LerpArmed == 1,
            "AI clears the gun aim on a frame whose shooting mode is still zero.");
        var gated = new ChopperMachineGunOrder { ShootingMode = 2, GunAim = new(1, 2, 3), ShotAim = new(4, 5, 6) };
        assert(!ChopperMachineGun.PrepareShot(gated, 1, out _) && gated.LerpArmed == 0 && gated.GunAim == new FixedVector3(1, 2, 3),
            "Shoot mode 2 waits while the attack clock is not a multiple of four.");
        assert(ChopperMachineGun.PrepareShot(gated, 4, out FixedVector3 aim) && aim == new FixedVector3(4, 5, 6) && gated.LerpArmed == 1,
            "Shoot mode 2 arms the next lerp with the aim captured before the state step.");
    }

    private static ChopperMachineGunOrder Order(JsonElement prior)
    {
        int Value(int index) => prior[index].GetInt32();
        var order = new ChopperMachineGunOrder
        {
            FlightPosition = new(Value(0), Value(1), Value(2)),
            AimPoint = new(Value(3), Value(4), Value(5)),
            Speed = Value(6),
            Velocity = new(Value(7), Value(8), Value(9)),
            AngularVelocityY = (short)Value(10),
            AiState = Value(17),
            AiSubstate = Value(18),
            HeightMode = Value(19),
            ShootingMode = Value(20),
            GunAim = new(Value(21), Value(22), Value(23)),
            ShotAim = new(Value(24), Value(25), Value(26)),
            LerpArmed = (byte)Value(27)
        };
        for (int register = 0; register < 6; register++) order.Registers[register] = (short)Value(11 + register);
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
        order.FlightPosition.X, order.FlightPosition.Y, order.FlightPosition.Z,
        order.AimPoint.X, order.AimPoint.Y, order.AimPoint.Z,
        order.Speed,
        order.Velocity.X, order.Velocity.Y, order.Velocity.Z,
        order.AngularVelocityY,
        order.Registers[0], order.Registers[1], order.Registers[2], order.Registers[3], order.Registers[4], order.Registers[5],
        order.AiState, order.AiSubstate, order.HeightMode, order.ShootingMode,
        order.GunAim.X, order.GunAim.Y, order.GunAim.Z,
        order.ShotAim.X, order.ShotAim.Y, order.ShotAim.Z,
        order.LerpArmed
    ];
}
