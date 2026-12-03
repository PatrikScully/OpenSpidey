using System.Buffers.Binary;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Missions;

namespace OpenSpidey.Core.Actors.Choppers;

/// <summary>CChopper fields for the machine-gun command and the flight AI that consumes it.</summary>
public sealed class ChopperMachineGunOrder
{
    /// <summary>CChopper::field_330. The approach compares and steers this point, not the body origin.</summary>
    public FixedVector3 FlightPosition { get; set; }

    /// <summary>CChopper::field_33C. Unrecognized waypoint kinds leave the previous value.</summary>
    public FixedVector3 AimPoint { get; set; }

    /// <summary>CChopper::field_348. AI state 0 stores 45 here; the gun leaf only reads it.</summary>
    public int Speed { get; set; }

    /// <summary>CItem::mVel at +0x60. The approach overwrites it; physics consumes it on the next tick.</summary>
    public FixedVector3 Velocity { get; set; }

    /// <summary>CItem::mAngVel.vy at +0x8A. Rates at or under 32 scale the approach; faster spin holds still.</summary>
    public short AngularVelocityY { get; set; }

    /// <summary>CBaddy::realRegisterArr. The command stores only element 0, as a 16-bit write.</summary>
    public short[] Registers { get; } = new short[6];

    /// <summary>CBaddy::field_31C.bothFlags.</summary>
    public int AiState { get; set; }

    /// <summary>CBaddy::dumbAssPad. State 4 switches on the whole dword.</summary>
    public int AiSubstate { get; set; }

    /// <summary>CChopper::field_374. SetHeightMode stores the mode and returns.</summary>
    public int HeightMode { get; set; }

    /// <summary>CChopper::field_384. 2 is the waypoint-gun mode Shoot consumes.</summary>
    public int ShootingMode { get; set; }

    /// <summary>CChopper::field_3A8. Cleared when shooting mode is 0, otherwise the current shot aim.</summary>
    public FixedVector3 GunAim { get; set; }

    /// <summary>CChopper::field_3B8. The point Shoot passes to the bullet.</summary>
    public FixedVector3 ShotAim { get; set; }

    /// <summary>CChopper::field_3C4. Any non-zero byte arms one lerp step, which then clears it.</summary>
    public byte LerpArmed { get; set; }
}

/// <summary>
/// CChopper::FireMachineGunAtWaypoint (0x425B20) arms AI state 4.
/// CChopper::FireMachineGunAtWaypointV (0x426B30) is that state: approach, then walk type-1002 links.
/// Bullets are spawned by CChopper::Shoot (0x426740) once this leaf sets shooting mode 2.
/// </summary>
public static class ChopperMachineGun
{
    public const int FiringState = 4;
    public const int InitialFlightSpeed = 45;
    public const ushort GunLoopSound = 0x8008;
    private const int ApproachFriction = 3;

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

    /// <summary>One call of FireMachineGunAtWaypointV. MarkAIProcList(0, 256, 0) is a no-op without AI procedures.</summary>
    public static void Step(ChopperMachineGunOrder order, TriggerFile triggers, Action<int> sendPulse)
    {
        ArgumentNullException.ThrowIfNull(order);
        ArgumentNullException.ThrowIfNull(triggers);
        ArgumentNullException.ThrowIfNull(sendPulse);
        switch (order.AiSubstate)
        {
            case 0:
                order.HeightMode = 4;
                order.AiSubstate++;
                goto case 1;
            case 1:
                if (ApproximateDistance(order.FlightPosition, order.AimPoint) < unchecked((uint)(order.Speed * 2)))
                {
                    order.HeightMode = 5;
                    order.LerpArmed = 1;
                    order.AiSubstate++;
                }
                else
                {
                    AimAngles aim = FixedAim.Calculate(order.FlightPosition, order.AimPoint);
                    int spin = order.AngularVelocityY;
                    int magnitude = spin < 0 ? unchecked(-spin) : spin;
                    int rate = magnitude <= 32 ? unchecked(order.Speed * (32 - magnitude)) / 32 : 0;
                    order.Velocity = FixedAim.Velocity(rate, aim);
                }
                break;
            case 2:
                if (!TryAcquireTarget(order, triggers, sendPulse))
                {
                    order.ShootingMode = 0;
                    order.AiState = 1;
                    order.AiSubstate = 0;
                    break;
                }
                order.ShootingMode = 2;
                order.AiSubstate++;
                goto case 3;
            case 3:
                if (order.LerpArmed != 0)
                {
                    order.LerpArmed = 0;
                    if (TryReadPosition(triggers, order.Registers[0], out FixedVector3 start)) order.ShotAim = start;
                    _ = TryReadPosition(triggers, order.Registers[1], out FixedVector3 target);
                    int counter = order.Registers[2];
                    order.ShotAim += (target - order.ShotAim) * counter / 4;
                    order.GunAim = order.ShotAim;
                    int next = unchecked(counter + 1);
                    if (next == 4)
                    {
                        order.Registers[0] = order.Registers[1];
                        order.AiSubstate--;
                    }
                    else order.Registers[2] = unchecked((short)next);
                }
                break;
        }
    }

