using OpenSpidey.Assets.Models;
using OpenSpidey.Assets.Scripting;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Cinematics;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Actors.Venom;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

/// <summary>CVenom ImmediateAttack, StretchGrabChokeDropAttack and WebYankAndPunchAttack plus field_554 hold leaves.</summary>
internal static class VenomAttackTests
{
    public static void Run(Action<bool, string> assert)
    {
        ImmediateKnockdown(assert);
        ImmediateFrontGrab(assert);
        ImmediatePunchConnect(assert);
        ImmediateDropForward(assert);
        StretchMissThenFight(assert);
        StretchGrabAndDrop(assert);
        YankMiss(assert);
        YankPullAndPunch(assert);
        HoldLeaves(assert);
        BrainDispatchDoesNotThrow(assert);
    }

    private static void ImmediateKnockdown(Action<bool, string> assert)
    {
        (VenomState state, Host host) = Rig(64, 0);
        host.PlayerAction = VenomFight.PlayerKnockdown;
        VenomFight.ImmediateAttack(state, host, host);
        assert(state.Substate == 8 && host.Anim == 10 && host.Log.Contains("S33010:0"),
            "ImmediateAttack knockdown plays anim 10, SFX 33010 and waits in substate 8.");
        host.Finished = true;
        VenomFight.ImmediateAttack(state, host, host);
        assert(state.AiState == 32 && state.Substate == 0, "ImmediateAttack knockdown returns to fight mode.");
    }

    private static void ImmediateFrontGrab(Action<bool, string> assert)
    {
        (VenomState state, Host host) = Rig(64, 0);
        PlaceInFront(host);
        VenomFight.ImmediateAttack(state, host, host);
        assert(state.Substate == 3 && host.Anim == 34, "ImmediateAttack facing the player starts the grab clip 34.");
        host.Frame = 2;
        VenomFight.ImmediateAttack(state, host, host);
        assert(state.Substate == 4 && (state.Field218 & 0x4000) != 0 && host.Held == VenomPlayerAi.ImmediateHold &&
            host.PlayerAnim == 183 && host.Log.Exists(entry => entry.StartsWith("PV")),
            "ImmediateAttack grab success installs ImmediateHold, PriorToVenom and player clip 183.");
        host.Finished = true;
        VenomFight.ImmediateAttack(state, host, host);
        assert(state.Substate == 5 && host.Anim == 35 && host.Log.Exists(entry => entry.StartsWith("X")),
            "ImmediateAttack carry finish plays choke clip 35 and a choke XA.");
    }

    private static void ImmediatePunchConnect(Action<bool, string> assert)
    {
        (VenomState state, Host host) = Rig(64, 0);
        PlaceInFront(host);
        host.Body.Angles = host.Body.Angles with { Y = -200 };
        VenomFight.ImmediateAttack(state, host, host);
        assert(state.Substate == 1 && (host.Anim is 17 or 18) && host.Monitors == 1,
            $"ImmediateAttack off-axis starts a punch monitor (anim {host.Anim}).");
        host.Actor.CompletionFlags |= 0x10;
        VenomFight.ImmediateAttack(state, host, host);
        assert(host.Hits.Count == 1 && host.Hits[0].Damage == 30 && host.Hits[0].Flags == 14,
            "ImmediateAttack punch completion hits the player for 30 with flags 14.");
        host.Finished = true;
        VenomFight.ImmediateAttack(state, host, host);
        assert(state.AiState == 32 && state.Substate == 0, "ImmediateAttack punch then returns to fight mode.");
    }

    private static void ImmediateDropForward(Action<bool, string> assert)
    {
        (VenomState state, Host host) = Rig(64, 5);
        host.Finished = true;
        host.LineHit = false;
        VenomFight.ImmediateAttack(state, host, host);
        assert(state.Substate == 6 && host.Anim == 36, "Open space in front chooses drop clip 36.");
        host.Finished = false;
        host.Frame = 26;
        state.Field218 |= 0x4000;
        VenomFight.ImmediateAttack(state, host, host);
        assert(state.Substate == 8 && host.Restored && host.Hits.Count == 1 && host.Hits[0].Damage == 20 &&
            host.PlayerAction == VenomFight.PlayerKnockdown && host.PlayerAnim == 176 && host.PlayerVelocity.Y == -65536,
            "ImmediateAttack drop restores field_554, hits for 20, knockdown clip 176 and a downward push.");
    }

