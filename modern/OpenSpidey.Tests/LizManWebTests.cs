using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.LizMan;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

/// <summary>CLizMan::GetTrapped, GetYankedBySpidey and ProcessMessages web cases recovered from SpideyPC.</summary>
internal static class LizManWebTests
{
    public static void Run(Action<bool, string> assert)
    {
        TrapBurst(assert);
        TrapRelease(assert);
        YankLanding(assert);
        YankClearLaunch(assert);
        WhipAlongPath(assert);
        MessageTrapBurst(assert);
        MessageYankClear(assert);
        BrainDispatch(assert);
        Backpedal(assert);
    }

    private static void Backpedal(Action<bool, string> assert)
    {
        var state = Fresh(9);
        var host = new Host(state);
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        LizManFight.Backpedal(state, host);
        assert(state.Substate == 1 && host.Animation == 0xC,
            "BackpedalPlease plays anim 0xC and starts the retreat step.");
        LizManAnimationFollowOn.PendingAnimation = 12;
        LizManFight.Backpedal(state, host);
        assert(state.State == 25 && state.Substate == 0,
            "BackpedalPlease returns to the fight probe once the follow-on fires.");
    }

    private static void TrapBurst(Action<bool, string> assert)
    {
        var state = Fresh(14);
        var host = new Host(state) { TrapStrands = 4 };
        var ownership = new LizManAttackOwnership { GlobalLizMan = host.AttackIdentity };
        state.Field39C = 1;
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        LizManWeb.GetTrapped(state, ownership, host);
        assert(state.Substate == 1 && host.Animation == 0x12 && ownership.GlobalLizMan is null && host.SwitchMessage == 14,
            "GetTrapped substate 0 warns, clears ownership and plays anim 0x12.");
        LizManAnimationFollowOn.PendingAnimation = 18;
        LizManWeb.GetTrapped(state, ownership, host);
        assert(state.Substate == 2 && state.Field1F8 == 5 && state.Field378 == 0,
            "GetTrapped waits for follow-on before polling the trap web.");
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        for (int i = 0; i < 5; i++) LizManWeb.GetTrapped(state, ownership, host);
        assert(state.Substate == 2 && state.Field378 == 4 && state.Field1F8 == 5,
            "GetTrapped latches strand growth and refreshes the poll timer.");
        host.TrapStrands = 4;
        for (int i = 0; i < 5; i++) LizManWeb.GetTrapped(state, ownership, host);
        assert(state.Substate == 3, "GetTrapped advances once strand count stabilizes.");
        LizManWeb.GetTrapped(state, ownership, host);
        assert(state.State == 25 && state.Substate == 0 && host.BurstTrap,
            "GetTrapped bursts the trap web and returns to the fight probe.");
    }

    private static void TrapRelease(Action<bool, string> assert)
    {
        var state = Fresh(14);
        state.Substate = 2;
        state.Field1F8 = 1;
        state.Field378 = 0;
        var host = new Host(state) { TrapStrands = null };
        LizManWeb.GetTrapped(state, new LizManAttackOwnership(), host);
        assert(state.Substate == 3, "Missing trap web ends the struggle wait.");
    }

    private static void YankLanding(Action<bool, string> assert)
    {
        var state = Fresh(10);
        state.Health = 40;
        state.Field1F8 = 0;
        var host = new Host(state) { HeightResult = 0 };
        LizManWeb.GetYanked(state, new LizManAttackOwnership(), host);
        assert(state.Substate == 1 && host.Animation == 0x14 && host.SwitchMessage == 19,
            "GetYanked entry plays anim 0x14 and arms message 19.");
        LizManWeb.GetYanked(state, new LizManAttackOwnership(), host);
        assert(state.State == 11 && state.Substate == 2 && host.Animation == 0xE,
            "Zero yank duration lands into state 11 recovery.");
    }

    private static void YankClearLaunch(Action<bool, string> assert)
    {
        var state = Fresh(3);
        state.Health = 80;
        var host = new TugHost(state) { PathCode = 0 };
        bool ok = LizManWebTug.TugImpulse(state, host.Actor, new(100, 0, 0), null, host);
        assert(ok && state.State == 10 && state.Substate == 0 && state.Field1F8 == 666 && state.Health == 30,
            "Clear TugImpulse launches GetYanked with Field1F8=666 and subtracts 50 health.");
    }

