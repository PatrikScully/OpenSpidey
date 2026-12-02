namespace OpenSpidey.Core.Actors.Mysterio;

/// <summary>One 40-byte record of the soft-spot attachment table at 0x54DEF8.</summary>
public readonly record struct MysterioSoftSpotMount(int Part, int X, int Y, int Z, int Unused, int PitchOffset, int YawOffset,
    int RollOffset, int Unused2, int Level);

/// <summary>Constant CMysterio data: the AI state flags (0x54DEE0), soft-spot mounts (0x54DEF8) and attack hooks (0x54E0B0..0x54E0E8).</summary>
public static class MysterioTables
{
    public const uint StateFlagsAddress = 0x54DEE0;
    public const uint SoftSpotMountAddress = 0x54DEF8;

    public static readonly (ushort State, ushort Flags)[] StateFlags = [(1, 5), (3, 2), (2, 2), (5, 2), (4, 2)];

    public static readonly MysterioSoftSpotMount[] SoftSpotMounts =
    [
        new(1, 4100, -6200, -4900, 0, -100, -300, -256, 0, 3),
        new(1, -3800, -6000, -5100, 0, -100, 300, 375, 0, 3),
        new(0, 2600, -800, -2500, 0, 0, 0, 0, 0, 2),
        new(0, -2600, -800, -2500, 0, 0, 0, 0, 0, 2),
        new(12, 0, 0, -1250, 0, 0, 0, 0, 0, 1),
        new(15, 0, 0, -1250, 0, 0, 0, 0, 0, 1),
        new(14, 0, -250, -1000, 0, 0, 0, 0, 0, 0),
        new(17, 0, -250, -1000, 0, 0, 0, 0, 0, 0),
        new(1, 4100, -6200, -4900, 0, -100, -300, -256, 0, 3),
        new(1, -3800, -6000, -5100, 0, -100, 300, 375, 0, 3),
        new(1, 0, -9000, -4000, 0, 0, 0, 0, 0, 666),
    ];

    /// <summary>0x54E0B0/B4/B8 kick and stomp impact hook.</summary>
    public static readonly (short X, short Y, short Z) StompHook = (0, 2600, -3000);
    /// <summary>0x54E0C0/C4/C8 swipe hook.</summary>
    public static readonly (short X, short Y, short Z) SwipeHook = (0, 300, 800);
    /// <summary>0x54E0D0/D4/D8 grab hook.</summary>
    public static readonly (short X, short Y, short Z) GrabHook = (600, 0, 0);
    /// <summary>0x54E0E0/E4/E8 SnapSpideyToHand hook on part5.</summary>
    public static readonly (short X, short Y, short Z) HandHook = (600, 1200, -1600);

    /// <summary>Little-endian image of the 0x54DEE0..0x54E0EC block, for comparison with the executable.</summary>
    public static byte[] Encode()
    {
        var bytes = new byte[0x54E0EC - 0x54DEE0];
        void Int(uint address, int value) => System.Buffers.Binary.BinaryPrimitives.WriteInt32LittleEndian(bytes.AsSpan((int)(address - StateFlagsAddress)), value);
        for (int index = 0; index < StateFlags.Length; index++)
        {
            System.Buffers.Binary.BinaryPrimitives.WriteUInt16LittleEndian(bytes.AsSpan(index * 4), StateFlags[index].State);
            System.Buffers.Binary.BinaryPrimitives.WriteUInt16LittleEndian(bytes.AsSpan(index * 4 + 2), StateFlags[index].Flags);
        }
        for (int index = 0; index < SoftSpotMounts.Length; index++)
        {
            MysterioSoftSpotMount mount = SoftSpotMounts[index];
            uint base_ = (uint)(SoftSpotMountAddress + index * 40);
            int[] fields = [mount.Part, mount.X, mount.Y, mount.Z, mount.Unused, mount.PitchOffset, mount.YawOffset, mount.RollOffset, mount.Unused2, mount.Level];
            for (int field = 0; field < fields.Length; field++) Int((uint)(base_ + field * 4), fields[field]);
        }
        Int(0x54E0B0, StompHook.X); Int(0x54E0B4, StompHook.Y); Int(0x54E0B8, StompHook.Z);
        Int(0x54E0C0, SwipeHook.X); Int(0x54E0C4, SwipeHook.Y); Int(0x54E0C8, SwipeHook.Z);
        Int(0x54E0D0, GrabHook.X); Int(0x54E0D4, GrabHook.Y); Int(0x54E0D8, GrabHook.Z);
        Int(0x54E0E0, HandHook.X); Int(0x54E0E4, HandHook.Y); Int(0x54E0E8, HandHook.Z);
        return bytes;
    }
}
