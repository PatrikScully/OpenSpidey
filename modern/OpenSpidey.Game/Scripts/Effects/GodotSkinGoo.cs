using Godot;
using OpenSpidey.Assets.Textures;
using OpenSpidey.Core.Effects;
using OpenSpidey.Game.Import;

namespace OpenSpidey.Game.Effects;

/// <summary>
/// Draws live CSkinGoo quads. Display walks mPos, mPosB, mPosC, mPosD with the 0.01/0.99 UV inset
/// and vertex colour from mTint. Bit 0x40 of mCodeBGR is the semi-transparent path; with bit 0x80
/// the alpha is half.
/// </summary>
public partial class GodotSkinGoo : Node3D
{
    private readonly ImmediateMesh mesh = new();
    private readonly MeshInstance3D view;
    private readonly Func<string, DecodedTexture?> textureLookup;
    private readonly Dictionary<string, StandardMaterial3D> materials = [];
    private readonly List<StandardMaterial3D> ownedMaterials = [];
    private bool disposed;

    public static GodotSkinGoo Create(string name, Func<string, DecodedTexture?> textureLookup)
    {
        var node = new GodotSkinGoo(textureLookup) { Name = name };
        return node;
    }

    private GodotSkinGoo(Func<string, DecodedTexture?> textureLookup)
    {
        this.textureLookup = textureLookup;
        view = new MeshInstance3D
        {
            Name = "SkinGooMesh",
            Mesh = mesh,
            CastShadow = GeometryInstance3D.ShadowCastingSetting.Off,
            TopLevel = true
        };
        AddChild(view);
    }

    public void Sync(IReadOnlyList<SkinGooParticle> particles)
    {
        mesh.ClearSurfaces();
        if (particles.Count == 0) return;
        string? surface = null;
        bool begun = false;
        foreach (SkinGooParticle particle in particles)
        {
            if (!particle.Alive) continue;
            bool semi = (particle.CodeBgr & 0x40) != 0;
            string key = semi ? particle.Texture + "\0semi" : particle.Texture;
            if (!begun || surface != key)
            {
                if (begun) mesh.SurfaceEnd();
                mesh.SurfaceBegin(Mesh.PrimitiveType.Triangles, MaterialFor(particle.Texture, semi));
                surface = key;
                begun = true;
            }
            uint tint = particle.Tint;
            float alpha = semi && (particle.CodeBgr & 0x80) != 0 ? 128f / 255f : 1f;
            var colour = new Color((tint & 0xFF) / 255f, ((tint >> 8) & 0xFF) / 255f, ((tint >> 16) & 0xFF) / 255f, alpha);
            Vector3 a = PsxCoordinates.FixedWorldPosition(particle.Position);
            Vector3 b = PsxCoordinates.FixedWorldPosition(particle.PositionB);
            Vector3 c = PsxCoordinates.FixedWorldPosition(particle.PositionC);
            Vector3 d = PsxCoordinates.FixedWorldPosition(particle.PositionD);
            Add(a, new(0.01f, 0.01f));
            Add(b, new(0.99f, 0.01f));
            Add(d, new(0.99f, 0.99f));
            Add(a, new(0.01f, 0.01f));
            Add(d, new(0.99f, 0.99f));
            Add(c, new(0.01f, 0.99f));
            void Add(Vector3 vertex, Vector2 uv)
            {
                mesh.SurfaceSetColor(colour);
                mesh.SurfaceSetUV(uv);
                mesh.SurfaceAddVertex(vertex);
            }
        }
        if (begun) mesh.SurfaceEnd();
    }

    public void Clear() => mesh.ClearSurfaces();

    public override void _Notification(int what)
    {
        if (what != NotificationPredelete || disposed) return;
        disposed = true;
        mesh.Dispose();
        foreach (StandardMaterial3D material in ownedMaterials)
        {
            Texture2D? texture = material.AlbedoTexture;
            material.AlbedoTexture = null;
            material.Dispose();
            texture?.Dispose();
        }
    }

    private StandardMaterial3D MaterialFor(string name, bool semi)
    {
        string key = semi ? name + "\0semi" : name;
        if (materials.TryGetValue(key, out StandardMaterial3D? cached)) return cached;
        var material = new StandardMaterial3D
        {
            ShadingMode = BaseMaterial3D.ShadingModeEnum.Unshaded,
            CullMode = BaseMaterial3D.CullModeEnum.Disabled,
            Transparency = semi ? BaseMaterial3D.TransparencyEnum.Alpha : BaseMaterial3D.TransparencyEnum.Disabled,
            VertexColorUseAsAlbedo = true,
            VertexColorIsSrgb = true,
            TextureFilter = BaseMaterial3D.TextureFilterEnum.Nearest
        };
        DecodedTexture? decoded = textureLookup(name);
        if (decoded is not null)
        {
            using var image = Image.CreateFromData(decoded.Width, decoded.Height, false, Image.Format.Rgba8, decoded.RgbaPixels);
            material.AlbedoTexture = ImageTexture.CreateFromImage(image);
        }
        materials.Add(key, material);
        ownedMaterials.Add(material);
        return material;
    }
}