    private static void WhipAlongPath(Action<bool, string> assert)
    {
        var state = Fresh(3);
        state.Health = 90;
        var host = new TugHost(state);
        var path = Enumerable.Range(0, 8).Select(i => new FixedVector3(i * 1000, 200, 0)).ToArray();
        bool ok = LizManWebTug.TugImpulse(state, host.Actor, new(100, 0, 0), path, host);
        assert(ok && state.State == 12 && state.Health == 40 && host.ThrowPoints is { Count: 8 },
            "Path TugImpulse enters GetWhipped and replaces throw points.");
        var webHost = new Host(state) { HeightResult = 0 };
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        LizManWeb.GetWhipped(state, webHost);
        assert(state.Substate >= 1, "GetWhipped begins dragging along the throw path.");
    }

    private static void MessageTrapBurst(Action<bool, string> assert)
    {
        var state = Fresh(3);
        state.BehaviorFlags = 0;
        var host = new Host(state) { TrapStrands = 2 };
        var queue = new ThugMessageQueue();
        queue.Enqueue(new ThugMessage(0xE));
        LizManMessages.Process(state, queue, host);
        assert(host.BurstTrap && state.State == 3, "Message 0xE bursts the trap web when BehaviorFlags bit 0x40 is clear.");
    }

    private static void MessageYankClear(Action<bool, string> assert)
    {
        var state = Fresh(10);
        state.Field33C = 5;
        state.BehaviorFlags = 0x20;
        var host = new Host(state);
        host.Body.Angles = host.Body.Angles with { X = 40 };
        host.Body.Position = new(0, 1000, 0);
        var queue = new ThugMessageQueue();
        queue.Enqueue(new ThugMessage(0x13));
        LizManMessages.Process(state, queue, host);
        assert(host.Body.Angles.X == 0 && state.Field33C == 0 && (state.BehaviorFlags & 0x20) == 0 &&
            host.Body.Position.Y == unchecked(1000 + 6144 * 5),
            "Message 0x13 clears yank bob pitch/height and BehaviorFlags bit 0x20.");
    }

    private static void BrainDispatch(Action<bool, string> assert)
    {
        var state = Fresh(14);
        var host = new Host(state);
        LizManAnimationFollowOn.PendingAnimation = 0xFFFF;
        var brain = new LizManBrain(state, new LizManStateFlags(), new LizManAttackOwnership(), host);
        brain.Advance();
        assert(state.State == 14 && state.Substate == 1 && (state.CombatFlags & 0x20) != 0,
            "CLizMan::AI state 14 runs GetTrapped instead of throwing.");
        state = Fresh(10);
        state.Health = 30;
        host = new Host(state);
        brain = new LizManBrain(state, new LizManStateFlags(), new LizManAttackOwnership(), host);
        brain.Advance();
        assert(state.State == 10 && state.Substate == 1,
            "CLizMan::AI state 10 runs GetYankedBySpidey instead of throwing.");
    }

    private static LizManState Fresh(int ai) => new(1, 0x503, 0, 0)
    {
        State = ai, Substate = 0, Health = 40, Field398 = 0x3C000, Field380 = 3
    };

    private sealed class Host : ILizManWebHost, ILizManMessageWebHost
    {
        public Host(LizManState state)
        {
            State = state;
            Actor = new(new ActorBodyMotion
            {
                Position = new(100, 200, 300), Angles = default,
                LinearDamping = new(1, 1, 1), AngularDamping = new(1, 1, 1)
            });
        }

