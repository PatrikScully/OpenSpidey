using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.DocOck;

/// <summary>Source CDocOc (type 308, module "docock", 0x590 bytes): constructor 0x434550 fields and the AI 0x435610 members.</summary>
public sealed class DocOckState(int node, int levelId, int sourceConstructionOrdinal)
{
    public const short Type = 308;
    public const string ModuleName = "docock";
    public const uint LightAddress = 0x549E80;
    public const string ModelName = "docock";
    public const int ArmCount = 4;
    public const int HistoryLength = 30;
    /// <summary>History slot (field_324) the attack states walk back to.</summary>
    public const int RestingHistoryLag = 25;

    public int SourceNode { get; } = node;
    public int LevelId { get; } = levelId;
    public int SourceConstructionOrdinal { get; } = sourceConstructionOrdinal;
    /// <summary>CBody 0xE2.</summary>
    public short Health { get; set; } = 600;
    /// <summary>CBody 0xDC; the hang pose opens the boss to hits with 100.</summary>
    public ushort MinorRadius { get; set; }
    /// <summary>CBody 0x46; 0x10 marks the hang pose, 0x40 death.</summary>
    public uint BodyFlags { get; set; } = 0x216;
    /// <summary>CBaddy 0x218: 1 face history, 2 turn towards history, 4 track field_328, 8 switch flicked, 0x10/0x20/0x40 hit side.</summary>
    public uint CombatFlags { get; set; }
    /// <summary>CBaddy 0x31C.</summary>
    public int AiState { get; set; } = 1;
    /// <summary>CBaddy 0x320 (dumbAssPad).</summary>
    public int AiSubstate { get; set; }
    /// <summary>CBaddy realRegisterArr 0x222..0x22C (CBaddy::SetRegister 0x438DE0, index &lt; 6).</summary>
    public short[] Registers { get; } = new short[6];
    /// <summary>CItem 0x14C.</summary>
    public int AnimationSpeed { get; set; } = 0x10000;
    /// <summary>CBody 0x21E clearance above the ground in whole units.</summary>
    public int Field21E { get; set; } = 100;
    /// <summary>CBody 0xBC ground height from Initialise.</summary>
    public int ShadowY { get; set; }
    public int Field194 { get; set; } = unchecked((int)0xFFFC0000);
    public int Field198 { get; set; } = 0x3FFF;

    /// <summary>0x324: index of the field_334 history entry the boss faces.</summary>
    public int Field324 { get; set; } = RestingHistoryLag;
    /// <summary>0x328: history head when CombatFlags bit 4 is set.</summary>
    public FixedVector3 Field328 { get; set; }
    /// <summary>0x334: thirty-entry player position history, shifted every AI update.</summary>
    public FixedVector3[] PositionHistory { get; } = new FixedVector3[HistoryLength];
    /// <summary>0x49C: on-ceiling camera distance latch.</summary>
    public byte CeilingCameraLatch { get; set; }
    /// <summary>0x49D: the constructor command script is running (state 0x10000).</summary>
    public byte ScriptRunning { get; set; }
    /// <summary>0x4A0: ticks since the last command.</summary>
    public int ScriptClock { get; set; }
    /// <summary>0x4A4: the interpreter is reading new commands.</summary>
    public byte ScriptReading { get; set; }
    /// <summary>0x4A8: byte offset of the next command in the authored constructor script.</summary>
    public int ScriptCursor { get; set; }
    /// <summary>0x4AC command block list.</summary>
    public List<OckCommandBlock> CommandBlocks { get; } = [];
    /// <summary>0x4B0: value of the active type-8 command block.</summary>
    public int Field4B0 { get; set; }
    /// <summary>0x4B4: fast-forward skip node.</summary>
    public int SkipNode { get; set; }
    /// <summary>0x4B8: hang timer; HangAndGetBeaten drops once it reaches 0.</summary>
    public int Field4B8 { get; set; }
    /// <summary>0x4BC: post-hit timer read by Panel_DisplayHealthBar.</summary>
    public int Field4BC { get; set; }
    /// <summary>0x4C0: crawling electrocution timer.</summary>
    public int Field4C0 { get; set; }
    /// <summary>0x4C4: per-animation sound mask, cleared by PlaySingleAnim.</summary>
    public uint SoundFlags { get; set; }
    /// <summary>0x4EC: 1 = waiting for the current switch, 2 = it was re-armed.</summary>
    public int Field4EC { get; set; } = 1;
    /// <summary>0x4F0: ticks since the current switch was armed.</summary>
    public uint Field4F0 { get; set; }
    /// <summary>0x4F4: index of the switch that must be flicked.</summary>
    public int Field4F4 { get; set; }
    /// <summary>0x4F8: mask of switches used this round.</summary>
    public int Field4F8 { get; set; }
    /// <summary>0x4FC: the four type-407 CSwitch bodies from ControlBaddyList.</summary>
    public object?[] Switches { get; } = new object?[4];
    /// <summary>0x50C: position of the single constructor link.</summary>
    public FixedVector3 LinkPosition { get; set; }
    /// <summary>0x518: Bezier parameter step.</summary>
    public int Field518 { get; set; }
    /// <summary>0x520: per-arm tracked point mask (bit 31 = buffer not yet filled).</summary>
    public uint[] ArmMasks { get; } = new uint[ArmCount];
    /// <summary>0x530: per-arm previous positions of the tracked points.</summary>
    public FixedVector3[]?[] ArmBuffers { get; } = new FixedVector3[]?[ArmCount];
    /// <summary>0x540: per-arm mask of tracked points whose sweep touched the player.</summary>
    public uint[] ArmHits { get; } = new uint[ArmCount];
    /// <summary>0x550: fight stage from health (1 &gt; 400, 2 &gt; 200, else 3).</summary>
    public int Stage { get; set; }
    /// <summary>0x554: switches left before the boss can be beaten.</summary>
    public int Field554 { get; set; } = 4;
    /// <summary>0x558: last-switch stagger timer.</summary>
    public int Field558 { get; set; }
    /// <summary>0x55C: ticks spent attacking since the last gloat.</summary>
    public int Field55C { get; set; }
    /// <summary>0x568: completed ZeroArmStandardAttack rounds.</summary>
    public int Field568 { get; set; }
    /// <summary>0x580: the four arm ribbons (19 CSimpleTexturedRibbon points each).</summary>
    public FixedVector3[][] ArmPoints { get; } = [new FixedVector3[19], new FixedVector3[19], new FixedVector3[19], new FixedVector3[19]];
    /// <summary>0x570: the four claw bodies at ribbon point 18.</summary>
    public OckClaw[] Claws { get; } = new OckClaw[ArmCount];
    public bool ArmsBuilt { get; set; }
    public bool IsDead => (BodyFlags & 0x40) != 0;
}

/// <summary>A claw CBody (<see cref="OckClawBodies.ModelChecksum"/>): position and the CalcAim angles from ribbon point 17 to 18.</summary>
public readonly record struct OckClaw(FixedVector3 Position, ActorAngles Angles);
