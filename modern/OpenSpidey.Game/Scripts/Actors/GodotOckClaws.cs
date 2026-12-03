using Godot;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Textures;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.DocOck;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Game.Import;

namespace OpenSpidey.Game.Actors;

/// <summary>
/// Draws the four Ock claw bodies. M3d_Render walks the mNextItem chain from claw 0; each mesh
/// here is the same Spool_GetModel result, placed on that claw's world position and aim.
/// </summary>
public partial class GodotOckClaws : Node3D
{
    private readonly MeshInstance3D[] views = new MeshInstance3D[OckClawBodies.Count];
    private readonly PsxMaterialLibrary materials;
    private readonly ArrayMesh mesh;
    private bool released;

    public static GodotOckClaws Create(string name, PsxAssetLibrary objects, IReadOnlyList<DecodedTexture> textures)
    {
        ArgumentNullException.ThrowIfNull(objects);
        ArgumentNullException.ThrowIfNull(textures);
        PsxModel model = objects.Scene.Models[objects.FindModel(OckClawBodies.ModelChecksum)];
        var materials = new PsxMaterialLibrary(textures);
        ArrayMesh? mesh = null;
        try
        {
            mesh = PsxGeometryBuilder.BuildModel(model, objects.Scene.ColorTable, materials)
                ?? throw new InvalidDataException($"Claw model {OckClawBodies.ModelChecksum:X8} has no geometry in {objects.AssetPath}.");
            var node = new GodotOckClaws(mesh, materials) { Name = name };
            return node;
        }
        catch
        {
            mesh?.Dispose();
            materials.Dispose();
            throw;
        }
    }

    private GodotOckClaws(ArrayMesh mesh, PsxMaterialLibrary materials)
    {
        this.mesh = mesh;
        this.materials = materials;
        for (int arm = 0; arm < views.Length; arm++)
        {
            var view = new MeshInstance3D
            {
                Name = $"Claw{arm}",
                Mesh = mesh,
                CastShadow = GeometryInstance3D.ShadowCastingSetting.Off,
                TopLevel = true,
                Visible = false
            };
            views[arm] = view;
            AddChild(view);
        }
    }

    public void Sync(ReadOnlySpan<OckClaw> claws)
    {
        if (released) return;
        if (claws.Length != OckClawBodies.Count)
            throw new InvalidOperationException("CDocOc and CSuperDocOck each keep four claw bodies.");
        for (int arm = 0; arm < claws.Length; arm++)
        {
            ActorAngles angles = claws[arm].Angles;
            Transform3D transform = PsxCoordinates.CharacterTransform(
                FixedJointTransform.FromJoint(new(angles.X, angles.Y, angles.Z, 0, 0, 0)));
            transform.Origin = PsxCoordinates.FixedWorldPosition(claws[arm].Position);
            views[arm].Transform = transform;
            views[arm].Visible = true;
        }
    }

    public void Release()
    {
        if (released) return;
        released = true;
        foreach (MeshInstance3D view in views)
        {
            view.Mesh = null;
            view.Visible = false;
        }
        for (int surface = 0; surface < mesh.GetSurfaceCount(); surface++) mesh.SurfaceSetMaterial(surface, null);
        mesh.Dispose();
        materials.Dispose();
    }

    public override void _Notification(int what)
    {
        if (what == NotificationPredelete) Release();
    }
}
