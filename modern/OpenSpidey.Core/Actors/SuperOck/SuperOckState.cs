using OpenSpidey.Core.Actors.DocOck;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.SuperOck;

/// <summary>Source CSuperDocOck (type 309, module "superock", 0x414 bytes): constructor 0x4CBF40 fields and the AI 0x4CCF80 members.</summary>
public sealed class SuperOckState(int node, int levelId, int sourceConstructionOrdinal)
{
    public const short Type = 309;
    public const string ModuleName = "superock";
    public const uint LightAddress = 0x557928;
    public const string ModelName = "superock";

    public int SourceNode { get; } = node;
    public int LevelId { get; } = levelId;
    public int SourceConstructionOrdinal { get; } = sourceConstructionOrdinal;
    /// <summary>CBody 0xE2.</summary>
    public short Health { get; set; } = 500;
    /// <summary>CBody 0xDC.</summary>
    public ushort MinorRadius { get; set; }
    /// <summary>CBody 0x46.</summary>
    public uint BodyFlags { get; set; } = 0x206;
    /// <summary>CItem mRGB at 0x24. Bit 0x800 of the body flags tints each goo quad with the low byte.</summary>
    public uint Rgb { get; set; }
    /// <summary>CBaddy 0x218: 1 attacking, 0x10 gloat, 0x20/0x40/0x80 hit side, 0x100 steering, 0x200/0x400 node flags.</summary>
    public uint CombatFlags { get; set; }
    /// <summary>CBaddy 0x31C.</summary>
    public int AiState { get; set; } = 1;
    /// <summary>CBaddy 0x320.</summary>
    public int AiSubstate { get; set; }
    /// <summary>CBaddy realRegisterArr 0x222..0x22C.</summary>
    public short[] Registers { get; } = new short[6];
    /// <summary>CItem 0x14C.</summary>
    public int AnimationSpeed { get; set; } = 0x10000;
    /// <summary>CBody 0x21E.</summary>
    public int Field21E { get; set; } = 100;
    /// <summary>CBody 0xBC, refreshed by every AI update.</summary>
    public int ShadowY { get; set; }
    public int Field194 { get; set; } = unchecked((int)0xFFFE0000);
    public int Field198 { get; set; } = 0x1FFF;
    /// <summary>CBaddy 0x240 current target position.</summary>
    public FixedVector3 TargetPosition { get; set; }

    /// <summary>0x324/0x328: DisplayProgressBars pip animation (counter, tick accumulator).</summary>
    public int Field324 { get; set; }
    public int Field328 { get; set; }
    /// <summary>0x32C (zeroed by the constructor).</summary>
    public FixedVector3 Field32C { get; set; }
    /// <summary>0x338: the intro command script is running.</summary>
    public byte ScriptRunning { get; set; }
    /// <summary>0x33C.</summary>
    public int ScriptClock { get; set; }
    /// <summary>0x340.</summary>
    public byte ScriptReading { get; set; }
    /// <summary>0x344: byte offset of the next command.</summary>
    public int ScriptCursor { get; set; }
    /// <summary>0x348.</summary>
    public List<OckCommandBlock> CommandBlocks { get; } = [];
    /// <summary>0x34C: value of the active type-8 block.</summary>
    public int Field34C { get; set; }
    /// <summary>0x350: fast-forward skip node.</summary>
    public int SkipNode { get; set; }
    /// <summary>0x354: current posture (1 = ground animation set).</summary>
    public byte Field354 { get; set; }
    /// <summary>0x355: posture wanted by the current target node.</summary>
    public byte Field355 { get; set; }
    /// <summary>0x358: node whose links are pulsed while the player stays behind the boss.</summary>
    public int Field358 { get; set; }
    /// <summary>0x35C: ticks the player has been behind the boss.</summary>
    public int Field35C { get; set; }
    /// <summary>0x360: CNonRenderedBit (vtable 0x53C4C8) that spawns the electrified CSkinGoo.</summary>
    public bool ElectrifiedEffectCreated { get; set; }
    /// <summary>0x364: per-animation sound mask.</summary>
    public uint SoundFlags { get; set; }
    /// <summary>0x368: current type-1002 target node.</summary>
    public int Field368 { get; set; }
    /// <summary>0x36C: distance beyond which the boss accelerates.</summary>
    public int Field36C { get; set; } = 1024;
    /// <summary>0x370: cruise speed.</summary>
    public int Field370 { get; set; } = 0x10000;
    /// <summary>0x374: current speed.</summary>
    public int Field374 { get; set; } = 0x10000;
    /// <summary>0x378: core temperature read by SuperDocOck_DisplayProgressBars.</summary>
    public int Field378 { get; set; }
    /// <summary>0x37C: subtype-512 node value.</summary>
    public int Field37C { get; set; }
    /// <summary>0x39C: Bezier parameter step.</summary>
    public int Field39C { get; set; }
    /// <summary>0x3A4/0x3B4/0x3C4: arm masks, buffers and hits (CSuperDocOck never sweeps them).</summary>
    public uint[] ArmMasks { get; } = new uint[4];
    public FixedVector3[]?[] ArmBuffers { get; } = new FixedVector3[]?[4];
    public uint[] ArmHits { get; } = new uint[4];
    /// <summary>0x3D4 (never written; the gloat checks it against 1).</summary>
    public int Field3D4 { get; set; }
    /// <summary>0x3D8.</summary>
    public int Field3D8 { get; set; } = 4;
    /// <summary>0x3E0: gloat timer.</summary>
    public int Field3E0 { get; set; }
    /// <summary>0x3EC: completed slam rounds.</summary>
    public int Field3EC { get; set; }
    /// <summary>0x404: the four arm ribbons; 0x3F4: claws.</summary>
    public FixedVector3[][] ArmPoints { get; } = [new FixedVector3[19], new FixedVector3[19], new FixedVector3[19], new FixedVector3[19]];
    public OckClaw[] Claws { get; } = new OckClaw[4];
    public bool ArmsBuilt { get; set; }
    public bool IsDead => (BodyFlags & 0x40) != 0;
}
