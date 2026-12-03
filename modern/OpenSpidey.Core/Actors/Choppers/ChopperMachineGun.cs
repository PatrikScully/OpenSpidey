using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Choppers;

/// <summary>CChopper fields written by FireMachineGunAtWaypoint before AI state 4 runs.</summary>
public sealed class ChopperMachineGunOrder
{
    /// <summary>CChopper::field_33C. Unrecognized waypoint kinds leave the previous value.</summary>
    public FixedVector3 AimPoint { get; set; }

    /// <summary>CBaddy::realRegisterArr. The command stores only element 0, as a 16-bit write.</summary>
    public short[] Registers { get; } = new short[6];

    /// <summary>CBaddy::field_31C.bothFlags.</summary>
    public int AiState { get; set; }

    /// <summary>CBaddy::dumbAssPad.</summary>
    public int AiSubstate { get; set; }
}

/// <summary>CChopper::FireMachineGunAtWaypoint (0x425B20). Shot spawning is the later AI state, not this call.</summary>
public static class ChopperMachineGun
{
    public const int FiringState = 4;

    public static void FireAtWaypoint(ChopperMachineGunOrder order, TriggerFile triggers, uint waypoint, uint count)
    {
        ArgumentNullException.ThrowIfNull(order);
        ArgumentNullException.ThrowIfNull(triggers);
        if (waypoint >= (uint)triggers.Nodes.Count || triggers.Nodes[(int)waypoint].Id != waypoint)
            throw new InvalidDataException($"Chopper machine gun references missing node {waypoint}.");
        TriggerNode node = triggers.Nodes[(int)waypoint];
        if (TriggerPlacement.IsSupported(node.TypeCode))
        {
            TriggerPosition position = TriggerPlacement.Read(node).Position;
            order.AimPoint = new FixedVector3(position.X, position.Y, position.Z) << 12;
        }

        order.Registers[0] = unchecked((short)count);
        order.AiState = FiringState;
        order.AiSubstate = 0;
    }
}