    /// <summary>
    /// The DoChopperPhysics substeps that run before state 4: friction 3 from the chopper constructor, then KillSmall,
    /// then field_330 += mVel. Acceleration is zero. One AI call still follows, however many substeps elapsed.
    /// </summary>
    public static void IntegrateApproach(ChopperMachineGunOrder order, int elapsedTicks)
    {
        ArgumentNullException.ThrowIfNull(order);
        if (elapsedTicks < 0) throw new ArgumentOutOfRangeException(nameof(elapsedTicks));
        for (int tick = 0; tick < elapsedTicks; tick++)
        {
            order.Velocity = new(
                unchecked(order.Velocity.X - (order.Velocity.X >> ApproachFriction)),
                unchecked(order.Velocity.Y - (order.Velocity.Y >> ApproachFriction)),
                unchecked(order.Velocity.Z - (order.Velocity.Z >> ApproachFriction)));
            order.Velocity = new(
                order.Velocity.X >= -2048 && order.Velocity.X <= 2048 ? 0 : order.Velocity.X,
                order.Velocity.Y >= -2048 && order.Velocity.Y <= 2048 ? 0 : order.Velocity.Y,
                order.Velocity.Z >= -2048 && order.Velocity.Z <= 2048 ? 0 : order.Velocity.Z);
            order.FlightPosition += order.Velocity;
        }
    }

    /// <summary>
    /// CChopper::AI's prefix for this weapon, then Shoot mode 2. Returns the pre-step shot aim when a bullet is due.
    /// Shooting mode 0 clears the gun aim. The looping shot sound starts on the frame mode is already non-zero.
    /// </summary>
    public static bool PrepareShot(ChopperMachineGunOrder order, int attackClock, out FixedVector3 aim)
    {
        ArgumentNullException.ThrowIfNull(order);
        aim = order.ShotAim;
        if (order.ShootingMode == 0)
        {
            order.GunAim = default;
            return false;
        }
        if (order.ShootingMode != 2 || (attackClock & 3) != 0) return false;
        order.LerpArmed = 1;
        return true;
    }

    private static bool TryAcquireTarget(ChopperMachineGunOrder order, TriggerFile triggers, Action<int> sendPulse)
    {
        IReadOnlyList<ushort> links = Links(triggers, order.Registers[0]);
        int found = 0;
        foreach (ushort link in links)
        {
            if (found != 0 || Kind(Require(triggers, link)) != 1002) sendPulse(link);
            else found = link;
        }
        if (found == 0) return false;
        order.Registers[1] = unchecked((short)found);
        order.Registers[2] = 0;
        return true;
    }

    private static IReadOnlyList<ushort> Links(TriggerFile triggers, int node) =>
        MissionRuntime.ReadLinks(Require(triggers, node));

    private static bool TryReadPosition(TriggerFile triggers, int node, out FixedVector3 position)
    {
        TriggerNode trigger = Require(triggers, node);
        if (!TriggerPlacement.IsSupported(trigger.TypeCode))
        {
            position = default;
            return false;
        }
        TriggerPosition read = TriggerPlacement.Read(trigger).Position;
        position = new FixedVector3(read.X, read.Y, read.Z) << 12;
        return true;
    }

    private static TriggerNode Require(TriggerFile triggers, int node)
    {
        if ((uint)node >= (uint)triggers.Nodes.Count || triggers.Nodes[node].Id != (ushort)node)
            throw new InvalidDataException($"Chopper machine gun references missing node {node}.");
        return triggers.Nodes[node];
    }

    private static ushort Kind(TriggerNode node)
    {
        if (node.Data.Length < 2) throw new InvalidDataException($"Node {node.Id}: machine-gun link has no kind.");
        return BinaryPrimitives.ReadUInt16LittleEndian(node.Data.Span);
    }

    private static uint ApproximateDistance(FixedVector3 first, FixedVector3 second)
    {
        int largest = Abs(unchecked(first.X - second.X));
        int middle = Abs(unchecked(first.Y - second.Y));
        int smallest = Abs(unchecked(first.Z - second.Z));
        if (largest < middle) (largest, middle) = (middle, largest);
        if (middle < smallest) (middle, smallest) = (smallest, middle);
        if (largest < middle) (largest, middle) = (middle, largest);
        return unchecked((uint)((largest + (middle >> 1) + (smallest >> 2)) >> 12));
    }

    private static int Abs(int value) => value < 0 ? unchecked(-value) : value;
}
