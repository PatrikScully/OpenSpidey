using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Actors.DocOck;

/// <summary>
/// Spool_GetModel(0xCAB96557, gObjFileRegion) for the four CDocOc / CSuperDocOck claw bodies.
/// The banks are the costume spool claw.psx and the chapter-8 object regions that contain the same checksum.
/// </summary>
internal static class OckClawBodyTests
{
    private static readonly string[] Banks = ["claw.psx", "L8A4_O.psx", "L8A5_O.psx", "L8A6_O.psx"];

    public static void Run(Action<bool, string> assert)
    {
        assert(OckClawBodies.ModelChecksum == 0xCAB96557 && OckClawBodies.Count == 4,
            "BuildArms loads four claw bodies from model checksum 0xCAB96557.");
    }

    public static bool MatchesBank(string path)
    {
        if (path.Contains("lowres", StringComparison.OrdinalIgnoreCase)) return false;
        return Banks.Any(bank => path.EndsWith(bank, StringComparison.OrdinalIgnoreCase));
    }

    public static void VerifyOriginalBank(string path, PsxScene scene, Action<bool, string> assert)
    {
        ArgumentNullException.ThrowIfNull(scene);
        PsxModel? model = null;
        foreach (PsxModel candidate in scene.Models)
        {
            if (candidate.Checksum != OckClawBodies.ModelChecksum) continue;
            model = candidate;
            break;
        }
        assert(model is not null, $"{path} contains the first Spool_GetModel match for claw 0xCAB96557.");
        if (model is null) return;
        assert((model.Flags & 0x24) == 0 && PsxRenderPolicy.IsModelVisible(model),
            $"{path} claw model is visible and not dynamically lit.");
        assert(model.Vertices.Count > 0 && model.Vertices.All(vertex => (vertex.Flags & 3) == 0),
            $"{path} claw vertices are ordinary rigid positions.");
        assert(model.Faces.Any(face => face.TextureChecksum is not null),
            $"{path} claw faces reference a texture in that object region.");
    }
}