    private static void StretchMissThenFight(Action<bool, string> assert)
    {
        (VenomState state, Host host) = Rig(256, 0);
        VenomFight.StretchGrabChokeDropAttack(state, host, host);
        assert(host.Anim == 26 && state.Substate == 0, "StretchGrab starts clip 26.");
        host.Anim = 26;
        host.Frame = 5;
        VenomFight.StretchGrabChokeDropAttack(state, host, host);
        assert(state.Substate == 1 && host.Log.Contains("S33012:0"), "StretchGrab advances after frame 5 with SFX 33012.");
        host.Los = false;
        VenomFight.StretchGrabChokeDropAttack(state, host, host);
        assert(state.Substate == 2 && state.StretchTimer == 1, "Lost LOS retracts from a one-tick stretch.");
        VenomFight.StretchGrabChokeDropAttack(state, host, host);
        assert(state.StretchTimer == 0 && host.Anim == 29, "Retract below zero plays clip 29 and clears the stretch.");
        host.Finished = true;
        VenomFight.StretchGrabChokeDropAttack(state, host, host);
        assert(state.AiState == 32 && state.Substate == 0, "Stretch miss returns to fight mode.");
    }

    private static void StretchGrabAndDrop(Action<bool, string> assert)
    {
        (VenomState state, Host host) = Rig(256, 1);
        host.Anim = 26;
        host.Ticks = 32;
        host.Player = host.Body.Position + new FixedVector3(10 << 12, 0, 0);
        VenomFight.StretchGrabChokeDropAttack(state, host, host);
        assert(state.Substate == 3 && host.Held == VenomPlayerAi.StretchHold && (state.Field218 & 0x4000) != 0 &&
            state.Field224 == 30,
            "Stretch reaching 32 with the player in range installs StretchHold.");
        state.StretchTimer = 30;
        host.Ticks = 30;
        host.PlayerAnim = 183;
        VenomFight.StretchGrabChokeDropAttack(state, host, host);
        assert(state.StretchTimer == 0 && state.Substate == 4 && host.PlayerAnim == 188 && host.Anim == 27,
            "Stretch choke retracts then plays venom 27 / player 188.");
        host.Finished = true;
        state.Field224 = 0;
        host.PlayerHp = 50;
        VenomFight.StretchGrabChokeDropAttack(state, host, host);
        assert(state.Substate == 5 && host.Restored && host.PlayerAction == VenomFight.PlayerKnockdown &&
            host.PlayerAnim == 172 && (state.Field218 & 0x4000) == 0,
            "Stretch drop with living player restores AI and plays knockdown 172.");
    }

    private static void YankMiss(Action<bool, string> assert)
    {
        (VenomState state, Host host) = Rig(512, 0);
        VenomFight.WebYankAndPunchAttack(state, host, host);
        assert(host.Anim == 23 && state.Substate == 0, "WebYank winds up with clip 23.");
        host.Anim = 23;
        host.Finished = true;
        host.Los = false;
        VenomFight.WebYankAndPunchAttack(state, host, host);
        assert(state.Substate == 4 && host.Anim == 30, "WebYank without LOS plays miss clip 30.");
        host.Finished = true;
        VenomFight.WebYankAndPunchAttack(state, host, host);
        assert(state.AiState == 1 && state.Substate == 0, "WebYank miss returns to wait.");
    }

    private static void YankPullAndPunch(Action<bool, string> assert)
    {
        (VenomState state, Host host) = Rig(512, 0);
        host.Anim = 23;
        host.Finished = true;
        host.Los = true;
        PlaceInFront(host);
        VenomFight.WebYankAndPunchAttack(state, host, host);
        assert(state.Substate == 1 && host.Held == VenomPlayerAi.WebYankHold && state.WebHeld && host.Anim == 24,
            "WebYank with LOS installs WebYankHold, keeps a CWeb flag and plays clip 24.");
        host.Finished = false;
        host.Frame = 4;
        VenomFight.WebYankAndPunchAttack(state, host, host);
        assert(state.Substate == 2 && !state.WebHeld && state.WebReach == 16, "WebYank frame 4 bursts the strand and starts the pull.");
        host.Player = state.AttackHookPosition;
        VenomFight.WebYankAndPunchAttack(state, host, host);
        assert(state.Substate == 3 && host.Anim == 25, "WebYank within 0x200 plays punch clip 25.");
        host.Frame = 5;
        VenomFight.WebYankAndPunchAttack(state, host, host);
        assert(state.Substate == 4 && host.Restored && host.Hits.Count == 1 && host.Hits[0].Damage == 20 &&
            host.PlayerAction == VenomFight.PlayerKnockdown && host.PlayerAnim == 176 && host.PlayerVelocity.Y == -524288,
            "WebYank punch restores AI, hits for 20, knockdown 176 and a hard downward throw.");
    }

