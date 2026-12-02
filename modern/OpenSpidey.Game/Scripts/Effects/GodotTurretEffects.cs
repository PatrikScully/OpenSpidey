using Godot;
using OpenSpidey.Assets.Animation;
using OpenSpidey.Assets.Textures;
using OpenSpidey.Core.Actors.Turret;
using OpenSpidey.Core.Cameras;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.Player;

namespace OpenSpidey.Game.Effects;

/// <summary>CTurretLaser ribbons, CTurretSteam and CSmokeGenerator/CMotionBlur flat bits (gAnimTable[1] "SMOKE" in data/bits.psx).</summary>
public partial class GodotTurretEffects : Node3D
{
    private readonly List<TurretLaserState> lasers = [];
    private readonly List<TurretSteamState> steam = [];
    private readonly List<SmokeGeneratorState> generators = [];
    private readonly List<MotionBlurState> puffs = [];
    private readonly ImmediateMesh ribbonMesh = new(), bitMesh = new();
    private readonly byte[] brightness = GodotGlowFlash.SourceBrightness();
    private readonly StandardMaterial3D ribbonMaterial = new()
    {
        ShadingMode = BaseMaterial3D.ShadingModeEnum.Unshaded, CullMode = BaseMaterial3D.CullModeEnum.Disabled,
        Transparency = BaseMaterial3D.TransparencyEnum.Alpha, BlendMode = BaseMaterial3D.BlendModeEnum.Add,
        DepthDrawMode = BaseMaterial3D.DepthDrawModeEnum.Disabled, VertexColorUseAsAlbedo = true, VertexColorIsSrgb = true,
        AlbedoColor = new(1, 1, 1, 128 / 255f)
    };
    private SpriteAnimationFrame[] frames = [];
    private StandardMaterial3D[] frameMaterials = [];
    private ImageTexture[] frameTextures = [];
    private Func<int, int> random = null!;
    private bool disposed;
    public event Action<SourceParticleList, SourceParticleRegistration>? SourceBitCreated;
    public event Action<object>? SourceBitRemoved;
    public ushort NearDepth { get; set; } = 200;
    public ushort FarDepth { get; set; } = 8048;
    public int SmokeFrameCount => frames.Length;
    public int Count => lasers.Count + steam.Count + generators.Count + puffs.Count;
    public GodotTurretEffects() => TopLevel = true;

    public static GodotTurretEffects Create(byte[] bitsBytes, Func<int, int> random)
    {
        ArgumentNullException.ThrowIfNull(bitsBytes); ArgumentNullException.ThrowIfNull(random);
        SpriteAnimation smoke = SpriteAnimationReader.Read(bitsBytes).Single(animation =>
            animation.Name.Trim().Equals("SMOKE", StringComparison.OrdinalIgnoreCase));
        if (smoke.Frames.Count == 0) throw new InvalidDataException("gAnimTable[1] SMOKE needs its data/bits.psx frames.");
        IReadOnlyList<DecodedTexture> textures = PsxTextureReader.Read(bitsBytes);
        var effects = new GodotTurretEffects { Name = "OriginalTurretEffects", random = random, frames = smoke.Frames.ToArray() };
        effects.frameTextures = effects.frames.Select(frame =>
        {
            DecodedTexture decoded = textures.First(texture => texture.Checksum == frame.TextureChecksum);
            using var image = Image.CreateFromData(decoded.Width, decoded.Height, false, Image.Format.Rgba8, decoded.RgbaPixels);
            return ImageTexture.CreateFromImage(image);
        }).ToArray();
        effects.frameMaterials = effects.frameTextures.Select(texture => new StandardMaterial3D
        {
            ShadingMode = BaseMaterial3D.ShadingModeEnum.Unshaded, CullMode = BaseMaterial3D.CullModeEnum.Disabled,
            Transparency = BaseMaterial3D.TransparencyEnum.Alpha, BlendMode = BaseMaterial3D.BlendModeEnum.Add,
            DepthDrawMode = BaseMaterial3D.DepthDrawModeEnum.Disabled, VertexColorUseAsAlbedo = true, VertexColorIsSrgb = true,
            AlbedoColor = new(1, 1, 1, 128 / 255f), AlbedoTexture = texture,
            TextureFilter = BaseMaterial3D.TextureFilterEnum.Linear, TextureRepeat = false
        }).ToArray();
        return effects;
    }

    public override void _Ready()
    {
        AddChild(new MeshInstance3D { Name = "OriginalTurretLaserRibbons", Mesh = ribbonMesh, CastShadow = GeometryInstance3D.ShadowCastingSetting.Off });
        AddChild(new MeshInstance3D { Name = "OriginalTurretSmokeFlatBits", Mesh = bitMesh, CastShadow = GeometryInstance3D.ShadowCastingSetting.Off });
        Rebuild();
    }

    /// <summary>new CTurretLaser: a CBit whose Move kills it unless SetPos ran since the previous Move.</summary>
    public TurretLaserState CreateLaser()
    {
        CheckAlive();
        var laser = new TurretLaserState(random);
        lasers.Insert(0, laser);
        SourceBitCreated?.Invoke(SourceParticleList.NonRendered, new(laser, _ => laser.Move(),
            () => !disposed && lasers.Contains(laser) && laser.Alive, () => RemoveLaser(laser)));
        Rebuild();
        return laser;
    }

