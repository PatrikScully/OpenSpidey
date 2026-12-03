using Godot;
using OpenSpidey.Assets.Textures;
using OpenSpidey.Core.Actors.DocOck;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Game.Import;

namespace OpenSpidey.Game.Actors;

/// <summary>
/// Draws the four Ock tentacle ribbons. Display 0x40AA00 is the same camera-facing strip Simby uses:
/// each spine point is widened by its width along a unit facing of magnitude about 4096.
/// </summary>
public partial class GodotOckArmRibbons : Node3D
{
    private readonly SimpleTexturedRibbon?[] ribbons = new SimpleTexturedRibbon?[OckArmRibbons.ArmCount];
    private readonly ImmediateMesh mesh = new();
    private readonly StandardMaterial3D material;
    private readonly MeshInstance3D view;
    private SimpleTexturedRibbon? head;
    private bool released;
    private bool disposed;

    public static GodotOckArmRibbons Create(string name, DecodedTexture? texture)
    {
        var node = new GodotOckArmRibbons(texture) { Name = name };
        return node;
    }

    private GodotOckArmRibbons(DecodedTexture? texture)
    {
        material = new StandardMaterial3D
        {
            ShadingMode = BaseMaterial3D.ShadingModeEnum.Unshaded,
            CullMode = BaseMaterial3D.CullModeEnum.Disabled,
            VertexColorUseAsAlbedo = true,
            VertexColorIsSrgb = true,
            TextureFilter = BaseMaterial3D.TextureFilterEnum.Nearest
        };
        if (texture is not null && HasVisibleTexel(texture))
        {
            using var image = Image.CreateFromData(texture.Width, texture.Height, false, Image.Format.Rgba8, texture.RgbaPixels);
            material.AlbedoTexture = ImageTexture.CreateFromImage(image);
            if (HasTransparentTexel(texture)) material.Transparency = BaseMaterial3D.TransparencyEnum.AlphaScissor;
        }
        view = new MeshInstance3D
        {
            Name = "RibbonMesh",
            Mesh = mesh,
            CastShadow = GeometryInstance3D.ShadowCastingSetting.Off,
            TopLevel = true
        };
        AddChild(view);
    }

    public void Sync(FixedVector3[][] arms)
    {
        if (released) return;
        OckArmRibbons.Ensure(ribbons, ref head, default);
        for (int arm = 0; arm < OckArmRibbons.ArmCount; arm++)
            OckArmRibbons.CopyPoints(ribbons[arm]!, arms[arm]);
        Rebuild();
    }

    public void Release()
    {
        if (released) return;
        released = true;
        OckArmRibbons.DeleteAll(ribbons, ref head);
        mesh.ClearSurfaces();
    }

    public override void _Notification(int what)
    {
        if (what != NotificationPredelete || disposed) return;
        disposed = true;
        if (!released) OckArmRibbons.DeleteAll(ribbons, ref head);
        released = true;
        Texture2D? texture = material.AlbedoTexture;
        material.AlbedoTexture = null;
        mesh.Dispose();
        material.Dispose();
        texture?.Dispose();
    }

    private void Rebuild()
    {
        mesh.ClearSurfaces();
        Camera3D? camera = GetViewport()?.GetCamera3D();
        if (camera is null) return;
        Vector3 cameraPosition = camera.GlobalPosition;
        bool surface = false;
        foreach (SimpleTexturedRibbon? ribbon in ribbons)
        {
            if (ribbon is not { Alive: true } || ribbon.FacesToDisplay <= 0) continue;
            int faces = ribbon.FacesToDisplay;
            var left = new Vector3[faces + 1];
            var right = new Vector3[faces + 1];
            Vector3 side = Vector3.Zero;
            float half = 0;
            for (int point = 0; point < faces; point++)
            {
                Vector3 current = PsxCoordinates.FixedWorldPosition(ribbon.Points[point]);
                Vector3 next = PsxCoordinates.FixedWorldPosition(ribbon.Points[point + 1]);
                Vector3 facing = (next - current).Cross(cameraPosition - current);
                if (facing.LengthSquared() > 1e-12f) side = facing.Normalized();
                half = ribbon.Widths[point] / 100f;
                left[point] = current - side * half;
                right[point] = current + side * half;
            }
            Vector3 tail = PsxCoordinates.FixedWorldPosition(ribbon.Points[faces]);
            left[faces] = tail - side * half;
            right[faces] = tail + side * half;
            for (int face = 0; face < faces; face++)
            {
                if (!surface)
                {
                    mesh.SurfaceBegin(Mesh.PrimitiveType.Triangles, material);
                    surface = true;
                }
                uint packed = ribbon.Colours[face];
                var colour = new Color((byte)packed / 255f, (byte)(packed >> 8) / 255f, (byte)(packed >> 16) / 255f);
                Add(left[face], new(0.01f, 0.01f));
                Add(right[face], new(0.01f, 0.99f));
                Add(left[face + 1], new(0.99f, 0.01f));
                Add(right[face], new(0.01f, 0.99f));
                Add(right[face + 1], new(0.99f, 0.99f));
                Add(left[face + 1], new(0.99f, 0.01f));
                void Add(Vector3 vertex, Vector2 uv)
                {
                    mesh.SurfaceSetColor(colour);
                    mesh.SurfaceSetUV(uv);
                    mesh.SurfaceAddVertex(vertex);
                }
            }
        }
        if (surface) mesh.SurfaceEnd();
    }

    private static bool HasVisibleTexel(DecodedTexture texture)
    {
        for (int index = 3; index < texture.RgbaPixels.Length; index += 4)
            if (texture.RgbaPixels[index] != 0) return true;
        return false;
    }

    private static bool HasTransparentTexel(DecodedTexture texture)
    {
        for (int index = 3; index < texture.RgbaPixels.Length; index += 4)
            if (texture.RgbaPixels[index] < 255) return true;
        return false;
    }
}
