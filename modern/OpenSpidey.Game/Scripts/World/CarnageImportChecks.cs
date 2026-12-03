using Godot;
using OpenSpidey.Assets.Archives;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Carnage;
using OpenSpidey.Core.Cameras;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Rendering;
using OpenSpidey.Game.Actors;
using OpenSpidey.Game.Effects;
using OpenSpidey.Game.Player;

namespace OpenSpidey.Game.World;

/// <summary>Genuine L8A5 node3 source314 Carnage through the carnage module factory, real carnage.psx and L8A5_O object models.</summary>
internal static class CarnageImportChecks
{
    public static async Task VerifyAsync(Node3D owner, PkrArchive archive, PsxLibraryRepository repository, ReadOnlyMemory<byte> originalImage,
        GodotThugConfiguration thugs, GodotBlackCatConfiguration blackCat)
    {
        var fixture = new Node3D { Name = "OriginalCarnageProof", TopLevel = true };
        owner.AddChild(fixture);
        // Outside the tree: its _Ready would take the current view and its physics tick needs a player.
        var camera = new PlayerFollowCamera { Name = "CarnageProofCamera" };
        bool objectsLoaded = repository.Loaded.ContainsKey(PsxLibraryRepository.AssetPath("data/L8A5_O.psx"));
        bool texturesLoaded = repository.Loaded.ContainsKey(PsxLibraryRepository.AssetPath("data/L8A5_L.psx"));
        int assertions = 0;
        uint clock = 0x100;
        CameraFocusTarget? globalBoss = null;
        var healthBars = new List<CarnageState>();
        try
        {
            PsxAssetLibrary objects = repository.Load("data/L8A5_O.psx");
            PsxAssetLibrary textures = repository.Load("data/L8A5_L.psx");
            var resources = new GodotCarnageResources(archive, repository, originalImage);
            var configuration = new GodotCarnageConfiguration
            {
                ModelFactory = resources.CreateModel, Light = resources.ReadLight, LightingState = new SourceVertexLightingState(),
                Clock = () => clock, IsSourceCulled = _ => false, CollisionBoxes = resources.CollisionBoxes,
                ObjectMesh = checksum => GodotCarnageResources.CreateObjectMesh(objects, textures.Textures.Concat(objects.Textures).ToArray(), checksum),
                CreateSonicBubbleWobble = random => GodotCarnageResources.CreateSonicBubbleWobble(objects, random),
                CreateSonicBubbleMesh = wobble => GodotCarnageResources.CreateSonicBubble(objects,
                    textures.Textures.Concat(objects.Textures).ToArray(), wobble),
                CreateHealthBar = healthBars.Add, Camera = () => camera,
                SetGlobalBoss = target => globalBoss = target, TryPlayPositionSpeech = (_, _, _, _) => false,
                XaIdle = () => true, XaCooldown = () => 0,
                ShadowTexture = repository.RequireLoaded("shell_dc").Textures.Single(texture => texture.Checksum == 0x9F6CA828),
                SourceShadowCreated = _ => { }, SourceShadowRemoved = _ => { }
            };
            TriggerFile triggers = TriggerFile.Read(archive.Read("data/l8a5_t.trg"));
            TriggerNode sample = triggers.Nodes[3];
            TriggerActorDefinition definition = TriggerActorDefinition.Read(sample);
            Assert(definition.ActorType == CarnageState.Type && definition.Links.SequenceEqual(new ushort[] { 56 }) &&
                definition.Markers.SequenceEqual(new byte[] { 1, 2, 4 }),
                "Untouched L8A5 node3 is the only source314 Carnage: one link to control node56, markers 1/2/4.");

            var registry = new GodotActorRegistry
            {
                Name = "CarnageRegistry", Triggers = triggers, Environment = new(LevelId: 0x805), RandomSource = bound => bound <= 0 ? 0 : 1
            };
            fixture.AddChild(registry); registry.SetPhysicsProcess(false);
            var modules = new GodotActorCodeModules(registry, thugs, blackCat, carnage: configuration);
            modules.RegisterFactories();
            modules.LoadCodeModule(CarnageState.ModuleName);
            registry.Spawn(sample);
            var actor = (GodotCarnageActor)registry.SourceActors(ActorUpdateGroup.Enemy).Single();
            Assert(actor.SourceActorType == CarnageState.Type && actor.State.Health == 3000 && actor.State.MinorRadius == 160 &&
                actor.State.Field21E == 100 && actor.State.AiState == CarnageBrain.Initialising && actor.State.Field35C == 1 &&
                actor.State.Field354 == 241 && actor.State.Field358 == 56 && actor.ItemFlags == 0x482 &&
                actor.Model.SourceHiddenParts == CarnageState.HandHiddenParts && healthBars.SequenceEqual([actor.State]),
                "CCarnage::CCarnage (0x41BB10) seeds health3000, rMinor160, clearance100, bubble phase1/241, the node56 link, hidden hooks 0x44000 and its health bar.");
            Assert(actor.Model.SourcePartCount > 0, "carnage.psx loads a real skinned model for source314.");

            clock += 2;
            actor.Advance();
            MeshInstance3D? bubble = registry.GetChildren().OfType<MeshInstance3D>().SingleOrDefault(node => node.Name == "SonicBubble");
            Assert(actor.State.AiState == CarnageBrain.Initialising && actor.State.AiSubstate == 1 && actor.State.BubblePresent &&
                bubble is GodotSonicBubble && bubble.Mesh!.GetSurfaceCount() > 0 && actor.State.Field35C == 2 && actor.AnimationId == 4 &&
                camera.Ai.Boss.StationaryRadius == 128,
                "The first AI update opens the bubble cycle, builds the L8A5_O 0xE9DD4877 CSonicBubble and runs taunt animation4.");
            Vector3[] wobbleStart = BubblePositions(bubble!);
            GodotCinematicFootprintShadow footprint = actor.GetChildren().OfType<GodotCinematicFootprintShadow>().Single();
            Assert(footprint.IsAlive && footprint.SourceCorners.Count == 4,
                "CCarnage::DoMGSShadow (0x420010) builds one protected Shadow2 footprint from hooks 3, 6, 17 and 13.");
            actor.UpdateShadow(null);
            Assert(!footprint.IsAlive && actor.GetChildren().OfType<GodotCinematicFootprintShadow>().All(node => !node.IsAlive),
                "A null ground Y deletes the footprint quad, matching mFlags bit 0 and field_364 == -1.");

            for (int frame = 0; frame < 16; frame++) { clock += 2; actor.Advance(); }
            Assert(actor.State.Field35C == 4 && actor.State.Field350 == 600 && actor.State.Field354 == 0 && bubble!.Visible,
                "The sonic bubble grows for thirty ticks to its full 600-unit radius.");
            Vector3[] wobbleLater = BubblePositions(bubble!);
            Assert(wobbleStart.Length > 0 && !wobbleStart.SequenceEqual(wobbleLater),
                "CVertexWobble::Move (0x43BB30) rewrites the sonic-bubble SModel vertices the mesh is drawn from.");

            // Full-bubble updates read MechList's collision flags, and this proof scene has no player; park the cycle in phase1.
            actor.State.Field35C = 1;
            actor.State.Field354 = int.MinValue / 2;
            actor.State.Field350 = 0;
            actor.ScriptState.PendingSignals |= 1;
            for (int frame = 0; frame < 400 && actor.State.AiState == CarnageBrain.Initialising; frame++) { clock += 2; actor.Advance(); }
            Assert(actor.State.AiState == CarnageBrain.Selecting && (actor.State.Field218 & 0x200) != 0 &&
                (actor.ScriptState.PendingSignals & 1) == 0 && camera.ScriptRig.Mode == 16 && camera.Ai.Boss.SpinRate == 63 &&
                camera.Ai.Tripod.EaseX == 4 && camera.Ai.Tripod.EaseY == 8 && camera.Ai.Tripod.EaseZ == 4 &&
                globalBoss is not null && ReferenceEquals(globalBoss.Identity, actor),
                "A source signal ends Initialise after the taunt: boss camera mode16, spin63, tripod 4/8/4 and gBossRelated.");

            FixedVector3 start = actor.Body.Position, target = new(0, actor.Body.Position.Y, 0);
            actor.ThrowBlade(start, target);
            SourceActorList bullets = registry.SourceList(ActorUpdateGroup.Bullet);
            var blade = (GodotSymbioteBlade)bullets.SourceOrder.Single();
            Assert(blade.Blade.ControlPoints[0] == start && blade.Blade.ControlPoints[3] == target && blade.Blade.CurveSteps > 1 &&
                blade.GetChildren().OfType<MeshInstance3D>().Single().Mesh!.GetSurfaceCount() > 0,
                "CSymbioteBlade (0x41AE40) builds its curve and the L8A5_O 0x90581B70 model on the source BulletList.");
            clock += 2; bullets.Update();
            Assert(blade.Blade.CurveStep == 2 && blade.Blade.Position == blade.Blade.DerivePosition(2) && !blade.Blade.Dead,
                "CSymbioteBlade_AI (0x41B3A0) walks the Bezier curve from the BulletList update.");
            blade.Free();
            Assert(bullets.Count == 0, "Deleting the blade detaches it from the BulletList.");

            ActorHit hit = new(0, 0, 0, 40, default);
            Assert(actor.Hit(hit) && actor.State.Health == 3000 - (40 * 1024 >> 12) && actor.State.AiState == CarnageBrain.Hurt &&
                actor.State.Field340 == 30,
                "CCarnage::Hit (0x41BD50) at difficulty1 scales damage by 1024/4096 and enters TakeHit.");

            modules.Modules.Unload(CarnageState.ModuleName);
            Assert(!GodotObject.IsInstanceValid(actor) && registry.LiveCount == 0 && GodotObject.IsInstanceValid(bubble) && globalBoss is null,
                "Carnage_RelocatableModuleClear deletes the type314 body; its CSonicBubble stays until level teardown.");

            GD.Print($"Passed {assertions} native Carnage checks: L8A5 source314 module factory, bubble, boss camera, blade and clear.");
            await owner.ToSignal(owner.GetTree(), SceneTree.SignalName.PhysicsFrame);
        }
        finally
        {
            fixture.Free();
            camera.Free();
            if (!objectsLoaded) repository.Unload("data/L8A5_O.psx");
            if (!texturesLoaded) repository.Unload("data/L8A5_L.psx");
        }

        void Assert(bool condition, string evidence)
        { if (!condition) throw new InvalidDataException($"Native Carnage: {evidence}"); assertions++; }

        static Vector3[] BubblePositions(MeshInstance3D node)
        {
            Mesh mesh = node.Mesh ?? throw new InvalidDataException("Sonic bubble has no mesh.");
            return Enumerable.Range(0, mesh.GetSurfaceCount())
                .SelectMany(surface => mesh.SurfaceGetArrays(surface)[(int)Mesh.ArrayType.Vertex].AsVector3Array())
                .ToArray();
        }
    }
}