    public void DeleteLaser(TurretLaserState laser) => RemoveLaser(laser);
    public bool Contains(TurretLaserState laser) => !disposed && lasers.Contains(laser) && laser.Alive;

    public void EmitSteam(TurretSteamState vent)
    {
        CheckAlive(); ArgumentNullException.ThrowIfNull(vent);
        steam.Insert(0, vent);
        SourceBitCreated?.Invoke(SourceParticleList.Flat, new(vent, _ => vent.Move(frames.Length, random),
            () => !disposed && steam.Contains(vent) && vent.Alive, () => Remove(steam, vent)));
    }

    /// <summary>new CSmokeGenerator(position, 1, 2, 128, 0, 0, 5, 20, 1000, 700) with its 0x38 word cleared (CTurretLaser::SetPos).</summary>
    public void EmitLaserSmoke(FixedVector3 position)
    {
        CheckAlive();
        var generator = new SmokeGeneratorState(position, 1, 2, 128, 0, 0, 5, 20, 1000, 700) { PuffWord38 = 0 };
        generators.Insert(0, generator);
        SourceBitCreated?.Invoke(SourceParticleList.NonRendered, new(generator, _ =>
            {
                foreach (MotionBlurState puff in generator.Move(random)) EmitPuff(puff);
            },
            () => !disposed && generators.Contains(generator) && generator.Alive, () => Remove(generators, generator)));
    }

    private void EmitPuff(MotionBlurState puff)
    {
        puffs.Insert(0, puff);
        SourceBitCreated?.Invoke(SourceParticleList.Flat, new(puff, _ => puff.Move(frames.Length),
            () => !disposed && puffs.Contains(puff) && puff.Alive, () => Remove(puffs, puff)));
    }

    private void RemoveLaser(TurretLaserState laser)
    {
        if (!lasers.Remove(laser)) return;
        SourceBitRemoved?.Invoke(laser);
        Rebuild();
    }

    private void Remove<T>(List<T> list, T item) where T : class
    {
        if (!list.Remove(item)) return;
        SourceBitRemoved?.Invoke(item);
    }

    public override void _Process(double delta) => Rebuild();

