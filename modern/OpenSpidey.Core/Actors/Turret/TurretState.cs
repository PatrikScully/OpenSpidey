using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Turret;

/// <summary>Source CTurret (type 325, module "turret") constructor fields at 0x4E4780.</summary>
public sealed class TurretState(int node, int levelId, int sourceConstructionOrdinal)
{
    public const short Type = 325;
    public const string ModuleName = "turret";
    public const uint HooksPacketAddress = 0x55984C;
    /// <summary>CSuper::ApplyPose packet of CTurret::AI and PointAtTarget: part1 under part0.</summary>
    public const uint PosePacketAddress = 0x559870;

    public int SourceNode { get; } = node;
    public int LevelId { get; } = levelId;
    public int SourceConstructionOrdinal { get; } = sourceConstructionOrdinal;
    /// <summary>0xE2.</summary>
    public short Health { get; set; } = 10;
    /// <summary>0xDC.</summary>
    public ushort MinorRadius { get; set; } = 0x80;
    /// <summary>CBody 0x46.</summary>
    public uint BodyFlags { get; set; } = 0x216;
    /// <summary>CBaddy 0x2A8.</summary>
    public uint CombatFlags { get; set; }
    public int ScriptCursorOffset { get; set; }
    public int Field20C { get; set; } = 1;
    /// <summary>0x20D: the first AI frame sets item flag 4 and runs clip0.</summary>
    public bool AnimationStarted { get; set; }
    /// <summary>0x210 / 0x214, the CBaddy input-signal count and snapshot.</summary>
    public byte PulsesReceived { get; set; }
    public ushort SignalSnapshot { get; set; }
    /// <summary>CBaddy 0x218: 0x10 aims at the 0x378 body, 0x4 at the 0x344 point.</summary>
    public uint TargetFlags { get; set; }
    /// <summary>0x31C pattern and 0x320 subpattern.</summary>
    public int Pattern { get; set; }
    public int Subpattern { get; set; }
    /// <summary>0x222, the subpattern timer.</summary>
    public short Counter { get; set; }
    /// <summary>0x224, bursts fired in the current salvo.</summary>
    public short BurstIndex { get; set; }
    /// <summary>0x324 sweep start and 0x330 per-tick sweep step.</summary>
    public FixedVector3 SweepStart { get; set; }
    public FixedVector3 SweepStep { get; set; }
    /// <summary>0x33C, laser on.</summary>
    public bool LaserOn { get; set; }
    /// <summary>0x340, the looping 0x81C3 sound handle.</summary>
    public uint LaserSound { get; set; }
    /// <summary>0x344.</summary>
    public FixedVector3 AimPoint { get; set; }
    /// <summary>0x378, the body the turret tracks (the player).</summary>
    public object? Target { get; set; }
    /// <summary>0x35C head angles, 0x362 head angular velocity, 0x368 head angular acceleration.</summary>
    public ActorAngles HeadAngles { get; set; }
    public ActorAngles HeadVelocity { get; set; }
    public ActorAngles HeadAcceleration { get; set; }
    public bool IsDead => (BodyFlags & 0x40) != 0;
}