        public LizManState State { get; }
        public ActorProcedureState Actor { get; }
        public ActorProcedureList Procedures { get; } = new();
        public ActorBodyMotion Body => Actor.Body;
        public object AttackIdentity { get; } = new();
        public int Animation { get; private set; }
        public int AnimationId => Animation;
        public int AnimationFrame => 0;
        public bool AnimationFinished => true;
        public ushort ItemFlags { get; set; }
        public int ElapsedTicks => 1;
        public int AttackClock => 20;
        public int TotalTime => 1000;
        public FixedVector3 PlayerPosition => new(0, 200, 0);
        public bool HasMessages => false;
        public bool HasLinkedClimbNode => false;
        public short PlayerHealth => 40;
        public byte PlayerUnavailable => 0;
        public bool PlayerIsDead => false;
        public int PlayerDistance => 500;
        public int PlayerActionState => 0;
        public int PlayerAnimationId => 0;
        public uint RouteFlags { get; set; }
        public int ShadowGroundY { get; set; }
        public int? TrapStrands { get; set; }
        public bool BurstTrap { get; private set; }
        public bool BurstTug { get; private set; }
        public int SwitchMessage { get; private set; } = -1;
        public int HeightResult { get; set; }
        public bool HasJoints => false;
        public FixedVector3 WaypointPosition(int node) => default;
        public FixedVector3 PathPointPosition(int index) => default;
        public void EnsureMatrixFacing() { }
        public void ClearClimbFacing() { }
        public bool DetermineFightState() => false;
        public bool WaypointHasLinks(int node) => false;
        public void RunTimer(ref int ticks) { }
        public void AttachStateSwitchMessage(int message) => SwitchMessage = message;
        public IThugTrapWeb? RecoverTrapWeb(bool tug) =>
            TrapStrands is { } strands ? new Web(strands, () => { if (tug) BurstTug = true; else BurstTrap = true; }) : null;
        public IThugInjuryBody? StruckPlayer() => null;
        public void HitStruckBody(IThugInjuryBody body, ActorHit hit) { }
        public short GetJointRoll(int index) => 0;
        public void SetJointRoll(int index, short roll) { }
        public void ApplyWebWrapPose() { }
        public bool TryAdvanceWaypoint() => false;
        public int GroundHeight(FixedVector3 position, int above, int below, int flags) =>
            HeightResult < 0 ? -1 : unchecked(position.Y + (State.SurfaceClearance << 12));
        public int SetHeight(bool initial, int above, int below) => HeightResult;
        public void RunAnimation(int animation) => Animation = animation;
        public void CycleAnimation(int animation) => Animation = animation;
        public void Neutralize() { }
        public void BuildTransform() { }
        public void ProcessMessages() { }
        public void UpdateFootstepBits() { }
        public void PlaySounds() { }
        public ActorBodyMotion? RecoverPlayerBody() => null;
        public void SetAnimationFrame(int frame) { }
        public void KillShadow() { }
        public int ScanNearbyNodesForJumpTarget() => 0;
        public FixedVector3 TriggerPosition(int node) => default;
        public void PlayPositionalSound(int id) { }
        public void PlaySoundAt(int id, FixedVector3 position) { }
        public int Random(int bound) => 0;
        public void SendSelfMessage(int code) { }
        public void NotifyKill(int actorType) { }
        public bool RunDeathStage(int stage) => false;
        public bool LineOfSight(FixedVector3 from, FixedVector3 to) => true;
        public int PathCheck(FixedVector3 from, FixedVector3 to) => 0;
        public bool AddPointToPath(FixedVector3 point, int distanceLimit) => true;
        public void SendSignal() { }
        public IEnumerable<LizManWarnCandidate> OtherLizMen() => [];
        public void SendMessage(object target, int code) { }
        public FixedVector3? RecoverSenderPosition(object? handle) => null;
        public ActorPathCheckResult PathCheckWithHit(FixedVector3 from, FixedVector3 to) => new(0, to);
        public FixedVector3 SampleHook(int part) => Body.Position;
        public void SpawnSpit(FixedVector3 position, short pitch, short yaw, int speed, int parameter) { }
        public void AttachPlayerLook(uint completionMask, int rate, int tolerance) { }
        public void AttachMove(FixedVector3 destination, int speed, int turn, int tolerance, uint completionMask) { }
        public void AttachAttackMonitor(int startFrame, uint hookMask, int frameCount, uint completionMask) { }
        public bool TryGetCombatant(object identity, out LizManCombatant combatant)
        {
            combatant = default;
            return false;
        }
        public void PulseClaw(int part) { }
        public bool TryBeginTailGrab(FixedVector3 contact, FixedVector3 direction) => false;
        public void MarkPlayerBite() { }
        public void HitPlayer(ActorHit hit) { }
        public FixedVector3 GetThrowPoint(int index) =>
            new(unchecked(Body.Position.X + index * 1000), Body.Position.Y, Body.Position.Z);

        private sealed class Web(int strands, Action burst) : IThugTrapWeb
        {
            public int StrandCount => strands;
            public void Burst() => burst();
        }
    }

    private sealed class TugHost : ILizManWebTugHost
    {
        public TugHost(LizManState state)
        {
            State = state;
            Actor = new(new ActorBodyMotion
            {
                Position = new(100, 200, 300), LinearDamping = new(1, 1, 1), AngularDamping = new(1, 1, 1)
            });
        }

        public LizManState State { get; }
        public ActorProcedureState Actor { get; }
        public int PathCode { get; set; }
        public IReadOnlyList<FixedVector3>? ThrowPoints { get; private set; }
        public int PathCheckWithHit(FixedVector3 from, FixedVector3 to, int clearance, out FixedVector3 hit)
        {
            hit = to;
            return PathCode;
        }
        public bool AddPointToPath(FixedVector3 point, int argument) => true;
        public void Neutralize() { }
        public void LookAtPoint(FixedVector3 point, uint completionMask, int rate, int tolerance) { }
        public void ReplaceThrowPoints(IReadOnlyList<FixedVector3> points) => ThrowPoints = points;
    }
}