    public void Rebuild()
    {
        if (disposed || !IsInsideTree()) return;
        ribbonMesh.ClearSurfaces(); bitMesh.ClearSurfaces();
        Camera3D? camera = GetViewport().GetCamera3D();
        if (camera is null) return;
        Vector2 viewport = GetViewport().GetVisibleRect().Size;
        if (viewport.X <= 0 || viewport.Y <= 0) return;
        Vector2 scale = new(viewport.Y / 240 * 0.625f, viewport.Y / 240);
        // CTurretLaser attaches the core ribbon after the outer one; both sit at the CSpecialDisplay list head.
        foreach (TurretLaserState laser in lasers)
        {
            DrawRibbon(laser, core: true);
            DrawRibbon(laser, core: false);
        }
        int zoom = camera is PlayerFollowCamera follow ? follow.ScriptRig.Zoom.Value :
            (int)Math.Round(Math.Tan(Mathf.DegToRad(camera.Fov) / 2.0) * 4096 * CameraProjection.OriginalAspect);
        int halfProjection = (((512 << 11) / zoom << 12) / (512 * 0x3000 / (240 << 2))) >> 1;
        foreach (MotionBlurState puff in puffs) DrawBit(puff.Position, puff.Scale, puff.Angle, puff.PostScale, puff.Frame, puff.CodeRgb);
        foreach (TurretSteamState vent in steam) DrawBit(vent.Position, vent.Scale, vent.Angle, vent.PostScale, vent.Frame, vent.CodeRgb);

        void DrawBit(FixedVector3 position, short bitScale, short angle, uint postScale, int frameIndex, uint codeRgb)
        {
            if ((uint)frameIndex >= (uint)frames.Length) return;
            Vector3 center = PsxCoordinates.FixedWorldPosition(position);
            float worldDepth = -camera.GlobalBasis.Z.Dot(center - camera.GlobalPosition);
            int depth = SourceDepth(camera, position);
            if (worldDepth <= 0 || depth < halfProjection || depth > FarDepth) return;
            Vector2 logical = camera.UnprojectPosition(center) / scale;
            ThugPingPixel[]? corners = ThugPingProjection.Project(frames[frameIndex], unchecked((ushort)bitScale), angle, depth,
                (int)logical.X, (int)logical.Y, postScale);
            if (corners is null) return;
            bitMesh.SurfaceBegin(Mesh.PrimitiveType.Triangles, frameMaterials[frameIndex]);
            bitMesh.SurfaceSetColor(GodotGlowFlash.SourceColour(codeRgb, 0, brightness));
            foreach (int index in new[] { 0, 1, 2, 1, 3, 2 })
            {
                Vector2 pixel = (new Vector2(corners[index].X, corners[index].Y) + logical - new Vector2((int)logical.X, (int)logical.Y)) * scale;
                bitMesh.SurfaceSetUV(new((index & 1) != 0 ? 0.99f : 0.01f, (index & 2) != 0 ? 0.99f : 0.01f));
                bitMesh.SurfaceAddVertex(camera.ProjectPosition(pixel, worldDepth));
            }
            bitMesh.SurfaceEnd();
        }

        void DrawRibbon(TurretLaserState laser, bool core)
        {
            int count = TurretLaserState.PointCount;
            var projected = new ThugRibbonScreenPoint[count];
            var logical = new Vector2[count];
            var worldDepths = new float[count];
            var normals = new ThugRibbonScreenNormal[count];
            ushort width = core ? TurretLaserState.CoreWidth : TurretLaserState.OuterWidth;
            for (int i = 0; i < count; i++)
            {
                Vector3 center = PsxCoordinates.FixedWorldPosition(laser.Points[i]);
                worldDepths[i] = -camera.GlobalBasis.Z.Dot(center - camera.GlobalPosition);
                logical[i] = camera.UnprojectPosition(center) / scale;
                int depth = SourceDepth(camera, laser.Points[i]);
                projected[i] = new(ThugRibbonProjection.Pack((int)logical[i].X, (int)logical[i].Y), depth, width,
                    depth < NearDepth || depth > FarDepth || worldDepths[i] <= 0);
            }
            ThugRibbonScreenNormal previous = ThugRibbonProjection.Normal(projected[0], projected[1]);
            normals[0] = previous;
            for (int i = 1; i < count - 1; i++)
            {
                ThugRibbonScreenNormal next = ThugRibbonProjection.Normal(projected[i], projected[i + 1]);
                normals[i] = new(unchecked(previous.X + next.X) / 2, unchecked(previous.Y + next.Y) / 2);
                previous = next;
            }
            normals[count - 1] = previous;
            Vector2 previousEdge = Edge(0);
            for (int i = 0; i < count - 1; i++)
            {
                // Source continue retains the prior corner through degenerate segments.
                if (normals[i] == default || normals[i + 1] == default) continue;
                Vector2 nextEdge = Edge(i + 1);
                ribbonMesh.SurfaceBegin(Mesh.PrimitiveType.Triangles, ribbonMaterial);
                Vector2[] corners = [nextEdge, previousEdge, logical[i + 1], logical[i]];
                float[] depths = [worldDepths[i + 1], worldDepths[i], worldDepths[i + 1], worldDepths[i]];
                Color[] colours = [Colors.Black, Colors.Black, Rgb(Colour(i + 1)), Rgb(Colour(i))];
                foreach (int index in new[] { 0, 1, 2, 1, 3, 2, 1, 0, 3, 0, 2, 3 })
                {
                    ribbonMesh.SurfaceSetColor(colours[index]);
                    ribbonMesh.SurfaceAddVertex(camera.ProjectPosition(corners[index] * scale, depths[index]));
                }
                ribbonMesh.SurfaceEnd();
                previousEdge = nextEdge;
            }
            uint Colour(int point) => core ? laser.CoreColours[point] : TurretLaserState.OuterColour;
            Vector2 Edge(int index)
            {
                if (projected[index].Clipped) return logical[index];
                int packed = ThugRibbonProjection.Edge(projected[index], normals[index]);
                return logical[index] + new Vector2(unchecked((short)packed - (short)projected[index].PackedPosition),
                    unchecked((packed >> 16) - (projected[index].PackedPosition >> 16)));
            }
        }
    }

    private static Color Rgb(uint colour) => new((byte)colour / 255f, (byte)(colour >> 8) / 255f, (byte)(colour >> 16) / 255f);

    private static int SourceDepth(Camera3D camera, FixedVector3 position)
    {
        FixedJointTransform rotation = PsxCoordinates.OriginalRotation(camera.GlobalBasis);
        var view = new FixedJointTransform(rotation.M00, rotation.M10, rotation.M20, rotation.M01, rotation.M11, rotation.M21,
            rotation.M02, rotation.M12, rotation.M22, 0, 0, 0);
        return FixedRotation.Transform(view, (position >> 12) - (PsxCoordinates.OriginalWorldPosition(camera.GlobalPosition) >> 12)).Z;
    }

    private void CheckAlive() => ObjectDisposedException.ThrowIf(disposed, this);

    public override void _Notification(int what)
    {
        if (what != NotificationPredelete || disposed) return;
        foreach (TurretLaserState laser in lasers.ToArray()) RemoveLaser(laser);
        foreach (TurretSteamState vent in steam.ToArray()) Remove(steam, vent);
        foreach (SmokeGeneratorState generator in generators.ToArray()) Remove(generators, generator);
        foreach (MotionBlurState puff in puffs.ToArray()) Remove(puffs, puff);
        disposed = true;
        ribbonMesh.Dispose(); bitMesh.Dispose(); ribbonMaterial.Dispose();
        foreach (StandardMaterial3D material in frameMaterials) material.Dispose();
        foreach (ImageTexture texture in frameTextures) texture.Dispose();
    }
}