    private static void HoldLeaves(Action<bool, string> assert)
    {
        (VenomState state, Host host) = Rig(64, 4);
        host.PlayerFlags = 0x800;
        host.PlayerFinished = true;
        host.PlayerAnim = 183;
        state.HandHookPosition = new(10, 20, 30);
        VenomPlayerHeldAi.ImmediateHold(state, host, host);
        assert((host.PlayerFlags & 0x800) == 0 && host.PlayerAnim == 184 && host.Player == state.HandHookPosition && host.HeldFrame,
            "ImmediateHold clears item 0x800, cycles 183 to 184 and snaps to the hand midpoint.");
        host.Anim = 35;
        host.Frame = 1;
        int before = state.Field3F8;
        VenomPlayerHeldAi.ImmediateHold(state, host, host);
        assert(state.Field3F8 == before - 32, "ImmediateHold subtracts 32 from 0x3F8 during choke clip 35.");

        state.ArmHookPosition = new(1, 2, 3);
        VenomPlayerHeldAi.StretchHold(state, host);
        assert(host.Player == state.ArmHookPosition, "StretchHold snaps to ArmHookPosition.");

        state.Substate = 2;
        state.WebReach = 16;
        state.AttackHookPosition = host.Player + new FixedVector3(0, 0, 100 << 12);
        FixedVector3 previous = host.Player;
        VenomPlayerHeldAi.WebYankHold(state, host, host);
        assert(host.Player != previous, "WebYankHold from substate 2 pulls the player toward the hook.");
    }

    private static void BrainDispatchDoesNotThrow(Action<bool, string> assert)
    {
        foreach (int ai in new[] { 64, 256, 512 })
        {
            (VenomState state, Host host) = Rig(ai, 0);
            host.PlayerAction = VenomFight.PlayerKnockdown;
            new VenomBrain(state, host, new CinematicActorScriptRuntime(
                new ActorScriptCursor(ReadOnlyMemory<byte>.Empty, 0), host, CinematicActorScriptProfile.Venom)).Advance();
            assert(state.AiState is 64 or 256 or 512 or 32 or 1,
                $"CVenom AI state {ai} advances without throwing.");
        }
    }

    private static (VenomState State, Host Host) Rig(int ai, int sub)
    {
        var state = new VenomState(1, 0x604, 2, 0) { AiState = ai, Substate = sub, Health = 600, Field39C = 50 };
        var host = new Host(state) { PlayerHp = 300, PlayerAction = 1, Los = true, Ticks = 2 };
        host.Body.Position = default;
        host.Body.Angles = new(0, 0, 0);
        PlaceInFront(host);
        return (state, host);
    }

    private static void PlaceInFront(Host host) => host.Player = host.Body.Position + new FixedVector3(0, 0, -80 << 12);

    private sealed class Host : IVenomHost, IVenomCombatHost
    {
        private readonly VenomState state;
        public List<string> Log { get; } = [];
        public List<ActorHit> Hits { get; } = [];
        public ushort Anim;
        public short Frame;
        public bool Finished;
        public bool Los = true;
        public bool LineHit;
        public int LineDist = 200;
        public int Ticks = 2;
        public int RandomUsed;
        public uint PlayerAction;
        public short PlayerHp;
        public int Player36C { get; set; }
        public bool Crawl { get; set; }
        public bool WhatIfFlag { get; set; }
        public int PlayerAnim = 183;
        public int PlayerFrame { get; set; }
        public bool PlayerFinished;
        public ushort PlayerFlags;
        public FixedVector3 Player;
        public FixedVector3 PlayerVelocity;
        public bool Restored;
        public bool HeldFrame;
        public int Monitors;
        public VenomPlayerAi? Held;

        public Host(VenomState state) => this.state = state;

