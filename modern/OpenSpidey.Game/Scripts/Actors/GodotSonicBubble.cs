using Godot;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Textures;
using OpenSpidey.Core.Actors.Carnage;
using OpenSpidey.Core.Effects;
using OpenSpidey.Game.Import;

namespace OpenSpidey.Game.Actors;

/// <summary>
/// CSonicBubble mesh. CreateSonicBubbleVertexWobbler mutates the shared SModel, and the body is drawn
/// from those vertices. This node keeps that buffer and rebuilds the Godot surfaces after each Move.
/// </summary>
public partial class GodotSonicBubble : MeshInstance3D
{
    private readonly PsxModel source;
    private readonly IReadOnlyList<uint> colors;
    private readonly PsxMaterialLibrary materials;
    private readonly VertexWobbleState wobble;
    private ArrayMesh mesh;
    private bool actorDriven = true;
    private bool disposed;
    private int physicsTicks;

    public static GodotSonicBubble Create(PsxModel source, IReadOnlyList<uint> colors, IReadOnlyList<DecodedTexture> textures,
        VertexWobbleState wobble)
    {
        ArgumentNullException.ThrowIfNull(source);
        ArgumentNullException.ThrowIfNull(colors);
        ArgumentNullException.ThrowIfNull(textures);
        ArgumentNullException.ThrowIfNull(wobble);
        var materials = new PsxMaterialLibrary(textures);
        ArrayMesh? mesh = null;
        try
        {
            mesh = Build(source, colors, materials, wobble.Model);
            return new GodotSonicBubble(source, colors, materials, wobble, mesh);
        }
        catch
        {
            mesh?.Dispose();
            materials.Dispose();
            throw;
        }
    }

    private GodotSonicBubble(PsxModel source, IReadOnlyList<uint> colors, PsxMaterialLibrary materials,
        VertexWobbleState wobble, ArrayMesh mesh)
    {
        this.source = source;
        this.colors = colors;
        this.materials = materials;
        this.wobble = wobble;
        this.mesh = mesh;
        Mesh = mesh;
        SetPhysicsProcess(false);
    }

    /// <summary>One CVertexWobble::Move, then the draw vertices follow the SModel.</summary>
    internal void Step()
    {
        if (disposed) return;
        wobble.Move();
        Rebuild();
    }

    /// <summary>The bit stays on the global list after CCarnage is deleted. Keep moving with the bubble.</summary>
    internal void ContinueAfterActor()
    {
        if (disposed || !actorDriven) return;
        actorDriven = false;
        SetPhysicsProcess(true);
    }

    public override void _PhysicsProcess(double delta)
    {
        if (actorDriven || disposed) return;
        // The actor list advances every other physics tick. Match that rate once the actor is gone.
        if (++physicsTicks % 2 != 0) return;
        Step();
    }

    public override void _Notification(int what)
    {
        if (what != NotificationPredelete || disposed) return;
        disposed = true;
        Mesh = null;
        mesh.Dispose();
        materials.Dispose();
    }

    private void Rebuild()
    {
        ArrayMesh next = Build(source, colors, materials, wobble.Model);
        ArrayMesh previous = mesh;
        mesh = next;
        Mesh = next;
        previous.Dispose();
    }

    private static ArrayMesh Build(PsxModel source, IReadOnlyList<uint> colors, PsxMaterialLibrary materials,
        VertexWobbleModel wobble)
    {
        if (wobble.Count != source.Vertices.Count)
            throw new InvalidDataException("CVertexWobble vertex count does not match the sonic bubble SModel.");
        var vertices = new PsxVertex[source.Vertices.Count];
        for (int index = 0; index < vertices.Length; index++)
        {
            PsxVertex vertex = source.Vertices[index];
            (short x, short y, short z) = wobble[index];
            vertices[index] = new(new System.Numerics.Vector3(x, y, z), vertex.Flags);
        }
        PsxModel posed = source with { Vertices = vertices };
        return PsxGeometryBuilder.BuildModel(posed, colors, materials)
            ?? throw new InvalidDataException(
                $"Original object model {CarnageState.SonicBubbleModelChecksum:X8} has no geometry.");
    }
}
