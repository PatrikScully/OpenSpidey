using Godot;
using OpenSpidey.Assets.Archives;
using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Turret;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Rendering;
using OpenSpidey.Game.Actors;
using OpenSpidey.Game.Effects;

namespace OpenSpidey.Game.World;

/// <summary>L8A2 (0x802) source325 turret through the turret module factory: construction, AI, laser, death and debris.</summary>
internal static class TurretImportChecks
{
    public static async Task VerifyAsync(Node3D owner, PkrArchive archive, PsxLibraryRepository repository, ReadOnlyMemory<byte> originalImage,
        GodotThugConfiguration thugs, GodotBlackCatConfiguration blackCat)
    {
        var fixture = new Node3D { Name = "OriginalTurretProof", TopLevel = true };
        owner.AddChild(fixture);
        int assertions = 0;
        uint clock = 0x100;
        var random = new GameRandom(0x4E49F0);
        var resources = new GodotTurretResources(repository, originalImage);
        GodotTurretEffects effects = GodotTurretEffects.Create(archive.Read("data/bits.psx"), random.Next);
        fixture.AddChild(effects);
        var sounds = new List<(ushort Sound, uint Handle)>();
        var stopped = new List<uint>();
        var explosions = new List<ExplosionModelParameters>();
        var pulses = new List<ushort>();
        GodotActorRegistry? currentRegistry = null;
        var debrisConfiguration = new GodotTurretDebrisConfiguration
        {
            DebrisMesh = resources.CreateDebrisMesh, Clock = () => clock, Random = random.Next, Effects = () => effects
        };
        var configuration = new GodotTurretConfiguration
        {
            ModelFactory = resources.CreateModel, Light = resources.ReadLight, LightingState = new SourceVertexLightingState(),
            Clock = () => clock, IsSourceCulled = _ => false, Random = random.Next, PlayerProvider = () => null,
            Hooks = () => resources.ReadHooks(2), PoseLinks = () => resources.ReadPoseLinks(2), Effects = () => effects,
            PlayPositionSound = (sound, _) => { uint handle = (uint)(sounds.Count + 1); sounds.Add((sound, handle)); return handle; },
            StopSound = stopped.Add, IgnoreSphereRadius = () => false, CreateExplosion = explosions.Add,
            SpawnDebris = state => currentRegistry!.Adopt(GodotTurretDebrisActor.Create(state, currentRegistry, debrisConfiguration))
        };
        try
        {
            TriggerFile triggers = TriggerFile.Read(archive.Read("data/l8a2_t.trg"));
            TriggerNode? sample = null;
            foreach (TriggerNode node in triggers.Nodes)
            {
                if (node.Id == 0) continue;
                try
                {
                    if (TriggerActorDefinition.Read(node).ActorType == TurretState.Type) { sample = node; break; }
                }
                catch (InvalidDataException) { }
            }
            Assert(sample is not null, "Untouched L8A2 carries at least one authored source325 turret record.");
            (GodotActorRegistry registry, GodotActorCodeModules modules) = Scene(triggers);
            currentRegistry = registry;
            bool rejected = false;
            try { registry.Spawn(sample!); }
            catch (InvalidOperationException) { rejected = true; }
            Assert(rejected && registry.LiveCount == 0,
                "An unloaded turret module rejects its factory and unwinds the CBaddy count.");
            modules.LoadCodeModule(TurretState.ModuleName);
            registry.Spawn(sample!);
            var actor = (GodotTurretActor)registry.SourceActors(ActorUpdateGroup.Enemy).Single();
            Assert(actor.SourceActorType == TurretState.Type && actor.State.Health == 10 && actor.MinorRadius == 0x80 &&
                (actor.State.CombatFlags & 0x10200) != 0 && actor.Model.SourcePartCount == 2,
                "The genuine CTurret constructor on 0x802 seeds health, radius, combat flags and loads the two-part turret.psx.");
            registry.ReceivePulse = pulses.Add;

            for (int frame = 0; frame < 4; frame++) { clock += 2; actor.Advance(); }
            Assert(actor.State.AnimationStarted && (actor.ItemFlags & 4) != 0 && actor.State.Subpattern == 1 &&
                actor.HasJoints && (actor.State.TargetFlags & 0x1C) == 0 && actor.Laser is null && sounds.Count == 0,
                "Without gPlayer the AI waits in subpattern1 and allocates the 0x559870 pose without a laser.");

            actor.State.Subpattern = 3; actor.State.LaserOn = true; actor.State.Counter = 0;
            actor.State.SweepStart = actor.Body.Position + new FixedVector3(0, 0, 0x800000);
            actor.State.SweepStep = new(4096, 0, 0);
            clock += 2; actor.Advance();
            TurretLaserState laser = actor.Laser ?? throw new InvalidDataException("Native turret: laser missing.");
            Assert(effects.Contains(laser) && sounds.Count == 1 && sounds[0].Sound == 0x81C3 && actor.State.LaserSound == sounds[0].Handle &&
                laser.Updated && laser.Points[0] == actor.HookPosition(1),
                "Turning the laser on builds CTurretLaser, loops sound 0x81C3 and anchors the beam at hook1.");
            laser.Move();
            Assert(laser.Alive, "A laser repositioned since the previous Move survives it.");
            actor.State.LaserOn = false; actor.State.Subpattern = 1;
            clock += 2; actor.Advance();
            Assert(actor.Laser is null && !effects.Contains(laser) && stopped.SequenceEqual([sounds[0].Handle]) && actor.State.LaserSound == 0,
                "Turning the laser off deletes it and stops the 0x340 loop.");

            Assert(actor.Hit(new ActorHit(2, 0, 0, 50, default)) && actor.State.Health == 10,
                "CTurret::Hit ignores contacts without flag4.");
            Assert(actor.Hit(new ActorHit(4, 0, 0, 10, default)) && actor.State.IsDead && actor.Lifecycle.Phase == ActorLifePhase.Dead &&
                explosions.Count == 3 && explosions.All(e => e.ModelName == "expgrnd" && e.InitialScale == 2250) &&
                sounds.Count == 2 && sounds[1].Sound == 0x81C2 && pulses.SequenceEqual(actor.Definition.Links),
                "A lethal flag4 hit spawns three expgrnd explosions, plays 0x81C2 and dies through CBaddy::Die(0) with its death pulse.");
            GodotTurretDebrisActor[] debris = registry.SourceActors(ActorUpdateGroup.Enemy).OfType<GodotTurretDebrisActor>().ToArray();
            GodotTurretDebrisActor chunk = debris.Single(item => item.Chunk is not null), turretBase = debris.Single(item => item.Base is not null);
            Assert(debris.Length == 2 && chunk.SourceActorType == 401 && chunk.Chunk!.Velocity.Y == -131072 &&
                turretBase.Base!.Position == actor.HookPosition(2) && chunk.SourceMesh.Mesh is not null && turretBase.SourceMesh.Mesh is not null,
                "Death leaves a type401 CTurretChunk (model1, thrown up) and a CTurretBase (model0) at hook2.");
            int before = effects.Count;
            for (int frame = 0; frame < 6; frame++) { clock += 2; chunk.Advance(); turretBase.Advance(); }
            Assert(effects.Count == before + 6 && turretBase.Base!.Age == 12 && chunk.Chunk!.Position.Y < actor.Body.Position.Y,
                "CTurretBase vents one CTurretSteam per update while the chunk climbs.");

            modules.Modules.Unload(TurretState.ModuleName);
            Assert(!GodotObject.IsInstanceValid(actor), "Turret_RelocatableModuleClear deletes the type325 body.");
            registry.Free();
            GD.Print($"Passed {assertions} native turret checks: L8A2 module factory, construction, AI, laser, death and debris.");
            await owner.ToSignal(owner.GetTree(), SceneTree.SignalName.PhysicsFrame);
        }
        finally { fixture.Free(); }

        (GodotActorRegistry, GodotActorCodeModules) Scene(TriggerFile triggers)
        {
            var registry = new GodotActorRegistry
            {
                Name = "TurretRegistry802", Triggers = triggers, Environment = new(LevelId: 0x802)
            };
            fixture.AddChild(registry); registry.SetPhysicsProcess(false);
            var modules = new GodotActorCodeModules(registry, thugs, blackCat, turret: configuration);
            modules.RegisterFactories();
            return (registry, modules);
        }

        void Assert(bool condition, string evidence)
        { if (!condition) throw new InvalidDataException($"Native turret: {evidence}"); assertions++; }
    }
}