        public IVenomCombatHost? Combat => this;
        public ActorBodyMotion Body { get; } = new();
        private ActorProcedureState? actorState;
        public ActorProcedureState Actor => actorState ??= new(Body);
        public ActorProcedureList Procedures { get; } = new();
        public int SurfaceClearance => 100;
        public int AnimationId => Anim;
        public bool AnimationFinished => Finished;
        public int AnimationFrame => Frame;
        public ushort ItemFlags { get; set; } = 0x480;
        public int TriggerNodeCount => 0;
        public TriggerNode TriggerNode(int node) => throw new InvalidOperationException();
        public ushort TriggerNodeTypeCode(int node) => 0;
        public short TriggerNodeSubtype(int node) => 0;
        public IEnumerable<VenomControlSwitch> EnumerateControlSwitches() => [];
        public int LevelId => 0x604;
        public int ElapsedTicks => Ticks;
        public int TimerRelated => 5000;
        public FixedVector3 PlayerPosition => Player;
        public FixedVector3 PrimaryAimTarget => Player;
        public FixedVector3 SecondaryAimTarget => Player;
        public FixedVector3? MechListPosition => Player;
        public bool FastForwardRequested => false;
        public int DifficultyLevel => 2;
        public int LastFootstepSound { get; set; }
        public ThugMessageQueue Messages { get; } = new();
        public int Random(int bound)
        {
            int value = new[] { 0, 1, 2, 3, 1, 0 }[RandomUsed++ % 6];
            return bound > 0 ? value % bound : 0;
        }
        public void PlayPositionalSound(int sound) => Log.Add($"S{sound}:0");
        public void PlayPositionSpeech(int bank, int track, FixedVector3 position) => Log.Add($"X{bank}:{track}:0");
        public bool LineOfSight(FixedVector3 from, FixedVector3 to) => Los;
        public int SwitchState(object? control) => 0;
        public void FlickSwitch(object? control) { }
        public void SetPlayerFocusLockTarget() { }
        public void CreateCompass(FixedVector3 position) { }
        public void SendPulseToNode(int node) { }
        public void AdjustWaterModel(int waterLevel) { }
        public void Die() { }
        public void BuildTransform() { }
        public void RunAnimation(int animation) { Log.Add($"A{animation}:0:-1"); Anim = (ushort)animation; Finished = false; }
        public void CycleAnimation(int animation) => RunAnimation(animation);
        public FixedVector3 TriggerPosition(int node) => default;
        public IReadOnlyList<ushort> TriggerLinks(int node) => [];
        public int GroundHeight(FixedVector3 position, int above, int below, int flags) => 0;
        public void PlayVoice(short bank, short track, short priority) { }
        public bool ConsumeAnimationSignal(CinematicActorSignalSource source) => false;

        public short PlayerHealth => PlayerHp;
        uint IVenomCombatHost.PlayerActionState => PlayerAction;
        int IVenomCombatHost.PlayerField36C => Player36C;
        bool IVenomCombatHost.PlayerCrawling => Crawl;
        byte IVenomCombatHost.PlayerField8E8 => 0;
        byte IVenomCombatHost.PlayerField8E9 => 0;
        public bool WhatIf => WhatIfFlag;
        public int PlayerAnimationId => PlayerAnim;
        public int PlayerAnimationFrame => PlayerFrame;
        public bool PlayerAnimationFinished => PlayerFinished;
        public ushort PlayerItemFlags { get => PlayerFlags; set => PlayerFlags = value; }
        public void SetAnimationFrame(int frame) => Frame = (short)frame;
        public bool WebHeld(bool tug) => false;
        public void BurstWeb(bool tug) { }
        public int TrapWebHookCount() => -1;
        public void SetArmPose(FixedVector3 first, FixedVector3 second) => Log.Add($"P{first.X}:{second.X}");
        public void SendSelfMessage(int code) { }
        public VenomLineHit? LineToItem(FixedVector3 start, FixedVector3 end)
        {
            int length = VenomLineProbe.Length(start, end);
            return LineHit && length > 0 ? new VenomLineHit(LineDist, length) : null;
        }
        public void SetElectrified(bool present) { }
        public void DeleteWeb() => Log.Add("V");
        public FixedVector3 DynamicHookPosition(ActorHook hook) =>
            Body.Position + new FixedVector3(hook.PartIndex << 12, hook.Y << 8, hook.X << 8);
        public void AttachAttackMonitor(int startFrame, uint hookMask, int frameCount, uint completionMask)
        {
            Monitors++;
            Log.Add($"M{startFrame}:{hookMask}:{frameCount}:{completionMask}");
        }
        public void BeginPlayerHold(VenomPlayerAi ai, FixedVector3 direction)
        {
            Held = ai;
            PlayerAnim = 183;
            Log.Add($"PV{direction.X}:{direction.Z}");
        }
        public void EndPlayerHold(ActorHit hit, uint actionState, int playerAnimation, FixedVector3 velocity)
        {
            Restored = true;
            Hits.Add(hit);
            PlayerAction = actionState;
            PlayerAnim = playerAnimation;
            PlayerVelocity = velocity;
            Log.Add($"E{playerAnimation}:{actionState}");
        }
        public void RestorePlayerAi() => Restored = true;
        public void HitPlayer(ActorHit hit) => Hits.Add(hit);
        public void PlayPlayerSingleAnimation(int animation) { PlayerAnim = animation; Log.Add($"PA{animation}"); }
        public void SetPlayerActionState(uint value) => PlayerAction = value;
        public void SetPlayerPosition(FixedVector3 position) => Player = position;
        public void SetPlayerVelocity(FixedVector3 velocity) => PlayerVelocity = velocity;
        public void ApplyPlayerHeldFrame() => HeldFrame = true;
        public void PlaySoundAt(int sound, FixedVector3 position) => Log.Add($"S{sound}:p");
    }
}
