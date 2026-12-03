using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Cops;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;

internal static class CopTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(CopTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.cop.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int index = 0, frames = 0, stopped = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            string mode = test.GetProperty("mode").GetString()!;
            JsonElement expected = test.GetProperty("expected");
            if (mode == "C") Construct(assert, index, Words(test.GetProperty("input")), expected);
            else if (mode == "S") Parameter(assert, index, Words(test.GetProperty("input")), expected);
            else if (mode == "M") AnimationMode(assert, index, Words(test.GetProperty("input")), expected);
            else frames += Ai(assert, index, test, expected, ref stopped);
            index++;
        }
        assert(index == 2709 && frames > 6000 && stopped > 50,
            $"Actual PC CCop fixture keeps constructor, parameter, mode and AI cases ({index} cases, {frames} frames, {stopped} stops).");
        SpriteRingFrames(assert);
    }

    /// <summary>CCop::PlaySounds (0x42ED60) calls the shared CBaddy::MakeSpriteRing (0x403FC0) on the death clips.</summary>
    private static void SpriteRingFrames(Action<bool, string> assert)
    {
        (int Type, int Anim, int Frame, int Z)[] cues =
        [
            (306, 22, 15, 409600), (306, 24, 23, -122880), (320, 24, 28, -204800), (320, 22, 15, 204800)
        ];
        foreach ((int type, int anim, int frame, int z) in cues) Play(type, anim, frame, new(0, 0, z));
        Play(306, 22, 14, null);
        Play(306, 24, 28, null);
        Play(320, 22, 23, null);
        Play(320, 24, 27, null);

        void Play(int type, int anim, int frame, FixedVector3? offset)
        {
            CopState state = new(1, 0x301, 0, 0) { State = 10, Substate = 1 };
            state.SetCopType(type);
            var actor = new ActorProcedureState(new ActorBodyMotion
            {
                Position = new(120000, -80000, 64000), Angles = new(0, 1024, 0)
            });
            var procedures = new ActorProcedureList();
            var host = new Host(state, actor, procedures)
            {
                AnimationId = anim, AnimationFrame = frame, AnimationFinished = 0, ItemFlags = 4, CaptureRing = true
            };
            var brain = new CopBrain(state, actor, procedures, new(new ThugCombatCoordinator()), host, _ => 0);
            Exception? thrown = null;
            try { brain.Advance(1); }
            catch (Exception exception) { thrown = exception; }
            bool called = host.RingOffset is not null;
            assert(thrown is null && host.Events.Count == (offset is null ? 0 : 1) && called == offset.HasValue &&
                (offset is null || host.RingOffset == offset),
                $"CCop PlaySounds type {type} anim {anim} frame {frame} sprite ring threw {thrown?.GetType().Name}: {thrown?.Message}");
            if (offset is null) return;
            var placement = new RingPlacement(-50000);
            int result = ActorSpriteRing.Create(new ActorBodyMotion { Position = host.RingPosition, Angles = host.RingAngles }, offset, placement);
            assert(result == 0 && placement.Queries == 1 && placement.Above == 300 && placement.Below == 600 &&
                placement.Query == host.RingPosition && placement.Particles.Count == 24 &&
                placement.Particles.All(particle => particle.Position.Y == unchecked(-50000 - 0xA000) && particle.AnimationIndex == 1 &&
                    particle.Scale == 512 && particle.ScaleDecay == 32 && particle.ColorDecay == 16 && particle.FrigDeltaZ == 0 &&
                    particle.Velocity.Y == 0),
                $"CBaddy MakeSpriteRing placement for cop type {type} anim {anim} frame {frame}.");
        }
    }

    private sealed class RingPlacement(int ground) : IActorSpriteRingHost
    {
        public int Queries, Above, Below;
        public FixedVector3 Query;
        public List<ActorSpriteRingParticle> Particles { get; } = [];
        public int GroundHeight(FixedVector3 position, int above, int below)
        {
            Queries++; Above = above; Below = below; Query = position;
            return ground;
        }
        public void EmitSprite(ActorSpriteRingParticle particle) => Particles.Add(particle);
    }

    private static void Construct(Action<bool, string> assert, int index, int[] input, JsonElement expected)
    {
        CopState state = new(input[1], 0x301, input[2], 0);
        CopConstruction.Apply(state, () => { });
        long[] events = Longs(expected[4]);
        long[] actual = [0, state.ShadowScale, state.PauseUpdates, state.SourceNode, (ushort)state.SourceNode, state.Field216,
            state.PushValue, state.State, state.MinorRadius, CopState.InitialBehaviorFlags, state.Field370, state.AttackRelatedSnapshot,
            state.SightFar, state.SightVertical, state.SightCone, state.SightNear, state.Field374, state.Damage,
            state.FightClaimDistance, state.Field212, 0];
        bool threw = false;
        try { state.SetCopType(input[0]); }
        catch (ArgumentOutOfRangeException) { threw = true; }
        long[] typed = Longs(expected[expected.GetArrayLength() - 1]);
        bool unknown = expected.GetArrayLength() == 7;
        bool ok = actual.SequenceEqual(events) && threw == unknown && typed[0] == state.Type;
        if (!threw)
            ok &= typed.SequenceEqual(new long[] { state.Type, state.SurfaceClearance, state.AnimationWord294, state.AnimationWord298,
                state.MinorRadius, state.Field370 }) && Longs(expected[5])[1] == (state.IsPolice ? 1 : 2) &&
                Longs(expected[6])[1] == (state.IsPolice ? 0x549328 : 0x549408);
        assert(ok, $"Actual PC CCop constructor case {index}: [{string.Join(',', actual)}] expected [{string.Join(',', events)}].");
    }

    private static void Parameter(Action<bool, string> assert, int index, int[] input, JsonElement expected)
    {
        CopState state = new(0, 0, 0, 0) { CombatFlags = (uint)input[2] };
        state.SetParamByIndexForTest(0x364, 0x360, 0x368, 0x36C, 0x370, 0x374, 7, 0x37C);
        bool threw = false;
        try { state.SetParamByIndex(input[0], input[1]); }
        catch (ArgumentOutOfRangeException) { threw = true; }
        long[] reference = Longs(expected[expected.GetArrayLength() - 1]);
        long[] actual = [state.SightFar, state.SightVertical, state.SightCone, state.SightNear, state.Field370, state.Field374,
            0x378, state.FightClaimDistance, state.Damage, state.CombatFlags];
        assert(actual.SequenceEqual(reference) && threw == (expected.GetArrayLength() == 2),
            $"Actual PC CCop::SetParamByIndex case {index}: [{string.Join(',', actual)}] expected [{string.Join(',', reference)}].");
    }

    private static void AnimationMode(Action<bool, string> assert, int index, int[] input, JsonElement expected)
    {
        CopState state = new(0, 0, 0, 0);
        if (input[0] != 0) state.SetCopType(input[0]);
        state.AnimationWord294 = (uint)input[1];
        state.AnimationWord298 = (uint)input[2];
        List<long> events = [];
        bool threw = false, result = false;
        try { result = state.SetAnimMode(input[3], input[4] != 0, clip => events.AddRange([9, clip, 0, -1])); }
        catch (ArgumentOutOfRangeException) { threw = true; }
        long[] reference = Longs(expected[expected.GetArrayLength() - 1]);
        bool ok = threw == (expected.GetArrayLength() > 1 && Longs(expected[0])[0] == 99);
        if (!threw)
        {
            List<long> flat = [];
            for (int i = 0; i < expected.GetArrayLength() - 1; i++) flat.AddRange(Longs(expected[i]));
            ok &= reference.SequenceEqual(new long[] { result ? 1 : 0, state.AnimationWord294, state.AnimationWord298 }) &&
                  flat.SequenceEqual(events);
        }
        assert(ok, $"Actual PC CCop::SetAnimMode case {index}.");
    }

    private static int Ai(Action<bool, string> assert, int index, JsonElement test, JsonElement expected, ref int stopped)
    {
        JsonElement h = test.GetProperty("header");
        int I(string name) => h.GetProperty(name).GetInt32();
        CopState state = new(7, 0x301, I("snapshot"), 0) { MinorRadius = 0 };
        state.SetCopType(I("type"));
        state.State = I("state"); state.Substate = I("substate"); state.CombatFlags = (uint)I("combat");
        state.BodyFlags = (ushort)I("bodyFlags"); state.AlertTicks = I("alert"); state.Timer328Ticks = I("timer328");
        state.ClosePlayerTicks = I("closeTicks"); state.FightSuppressionTicks = I("suppression"); state.HitKind = I("hitKind");
        state.FightPollInterval = I("poll"); state.ActionCounter = I("counter"); state.PauseUpdates = I("pause");
        state.PathPointIndex = I("pathIndex"); state.ActorPhase = (byte)I("phase"); state.ShadowScale = I("shadow");
        state.Health = (short)I("health"); state.AttackOwnershipFlags = (byte)I("ownership"); state.AttackSlotMask = (byte)I("slotMask");
        state.LastSeenPlayerPosition = new(I("seenX"), I("seenY"), I("seenZ")); state.ActionFlags = (uint)I("actionFlags");
        state.SetParamByIndexForTest(I("vertical"), I("far"), I("cone"), I("near"), 0, 0, 0, I("claim"));
        state.DistanceSampleClock = I("distanceClock"); state.CachedPlayerDistance = I("distance");
        state.SurfaceClearance = (short)I("clearance");
        state.WorkCounter = I("workCounter"); state.AttackSlotCursor = (byte)I("slotCursor"); state.AimPlayerY = I("aimY");
        state.LandingY = I("landingY"); state.SlidePitchRate = I("slidePitch"); state.SlideYawRate = I("slideYaw");
        state.DeathSoundTicks = I("deathSound"); state.YankOscillationTicks = I("yankOsc"); state.WorkDelayCounter = I("workDelay"); state.DeathPulseSent = I("pulseSent") != 0;
        state.SetAnimMode(I("mode"), false, _ => { });
        if (I("mode") == 0) (state.AnimationWord294, state.AnimationWord298) = (0x02010E0D, 3);
        ActorBodyMotion body = new()
        {
            Position = new(I("x"), I("y"), I("z")), Velocity = new(I("vx"), I("vy"), I("vz")), Acceleration = new(301, -503, 701),
            Angles = new(0, (short)I("yaw"), 0), AngularVelocity = new(0, -5, 0), AngularAcceleration = new(0, 2, 0),
            LinearDamping = new(4, 4, 4), AngularDamping = new(4, 4, 4)
        };
        ActorProcedureState actor = new(body) { BehaviorFlags = (uint)I("behavior"), CompletionFlags = (uint)I("completion") };
        ActorProcedureList procedures = new();
        ThugCombatCoordinator shared = new() { OccupiedSlots = (uint)I("sharedSlots") };
        CopCombatCoordinator combat = new(shared);
        CopState other = new(0, 0, 0, 0) { State = I("otherState"), MinorRadius = 0 };
        combat.PrimaryAttacker = I("copGlobal") switch { 1 => state, 2 => other, _ => null };
        combat.FightOwner = I("copList") switch { 1 => state, 2 => other, _ => null };
        Host host = new(state, actor, procedures)
        {
            AnimationId = I("anim"), AnimationFrame = I("frame"), AnimationFinished = (byte)I("finished"), ItemFlags = (ushort)I("itemFlags"),
            HasMessages = I("messages") != 0, RouteFlags = (uint)I("route"), Seed = (uint)I("seed"),
            PlayerSurfaceClearance = (short)I("playerClearance"), HasWeb = I("web") != 0, PlayerWebComboValue = I("playerCombo"),
            PlayerAnimationId = I("playerAnim"), PlayerActionState = I("playerGrabMode"), PlayerYaw = (short)I("playerYaw"), HasJoints = I("joints") != 0, JointOnePitch = (short)I("jointPitch"),
            Player = new(new(I("playerX"), I("playerY"), I("playerZ")), (short)I("playerHealth"), (uint)I("playerFlags"),
                I("unavailable"), I("held") != 0)
        };
        host.PlayerBody = new ActorBodyMotion { Position = host.Player.Position };
        CopBrain brain = new(state, actor, procedures, combat, host, host.Random);
        int[]? hitInput = test.TryGetProperty("hit", out JsonElement hitJson) ? Words(hitJson) : null;
        if (hitInput is not null)
        {
            host.ClosestType = hitInput[8];
            host.Closest = new CopState(0, 0, 0, 0) { AlertTicks = hitInput[9] };
            host.PlayerAnimationId = hitInput[10];
            host.PathHit = new(hitInput[11], hitInput[12], hitInput[13]);
        }
        _ = new CopBrain(other, new ActorProcedureState(new ActorBodyMotion()), new ActorProcedureList(), combat, host, host.Random);
        JsonElement[] frameInputs = test.GetProperty("frames").EnumerateArray().ToArray();
        int frame = 0;
        foreach (JsonElement result in expected.EnumerateArray())
        {
            JsonElement f = frameInputs[frame];
            int F(string name) => f.GetProperty(name).GetInt32();
            host.Events.Clear();
            host.AttackClock = F("clock");
            if (F("finished") >= 0) host.AnimationFinished = (byte)F("finished");
            (host.Los, host.Path, host.Add, host.Next, host.RouteAfter, host.Ground, host.Recover) =
                (F("los"), F("path"), F("add"), F("next") != 0, (uint)F("routeAfter"), F("ground"), F("recover") != 0);
            (host.LosCalls, host.PathCalls, host.AddCalls, host.LaserCalls) = (0, 0, 0, 0);
            host.Laser = F("laser");
            (host.PathCode, host.Struck, host.Strands, host.Grab) = (F("pathCode"), F("struck"), F("strands"), F("grab"));
            List<long[]> reference = result.GetProperty("e").EnumerateArray().Select(Longs).ToList();
            long[]? stop = reference.LastOrDefault(e => e[0] is 97 or 98 or 99);
            Exception? thrown = null;
            bool hitResult = false;
            try
            {
                if (hitInput is null) brain.Advance(F("ticks"));
                else hitResult = brain.Hit(new ActorHit((byte)hitInput[0], 0, hitInput[1], unchecked((ushort)hitInput[2]),
                    new(hitInput[3], hitInput[4], hitInput[5]), (short)hitInput[6], (ushort)hitInput[7]));
            }
            catch (Exception exception) when (exception is NotSupportedException or InvalidOperationException) { thrown = exception; }
            string where = $"Actual PC CCop::AI case {index} frame {frame}";
            if (stop is not null)
            {
                stopped++;
                // 97: the original faulted at stop[1]; the port throws there instead of reading through a null pointer.
                bool matches = thrown is not null && stop[0] switch
                {
                    99 => thrown is InvalidOperationException,
                    97 => thrown is InvalidOperationException && thrown.Message.Contains($"0x{stop[1]:X6}"),
                    _ => thrown is NotSupportedException && thrown.Message.Contains($"0x{stop[1]:X6}")
                };
                long[] snapshot = Snapshot(state, actor, procedures, combat, host, shared);
                long[] expectedSnapshot = stop[2..];
                List<long> events = host.Flat();
                List<long> expectedEvents = reference.TakeWhile(e => e[0] is not (97 or 98 or 99)).SelectMany(e => e).ToList();
                assert(matches && snapshot.SequenceEqual(expectedSnapshot) && events.SequenceEqual(expectedEvents),
                    $"{where} stop: thrown={thrown?.Message}; actual=[{string.Join(',', snapshot)}] expected=[{string.Join(',', expectedSnapshot)}]; events=[{string.Join(',', events)}] expected=[{string.Join(',', expectedEvents)}].");
                return frame + 1;
            }
            long[] actual = Snapshot(state, actor, procedures, combat, host, shared);
            long[] wanted = Longs(result.GetProperty("s"));
            List<long> actualEvents = host.Flat();
            List<long> wantedEvents = reference.SelectMany(e => e).ToList();
            bool resultMatches = hitInput is null || result.GetProperty("r").GetInt32() == (hitResult ? 1 : 0);
            assert(thrown is null && resultMatches && actual.SequenceEqual(wanted) && actualEvents.SequenceEqual(wantedEvents),
                $"{where}: thrown={thrown?.Message}; actual=[{string.Join(',', actual)}] expected=[{string.Join(',', wanted)}]; events=[{string.Join(',', actualEvents)}] expected=[{string.Join(',', wantedEvents)}].");
            frame++;
        }
        return frame;
    }

    private static long[] Snapshot(CopState s, ActorProcedureState actor, ActorProcedureList procedures, CopCombatCoordinator combat,
        Host host, ThugCombatCoordinator shared)
    {
        ActorBodyMotion b = actor.Body;
        List<long> v = [s.State, s.Substate, actor.BehaviorFlags, actor.CompletionFlags, s.CombatFlags, (ushort)s.BodyFlags, s.AlertTicks,
            s.Timer328Ticks, s.ClosePlayerTicks, s.FightSuppressionTicks, s.TurnRate, s.HitKind, s.FightPollInterval,
            s.DistanceSampleClock, s.CachedPlayerDistance, s.ActionCounter, s.PauseUpdates, s.PathPointIndex, s.ActorPhase,
            s.GroundReferenceY, s.GroundHeight, host.RouteFlags, s.AnimationWord294, s.AnimationWord298, (ushort)s.ShadowScale];
        foreach (FixedVector3 vector in new[] { s.ShadowPosition, b.Position, b.Velocity, b.Acceleration, b.LocalVelocity })
            v.AddRange([vector.X, vector.Y, vector.Z]);
        foreach (ActorAngles angles in new[] { b.Angles, b.AngularVelocity, b.AngularAcceleration }) v.AddRange([angles.X, angles.Y, angles.Z]);
        v.AddRange([(ushort)host.AnimationId, (short)host.AnimationFrame, host.AnimationFinished, b.MovementFlags,
            s.LastSeenPlayerPosition.X, s.LastSeenPlayerPosition.Y, s.LastSeenPlayerPosition.Z, (ushort)s.MinorRadius, s.ActionFlags,
            s.AttackOwnershipFlags, s.AttackSlotMask, Role(combat.PrimaryAttacker), Role(combat.FightOwner), (byte)shared.OccupiedSlots,
            host.Node, host.ItemFlags, s.TintColor, s.Transparency, s.DeathPulseSent ? 1 : 0, s.LandingY,
            s.PreviousPosition.X, s.PreviousPosition.Y, s.PreviousPosition.Z, s.DeathSoundTicks, host.JointOnePitch, s.YankOscillationTicks, s.WorkDelayCounter, host.ComboAmount, host.ComboDuration, s.WorkCounter, s.AttackSlotCursor, s.AimPlayerY, host.LaserActive ? 1 : 0, procedures.Count]);
        foreach (IActorProcedure procedure in procedures.SourceOrder)
            v.AddRange([procedure.SourceType, procedure.Flags, procedure switch
            {
                ActorMoveToProcedure move => move.CompletionMask,
                ActorLookAtProcedure look => look.CompletionMask,
                CopStateSwitchMessageProcedure => 0,
                ActorFallProcedure fall => fall.CompletionMask,
                ActorYawRotationProcedure => 0,
                _ => -1
            }]);
        return v.ToArray();

        int Role(CopState? owner) => owner is null ? 0 : ReferenceEquals(owner, s) ? 1 : 2;
    }

    private sealed class Host(CopState state, ActorProcedureState actor, ActorProcedureList procedures) : ICopHost
    {
        private readonly List<long[]> events = [];
        private readonly FixedVector3[] path = Enumerable.Range(0, 6).Select(i => new FixedVector3(100000 + i * 12288, -200000, 300000 + i * 8192)).ToArray();
        public List<long[]> Events => events;
        public uint Seed { get; set; }
        public int Los, Path, Add, Ground, Laser, LosCalls, PathCalls, AddCalls, LaserCalls, PathCode = 1, Struck;
        public bool HasJoints { get; set; }
        public short JointOnePitch { get; set; }
        public bool LaserActive;
        public bool Next, Recover;
        public uint RouteAfter;
        public int Node { get; private set; } = 7;
        public int AttackClock { get; set; }
        public ThugPlayerState Player { get; set; }
        public short PlayerSurfaceClearance { get; set; }
        public ActorBodyMotion? PlayerBody { get; set; }
        public int AnimationId { get; set; }
        public int AnimationFrame { get; set; }
        public byte AnimationFinished { get; set; }
        public ushort ItemFlags { get; set; }
        public bool HasMessages { get; set; }
        public uint RouteFlags { get; set; }

        public List<long> Flat() => events.SelectMany(e => e).ToList();
        private void Event(params long[] values) => events.Add(values);
        public int Random(int bound)
        {
            Seed = unchecked(Seed * 1103515245u + 12345u);
            int result = (int)((Seed >> 16) & 0x7FFF) % bound;
            Event(8, bound, result);
            return result;
        }
        public void Neutralize() => actor.Neutralize(procedures);
        public void CycleAnimation(ushort clip, sbyte direction = 1) { AnimationId = clip; AnimationFinished = 0; Event(10, clip, direction); }
        public void RunAnimation(ushort clip, int from = 0, int to = -1) { AnimationId = clip; AnimationFrame = from; AnimationFinished = 0; Event(9, clip, from, to); }
        public int SetHeight(bool initial, int above, int below) { Event(14, initial ? 1 : 0, above, below); return 0; }
        public void BuildTransform() => Event(1);
        public void ProcessMessages() => Event(2);
        public int GroundHeight(FixedVector3 p, int above, int below, int flags) { Event(3, p.X, p.Y, p.Z, above, below, flags); return Ground; }
        public bool GetNextWaypoint()
        {
            Event(15, Next ? 1 : 0);
            if (Next) { Node++; RouteFlags = RouteAfter; }
            return Next;
        }
        public FixedVector3 WaypointPosition() { Event(16, Node); return new(100000 + Node * 40960, -200000, 300000 - Node * 20480); }
        public FixedVector3 GetPathPoint(int index) => index == 0 ? state.LastSeenPlayerPosition : path[index];
        public bool LineOfSight(FixedVector3 a, FixedVector3 b)
        {
            int result = (Los >> LosCalls++) & 1;
            Event(13, a.X, a.Y, a.Z, b.X, b.Y, b.Z, 0, 0, result);
            return result != 0;
        }
        public int PathCheck(FixedVector3 a, FixedVector3 b, int clearance, bool flag)
        {
            int result = ((Path >> PathCalls++) & 1) != 0 ? PathCode : 0;
            Event(12, a.X, a.Y, a.Z, b.X, b.Y, b.Z, 0, clearance, flag ? 1 : 0, result);
            return result;
        }
        public bool AddPointToPath(FixedVector3 point, int argument)
        {
            int result = (Add >> AddCalls++) & 1;
            Event(17, point.X, point.Y, point.Z, argument, result);
            if (result != 0 && state.PathPointIndex < 5) path[++state.PathPointIndex] = point;
            return result != 0;
        }
        public FixedVector3 GetWaypointNearTarget(FixedVector3 t, int radius, byte phase)
        {
            Event(21, t.X, t.Y, t.Z, radius, phase);
            return new(t.X + phase * 4096, t.Y, t.Z - phase * 8192);
        }
        public void SendSignal() => Event(18);
        public void ApplyHit(byte flags, short damage) => Event(19, flags, damage, 0, 0, 0);
        public void WarnOtherCops() => Event(20);
        public void PlayPositionSound(ushort sound, FixedVector3 p, int pitch) => Event(11, sound, p.X, p.Y, p.Z, pitch);
        public bool CaptureRing;
        public FixedVector3? RingOffset;
        public FixedVector3 RingPosition;
        public ActorAngles RingAngles;
        public void MakeSpriteRing(FixedVector3 o)
        {
            Event(22, o.X, o.Y, o.Z);
            if (!CaptureRing) return;
            RingOffset = o;
            RingPosition = actor.Body.Position;
            RingAngles = actor.Body.Angles;
        }
        public int DrawLaserSite(bool checkPlayer)
        {
            int result = (Laser >> LaserCalls++) & 1;
            Event(24, checkPlayer ? 1 : 0);
            if (result != 0) LaserActive = true;
            return result;
        }
        public void ClearLaser()
        {
            if (!LaserActive) return;
            Event(25);
            LaserActive = false;
        }
        public void ApplyPlayerHit(byte flags, short damage) => Event(26, flags, damage);
        public void SendSelfMessage(int code) => Event(28, code);
        public void StartAttackMonitor(int startFrame, int attackMask, int frameCount, uint completionMask) =>
            Event(29, startFrame, attackMask, frameCount, completionMask);
        public void NotifyKill(int actorType) => Event(40, actorType & 0xFFFF);
        public IThugInjuryBody? StruckGameObject(int first, int second)
        {
            Event(41, first, second, Struck);
            return Struck == 0 ? null : new Body(Struck);
        }
        public void ElasticCollision(IThugInjuryBody target, FixedVector3 v, int duration) => Event(42, target.Type, v.X, v.Y, v.Z, duration);
        public void PlayGlobalSound(ushort sound, int volume, int pan) => Event(43, sound, volume, pan);
        public void KillShadow() => Event(44);
        public void SendDeathPulse() => Event(45);
        public void ApplyFallPose(bool police) => Event(46, police ? 1 : 2);
        public void MarkDead() { }
        public bool HasWeb;
        public int Grab;
        public int PlayerActionState { get; set; }
        public short PlayerYaw { get; set; }
        public bool GrabUpdate(ref FixedVector3 position, ref short yaw)
        {
            Event(49, position.X, position.Y, position.Z, yaw, Grab);
            if (Grab != 0) { position = new(position.X + 3, position.Y, position.Z - 3); yaw = (short)(yaw + 5); }
            return Grab != 0;
        }
        public int Strands, ComboAmount, ComboDuration;
        public int PlayerWebComboValue { get; set; }
        public IThugTrapWeb? RecoverTrapWeb() => HasWeb ? new Web(this) : null;
        public void SetPlayerWebCombo(int duration, int amount) => (ComboDuration, ComboAmount) = (duration, amount);
        private sealed class Web(Host host) : IThugTrapWeb
        {
            public int StrandCount => host.Strands;
            public void Burst() => host.Event(48);
        }
        public int ClosestType;
        public CopState? Closest;
        public FixedVector3 PathHit;
        public int PlayerAnimationId { get; set; }
        public CopState? FindClosest(int actorType) { Event(47, actorType); return actorType == ClosestType ? Closest : null; }
        public void SendMessage(CopState target, int code) => Event(28, code);
        public int PathCheckWithHit(FixedVector3 a, FixedVector3 b, int clearance, bool flag, out FixedVector3 hit)
        {
            int result = ((Path >> PathCalls++) & 1) != 0 ? PathCode : 0;
            Event(12, a.X, a.Y, a.Z, b.X, b.Y, b.Z, 1, clearance, flag ? 1 : 0, result);
            hit = PathHit;
            return result;
        }
        public FixedVector3 GetThrowPoint(int index) => new(100000 + index * 20480, -200000 + index * 4096, 300000 - index * 12288);
        private sealed record Body(int Type) : IThugInjuryBody;
        public ActorBodyMotion? RecoverAcknowledgeTarget() { Event(23, Recover ? 1 : 0); return Recover ? PlayerBody : null; }
    }

    private static int[] Words(JsonElement value) => value.EnumerateArray().Select(item => item.GetInt32()).ToArray();
    private static long[] Longs(JsonElement value) => value.EnumerateArray().Select(item => item.GetInt64()).ToArray();
}
