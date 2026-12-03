using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Player;

namespace OpenSpidey.Core.Actors.Scorpion;

/// <summary>Outer Scorpion AI fields composed with the original constructor, damage, motion and inbox owners.</summary>
public sealed class ScorpionBrainState
{
    public ScorpionDamageState Damage { get; }
    public ScorpionState Body => Damage.Body;
    public ThugMessageQueue Messages { get; }
    public uint SignalFlags { get; set; } // Source0x218, independent of procedure0x288 and reaction0x324.
    public int StandingY { get; set; } // 0x29C.
    public int GroundY { get; set; } // 0x2A0.
    public int EnvironmentalTargetSuppressionUpdates { get; set; } // 0xC14.
    public int GloatSuppressionUpdates { get; set; } // 0xC18.
    public int FieldC1CUpdates { get; set; } // One of the five source countdown words; wider role is unproven.
    public byte TailGlowEnabled { get; set; } // 0x480, derived from the previous behavior's reaction bit4.
    public ushort SavedCameraHorizontalDistance { get; set; } // 0x328.
    public ushort SavedCameraVerticalDistance { get; set; } // 0x32A; restored as signed16.
    public int CameraDistancesSaved { get; set; } // 0x32C.
    public int LastFootstepSound { get; set; } // 0x3AC.
    public FixedVector3 PreviousPosition { get; set; } // 0x2FC.
    public FixedVector3 ObstaclePosition { get; set; } // 0x33C, message9 first vector.
    public FixedVector3 ObstacleWaypoint { get; set; } // 0x348, message9 second vector.
    public PlayerKickHandle TrapWeb { get; set; } // 0x104; clearing the pointer preserves its validation word.
    public PlayerKickHandle TugWeb { get; set; } // 0x10C.
    public int TrapWebSegments { get; set; } // 0xBD4, latched trap-web hook count.
    public int TrapStruggleTicks { get; set; } // 0xBD8. Substate1 steps it; substate2 runs the baddy timer.
    public byte CurrentTargetIsPlayer { get; set; } // 0xBDC, set after all behavior and tail work.
    public FixedVector3 ObstacleAxis { get; set; } // 0x354, AvoidObstacle's scaled obstacle direction.
    public FixedVector3 ObstacleSide { get; set; } // 0x360, negated before every AvoidObstacle probe.
    public int LastWindUpQuip { get; set; } // 0xBE4.
    public int LastEnvironmentQuip { get; set; } // 0xBE8.
    public byte DeathPulseSent { get; set; } // CBaddy0x211, set once by4048B0.
    public FixedVector3 ChargeTarget { get; set; } // 0x36C.
    public FixedVector3 ChargeStart { get; set; } // 0x378.
    public int ChargeIndex { get; set; } // 0x384, row of the PC0x552108 charge table.
    public int EnvironmentAttackIndex { get; set; } // 0x3A4, row of the three-entry environmental swing table.
    public ScorpionEnvironmentStrike[] EnvironmentStrikes { get; } = [new(), new(), new(), new(), new()]; // 0x3B0, five 12-byte slots.
    public int ChargeAttempts { get; set; } // 0x3A8.
    public uint BreakWallChecksum { get; set; } // 0xBFC.
    public int LaserSweep { get; set; } // 0x388. Case 3 consumes the value, then stores it plus one.
    public FixedVector3 LaserBase { get; set; } // 0x38C.
    public FixedVector3 LaserStep { get; set; } // 0x398.
    public PlayerKickHandle LaserEffect { get; set; } // 0x3F0. Clearing the pointer preserves its validation word.

    public ScorpionBrainState(ScorpionDamageState damage, ThugMessageQueue messages)
    {
        ArgumentNullException.ThrowIfNull(damage);
        ArgumentNullException.ThrowIfNull(messages);
        Damage = damage;
        Messages = messages;
    }
}

/// <summary>One environmental strike slot: weak handle at +0 and status dword at +8. Status 666 terminates the list.</summary>
public sealed class ScorpionEnvironmentStrike
{
    public PlayerKickHandle Target { get; set; }
    public int Status { get; set; }
}
