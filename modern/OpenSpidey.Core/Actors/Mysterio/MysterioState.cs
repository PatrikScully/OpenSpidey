using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Mysterio;

/// <summary>Source CMysterio (type 311, module "mysterio") fields, named by their 0x3D0-byte object offsets.</summary>
public sealed class MysterioState(int node, int levelId, int sourceConstructionOrdinal)
{
    public const short Type = 311;
    public const string ModuleName = "mysterio";
    public const uint LightAddress = 0x54E0F0;
    public const string ModelName = "mysterio";
    public const int SoftSpotSlots = 11;
    public const int EyeSoftSpotFirst = 8;

    public int SourceNode { get; } = node;
    public int LevelId { get; } = levelId;
    public int SourceConstructionOrdinal { get; } = sourceConstructionOrdinal;
    public short Health { get; set; } = 10000;
    public ushort MinorRadius { get; set; }
    public uint BodyFlags { get; set; } = 0x216;
    public uint BehaviorFlags { get; set; } = 0x10200;
    /// <summary>CBody 0x28/0x2A/0x2C render scale, shrunk by DieMyst.</summary>
    public short ScaleX { get; set; } = 4096;
    public short ScaleY { get; set; } = 4096;
    public short ScaleZ { get; set; } = 4096;
    /// <summary>CBaddy 0x1F8: kick/swipe hook part, laser side sign and grab snap latch.</summary>
    public int Field1F8 { get; set; }
    /// <summary>CBaddy 0x218: 1 boss camera, 2 attack armed, 4 second phase, 8 impact done, 0x10 summon due, 0x40 dying.</summary>
    public uint Flags218 { get; set; }
    /// <summary>CBaddy 0x308: DieMyst ground height.</summary>
    public int DeathGroundY { get; set; }
    public int AiState { get; set; }
    public int AiSubstate { get; set; }
    /// <summary>0x324 CMysterioHeadGlow, deleted by DieMyst.</summary>
    public bool HasHeadGlow { get; set; } = true;
    /// <summary>0x328 wounded-icon timer read by Panel_DisplayHealthBar.</summary>
    public int Field328 { get; set; }
    /// <summary>0x32C..0x354 CSoftSpot pointers: first-phase slots by link order, then the three eye slots.</summary>
    public MysterioSoftSpotState?[] SoftSpots { get; } = new MysterioSoftSpotState?[SoftSpotSlots];
    /// <summary>0x358 summed soft-spot health.</summary>
    public int SoftSpotHealth { get; set; }
    /// <summary>0x35C post-kill window for the soft-spot taunts.</summary>
    public int Field35C { get; set; }
    /// <summary>0x370 played taunt mask (only bit 12 is ever set).</summary>
    public int XaPlayedMask { get; set; }
    /// <summary>0x374 delay before an attack is armed (flag 2).</summary>
    public int AttackDelay { get; set; } = 10;
    /// <summary>0x378 player height band 0..3; 666 once an attack consumed it.</summary>
    public int PlayerLevel { get; set; } = 2;
    /// <summary>0x37C/0x388 MonitorAttack hook sample and its attack-clock stamp.</summary>
    public FixedVector3 PreviousHook { get; set; }
    public int PreviousHookClock { get; set; }
    /// <summary>0x38C summon timer.</summary>
    public int SummonTimer { get; set; }
    /// <summary>0x390 set to 150 by every landed attack; nothing in CMysterio reads it back.</summary>
    public int Field390 { get; set; }
    /// <summary>0x394 FireBoobies retarget timer.</summary>
    public int LaserTimer { get; set; }
    /// <summary>0x398 idle taunt timer, 0x39C XA cooldown, 0x3A0/0x3A4 delayed response timer and kind.</summary>
    public int XaIdleTimer { get; set; } = 1200;
    public int XaCooldown { get; set; }
    public int XaResponseTimer { get; set; }
    public int XaResponseKind { get; set; }
    /// <summary>0x3A8 link type12 node pulsed after death.</summary>
    public int DeathPulseNode { get; set; }
    /// <summary>0x3AC..0x3B4 link types 9..11 eye soft-spot nodes.</summary>
    public int[] EyeNodes { get; } = new int[3];
    /// <summary>0x3B8 looping laser SFX handle.</summary>
    public int LaserSound { get; set; }
    /// <summary>0x3BC last grab taunt and 0x3C0 taunt alternation.</summary>
    public int GrabTaunt { get; set; }
    public int TauntAlternate { get; set; }
    /// <summary>0x3C4 DieMyst start height.</summary>
    public int DeathStartY { get; set; }
    /// <summary>0x3C8 saved CPlayer 0x194 flags; 0x3CC non-null while CPlayer 0x554 runs SpideyAI_ThrownByMysterio.</summary>
    public int SavedPlayerFlags { get; set; }
    public bool PlayerAiReplaced { get; set; }
    public bool IsDead => (BodyFlags & 0x40) != 0;
}

/// <summary>Source CSoftSpot (type 329), constructed only by CMysterio (0x45F700).</summary>
public sealed class MysterioSoftSpotState(MysterioState? owner, short health, ushort node, int index)
{
    public const short Type = 329;
    /// <summary>0x330 Mem handle of the owning CMysterio.</summary>
    public MysterioState? Owner { get; set; } = owner;
    public short Health { get; set; } = health;
    /// <summary>CBody 0xDE.</summary>
    public ushort Node { get; } = node;
    /// <summary>0x324: the link type minus one for first-phase spots, 8..10 for the eye spots.</summary>
    public int Index { get; } = index;
    public string ModelName => Index < 6 ? "softspot" : "softeyes";
    /// <summary>0x328 pulse step and 0x32C pulse brightness.</summary>
    public int PulseStep { get; set; }
    public int Pulse { get; set; }
    /// <summary>CItem 0x24 colour word.</summary>
    public uint Colour { get; set; }
    /// <summary>CItem 0x194, lowered by damage.</summary>
    public int Field194 { get; set; }
    /// <summary>CBody 0xDC mMinorRadius: 150, or 0 for the index10 spot until CMysterio::AI arms it (and plays its one-shot taunt).</summary>
    public short MinorRadius { get; set; }
    public uint BodyFlags { get; set; } = 0x216;
    /// <summary>CBaddy 0x2A8.</summary>
    public uint BehaviorFlags { get; set; }
    public ushort ItemFlags { get; set; } = 2;
    public FixedVector3 Position { get; set; }
    public ActorAngles Angles { get; set; }
    public bool IsDead => (BodyFlags & 0x40) != 0;
}
