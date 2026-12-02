using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Carnage;

/// <summary>Source CCarnage (type 314, module "carnage") fields set by the constructor (0x41BB10) and CCarnage::AI (0x41C7F0).</summary>
public sealed class CarnageState(int node, int levelId, int sourceConstructionOrdinal)
{
    public const short Type = 314;
    public const string ModuleName = "carnage";
    public const uint LightAddress = 0x548980;
    public const string ModelName = "carnage";
    /// <summary>CSonicBubble model (0x41B9B0 CreateSonicBubbleVertexWobbler, CSonicBubble ctor) in the object-file region.</summary>
    public const uint SonicBubbleModelChecksum = 0xE9DD4877;
    /// <summary>The constructor and every AI frame store 0x44000 at CItem 0x194 (axe-hand hooks 14 and 18 hidden).</summary>
    public const uint HandHiddenParts = 0x44000;

    public int SourceNode { get; } = node;
    public int LevelId { get; } = levelId;
    public int SourceConstructionOrdinal { get; } = sourceConstructionOrdinal;
    /// <summary>CBody 0xE2.</summary>
    public short Health { get; set; } = 3000;
    /// <summary>CBody 0xDC mRMinor; StretchJumpFlow zeroes it while airborne.</summary>
    public ushort MinorRadius { get; set; } = 160;
    /// <summary>CBody 0x46 mCBodyFlags; bit 0x10 is cleared while StretchJumpFlow is airborne.</summary>
    public uint BodyFlags { get; set; } = 0x216;
    /// <summary>CBody 0x44 mInputFlags; Trig_SendSignal sets bit 1 and Initialise consumes it.</summary>
    public ushort InputFlags { get; set; }
    /// <summary>CItem 0x194: Web_CollideWithSuper hidden-hook mask, which is also the hand/axe mesh swap.</summary>
    public uint HiddenParts { get; set; } = HandHiddenParts;
    /// <summary>CBaddy 0x1F8 GetTrapped web-segment poll countdown.</summary>
    public int Field1F8 { get; set; }
    /// <summary>CBaddy 0x218 steering and reaction bits.</summary>
    public uint Field218 { get; set; }
    /// <summary>CSuper tint used by CTrapWebEffect burn ramps.</summary>
    public uint TintColor { get; set; }
    /// <summary>CBaddy 0x21E ground clearance.</summary>
    public short Field21E { get; set; } = 100;
    /// <summary>CBaddy 0x222 realRegisterArr[0..5], reused as per-state scratch.</summary>
    public short[] Registers { get; } = new short[6];
    /// <summary>CBaddy 0x240 arena destination.</summary>
    public FixedVector3 Field240 { get; set; }
    /// <summary>CBaddy 0x318 SHitInfo kind of the last accepted hit.</summary>
    public int LastHitKind { get; set; }
    /// <summary>CBaddy 0x31C state bit.</summary>
    public int AiState { get; set; } = 1;
    /// <summary>CBaddy 0x320 dumbAssPad.</summary>
    public int AiSubstate { get; set; }
    /// <summary>0x324 per-swing sound latch bits.</summary>
    public int Field324 { get; set; }
    /// <summary>0x328 CCarnageElectrified lifetime; 0x32C holds the wrap while it runs.</summary>
    public int Field328 { get; set; }
    public bool ElectrifiedPresent { get; set; }
    /// <summary>0x330 remaining slide ticks.</summary>
    public int Field330 { get; set; }
    /// <summary>0x334 slide displacement per tick.</summary>
    public FixedVector3 Field334 { get; set; }
    /// <summary>0x340 recently-hit countdown.</summary>
    public int Field340 { get; set; }
    /// <summary>0x344 eight-point yank path, owned from TugImpulse; null when absent.</summary>
    public FixedVector3[]? Field344 { get; set; }
    /// <summary>0x348 CSonicBubble handle.</summary>
    public bool BubblePresent { get; set; }
    /// <summary>0x350 sonic bubble radius.</summary>
    public int Field350 { get; set; }
    /// <summary>0x354 sonic bubble phase timer.</summary>
    public int Field354 { get; set; } = 241;
    /// <summary>0x358 first authored link, signalled on ControlBaddyList at bubble phase changes.</summary>
    public int Field358 { get; set; }
    /// <summary>0x35C sonic bubble phase: 1 waiting, 2 growing, 4 full, 8 shrinking.</summary>
    public int Field35C { get; set; } = 1;
    /// <summary>0x360 ticks spent burning inside the bubble.</summary>
    public int Field360 { get; set; }
    /// <summary>0x364 MGS shadow ground Y.</summary>
    public int Field364 { get; set; }
    /// <summary>0x36C BurnInBubble signal latch.</summary>
    public byte Field36C { get; set; }
    /// <summary>0x370 StretchJumpFlow launch position.</summary>
    public FixedVector3 Field370 { get; set; }
    public bool IsDead => (BodyFlags & 0x40) != 0;
}
