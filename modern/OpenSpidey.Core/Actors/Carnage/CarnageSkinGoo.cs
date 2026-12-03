using OpenSpidey.Core.Effects;

namespace OpenSpidey.Core.Actors.Carnage;

/// <summary>
/// gCarnageSkinGooSource at 0x548CC8: 19 twelve-byte checksum rows (part, two vertices, flip, two
/// texture checksums) and gCarnageSkinGooParams at 0x548DB0. CCarnageElectrified::Move passes both
/// to the checksum constructor. The image stores sentinel checksums; module init rewrites each
/// sentinel to the live spool id of one carnage_bit texture. These rows keep that texture name.
/// </summary>
public static class CarnageSkinGoo
{
    public const uint Bit04 = 0x45F3EC38;
    public const uint Bit03 = 0xD291D41B;
    public const uint Bit01 = 0x6CF38ACE;

    public static readonly SkinGooParams Parameters = new(0x3C, 0x8C, 0x46, 0x64, 0x46);

    public static readonly SkinGooSource[] Sources =
    [
        Row(10, 14, 15, Bit04, Bit04),
        Row(10, 29, 30, Bit04, Bit04),
        Row(13, 0, 10, Bit03, Bit01),
        Row(11, 5, 11, Bit03, Bit01),
        Row(12, 22, 25, Bit03, Bit01),
        Row(12, 25, 28, Bit03, Bit01),
        Row(12, 28, 19, Bit03, Bit01),
        Row(8, 17, 4, Bit03, Bit01),
        Row(8, 34, 4, Bit03, Bit01),
        Row(16, 29, 28, Bit03, Bit01),
        Row(16, 25, 22, Bit03, Bit01),
        Row(15, 13, 11, Bit03, Bit01),
        Row(17, 19, 15, Bit03, Bit01),
        Row(5, 20, 21, Bit03, Bit01),
        Row(5, 20, 8, Bit03, Bit01),
        Row(4, 7, 4, Bit03, Bit01),
        Row(2, 19, 18, Bit03, Bit01),
        Row(2, 18, 5, Bit03, Bit01),
        Row(1, 7, 4, Bit03, Bit01)
    ];

    /// <summary>Sentinel checksum written in the image, before Spool_FindTextureChecksum replaces it.</summary>
    public static string TextureName(uint checksum) => checksum switch
    {
        Bit04 => "carnage_bit04_32",
        Bit03 => "carnage_bit03_32",
        Bit01 => "carnage_bit01_32",
        _ => throw new ArgumentOutOfRangeException(nameof(checksum), checksum, "Carnage SkinGoo checksum is not a carnage_bit sentinel.")
    };

    private static SkinGooSource Row(byte part, byte vertexA, byte vertexB, uint textureA, uint textureB) =>
        new(part, vertexA, vertexB, 0, TextureName(textureA), TextureName(textureB));
}
