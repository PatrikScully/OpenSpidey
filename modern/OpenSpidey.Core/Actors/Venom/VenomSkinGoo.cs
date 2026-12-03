using OpenSpidey.Core.Effects;

namespace OpenSpidey.Core.Actors.Venom;

/// <summary>
/// gVenomSkinGooSource at 0x559E98 (19 SSkinGooSource2 rows) and gVenomSkinGooParams at 0x55A3A8.
/// CVenomElectrified::Move (0x4E9540) passes both to the name-string CSkinGoo constructor 0x43A9F0.
/// </summary>
public static class VenomSkinGoo
{
    public static readonly SkinGooParams Parameters = new(0x3C, 0x8C, 0x46, 0x64, 0x46);

    public static readonly SkinGooSource[] Sources =
    [
        new(16, 14, 15, 0, "venom_bit04_32", "venom_bit04_32"),
        new(16, 29, 30, 0, "venom_bit04_32", "venom_bit04_32"),
        new(11, 9, 5, 0, "venom_bit01_32", "venom_bit03_32"),
        new(9, 12, 11, 0, "venom_bit01_32", "venom_bit03_32"),
        new(10, 29, 28, 0, "venom_bit01_32", "venom_bit03_32"),
        new(10, 28, 26, 0, "venom_bit01_32", "venom_bit03_32"),
        new(10, 25, 22, 0, "venom_bit01_32", "venom_bit03_32"),
        new(7, 17, 4, 0, "venom_bit01_32", "venom_bit03_32"),
        new(7, 34, 4, 0, "venom_bit01_32", "venom_bit03_32"),
        new(13, 29, 28, 0, "venom_bit01_32", "venom_bit03_32"),
        new(13, 25, 22, 0, "venom_bit01_32", "venom_bit03_32"),
        new(12, 13, 11, 0, "venom_bit01_32", "venom_bit03_32"),
        new(14, 19, 15, 0, "venom_bit01_32", "venom_bit03_32"),
        new(2, 20, 21, 0, "venom_bit01_32", "venom_bit03_32"),
        new(2, 20, 8, 0, "venom_bit01_32", "venom_bit03_32"),
        new(1, 7, 4, 0, "venom_bit01_32", "venom_bit03_32"),
        new(5, 19, 18, 0, "venom_bit01_32", "venom_bit03_32"),
        new(5, 18, 5, 0, "venom_bit01_32", "venom_bit03_32"),
        new(4, 7, 4, 0, "venom_bit01_32", "venom_bit03_32")
    ];
}
