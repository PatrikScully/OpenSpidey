using OpenSpidey.Core.Actors.Cinematics;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.DocOck;

/// <summary>A (bank, slot) Redbook XA pair from one of the CDocOc/CSuperDocOck speech tables.</summary>
public readonly record struct OckSpeech(int Bank, int Slot);

public interface IDocOckHost : IOckCommandHost
{
    int Difficulty { get; }
    int Random(int bound);
    /// <summary>SFX_PlayPos at this body.</summary>
    void PlayPositionalSound(int sound);
    /// <summary>Redbook_XAPlayPos (0x479D30) at this body with priority 0.</summary>
    void PlayPositionSpeech(int bank, int slot);
    /// <summary>byte_682770, set while a Redbook XA is playing.</summary>
    bool SpeechBusy { get; }
    /// <summary>MechList != null.</summary>
    bool PlayerPresent { get; }
    FixedVector3 PlayerPosition { get; }
    short PlayerHealth { get; }
    /// <summary>CPlayer 0x1AC.</summary>
    bool PlayerSynthesizingInput { get; }
    /// <summary>CPlayer 0xE18.</summary>
    int PlayerInputSuppression { get; }
    /// <summary>CPlayer 0x8E9 (ceiling crawl).</summary>
    bool PlayerOnCeiling { get; }
    /// <summary>CPlayer 0xAD4.</summary>
    bool PlayerCrawling { get; }
    /// <summary>MechList-&gt;Hit (vtable+0xC).</summary>
    void HitPlayer(ActorHit hit);
    /// <summary>M3dColij_LineToSphere against MechList with dword_5FBEF0 set (0x452C30).</summary>
    bool ArmSweepHitsPlayer(FixedVector3 start, FixedVector3 end, int radiusScale);
    /// <summary>CameraList != null.</summary>
    bool CameraPresent { get; }
    /// <summary>CCamera::SetCamXZDistance (0x4179F0).</summary>
    void SetCameraHorizontalDistance(ushort distance, ushort duration);
    /// <summary>CCamera::SetCamYDistance (0x417A70).</summary>
    void SetCameraVerticalDistance(short distance, ushort duration);
    /// <summary>The 0x434E80 intro end: CCamera::SetMode(17), camera 0x2A4=127 / 0x2A8=128, SetTripodInterpolationMode(4,8,4) and gBossRelated = this.</summary>
    void BeginBossCamera();
    /// <summary>The type-407 CSwitch bodies in ControlBaddyList order.</summary>
    IReadOnlyList<object> ControlSwitches { get; }
    /// <summary>CSwitch field_100 (1 armed, 2 flicked).</summary>
    int SwitchState(object control);
    /// <summary>CSwitch::Flick (0x4D1870).</summary>
    void FlickSwitch(object control);
    /// <summary>Mem_RecoverPointer(field_104) then CTrapWebEffect::Burst when the handle resolves.</summary>
    void BurstTrapWeb();
    /// <summary>field_104 != 0.</summary>
    bool TrapWebHandleSet { get; }
    /// <summary>field_104 = 0.</summary>
    void ReleaseTrapWebHandle();
    /// <summary>CBaddy field_290 message list.</summary>
    bool HasMessages { get; }
    /// <summary>CBaddy::CleanUpMessages(1, 0) (0x403A90).</summary>
    void CleanUpMessages();
    /// <summary>M3d_BuildTransform (0x475F50).</summary>
    void BuildTransform();
    /// <summary>M3dUtils_GetDynamicHookPosition for a zero-offset hook on <paramref name="part"/>.</summary>
    FixedVector3 DynamicHookPosition(int part);
    /// <summary>NumNodes (0x6B4670).</summary>
    int TriggerNodeCount { get; }
    /// <summary>The node type word gTrigNodes[node][0].</summary>
    ushort TriggerNodeType(int node);
    /// <summary>Trig_SendPulseToNode (0x4DFC20).</summary>
    void SendPulseToNode(int node);
    /// <summary>CBaddy::Die(0) (0x404320).</summary>
    void Die();
}

/// <summary>CDocOc AI (0x435610), its state leaves, Hit (0x4389A0) and helpers.</summary>
public sealed class DocOckBrain(DocOckState state, IDocOckHost host, ReadOnlyMemory<byte> script)
{
    /// <summary>0x549EB4: switch-flicked taunts while switches remain (Rnd(16)).</summary>
    public static readonly OckSpeech[] SwitchTaunts =
        [new(0x44, 3), new(0x44, 4), new(0x44, 5), new(0x26, 2), new(0x26, 4), new(0x26, 5), new(0x26, 6), new(0x26, 15)];
    /// <summary>0x549EF4: last-switch taunts (Rnd(10)).</summary>
    public static readonly OckSpeech[] LastSwitchTaunts = [new(0x44, 6), new(0x44, 7), new(0x26, 2), new(0x26, 7), new(0x26, 14)];
    /// <summary>0x549F1C: ZeroArmStandardAttack taunts (Rnd(28)).</summary>
    public static readonly OckSpeech[] StandardAttackTaunts =
    [
        new(0x44, 13), new(0x44, 14), new(0x44, 15), new(0x25, 11), new(0x25, 12), new(0x25, 13), new(0x25, 14),
        new(0x25, 15), new(0x26, 0), new(0x26, 1), new(0x26, 10), new(0x26, 11), new(0x26, 12), new(0x26, 13)
    ];
    /// <summary>0x549F8C: arm-contact taunts (Rnd(4)).</summary>
    public static readonly OckSpeech[] ArmHitTaunts = [new(0x45, 2), new(0x45, 3)];

    private readonly ScriptState scriptState = new(state);

    /// <summary>CDocOc::AI (0x435610).</summary>
    public void Advance()
    {
        int elapsed = host.ElapsedTicks;
        if (state.Field4BC != 0)
        {
            state.Field4BC = unchecked(state.Field4BC - elapsed);
            if (state.Field4BC < 0) state.Field4BC = 0;
        }
        if (state.Field4B8 > 0)
        {
            state.Field4B8 = unchecked(state.Field4B8 - elapsed);
            if (state.Field4B8 < 0) state.Field4B8 = 0;
        }
        if (host.PlayerPresent && host.CameraPresent && !host.PlayerSynthesizingInput && host.PlayerInputSuppression == 0)
        {
            if (host.PlayerOnCeiling)
            {
                if (state.CeilingCameraLatch == 0)
                {
                    host.SetCameraHorizontalDistance(0x150, 0x20);
                    host.SetCameraVerticalDistance(-384, 0x20);
                }
                state.CeilingCameraLatch = 1;
            }
            else if (state.CeilingCameraLatch != 0)
            {
                state.CeilingCameraLatch = 0;
                host.SetCameraHorizontalDistance(0x1D0, 0x20);
                host.SetCameraVerticalDistance(40, 0x20);
            }
        }
        if (host.HasMessages) host.CleanUpMessages();
        if (host.PlayerPresent && host.PlayerCrawling)
        {
            state.Field4C0 = unchecked(state.Field4C0 + elapsed);
            if (state.Field4C0 >= 60)
            {
                state.Field4C0 = 0;
                host.HitPlayer(new ActorHit(6, 0, 26, 0, default));
            }
        }
        else state.Field4C0 = 0;

        PlaySounds();
        if (state.Switches[0] is not null) UpdateSwitches();

        for (int index = DocOckState.HistoryLength - 1; index > 0; index--) state.PositionHistory[index] = state.PositionHistory[index - 1];
        state.PositionHistory[0] = (state.CombatFlags & 4) != 0 ? state.Field328 : RequirePlayerPosition();
        ActorBodyMotion body = host.Body;
        if ((state.CombatFlags & 2) != 0)
        {
            AimAngles aim = FixedAim.Calculate(body.Position, state.PositionHistory[state.Field324]);
            CinematicActorMotion.TurnTowards(body, new(0, aim.Yaw), 8);
            short velocity = unchecked((short)(body.AngularVelocity.Y + body.AngularAcceleration.Y));
            body.AngularVelocity = (body.AngularVelocity with { Y = unchecked((short)(velocity - (velocity >> 2))) }).KillSmall();
            for (int tick = 0; tick < elapsed; tick++)
                body.Angles = body.Angles with { Y = unchecked((short)(body.Angles.Y + body.AngularVelocity.Y)) };
            body.Angles = body.Angles.Mask();
        }
        else
        {
            body.AngularVelocity = default;
            body.AngularAcceleration = default;
            if ((state.CombatFlags & 1) != 0)
                body.Angles = body.Angles with { Y = FixedAim.Calculate(body.Position, state.PositionHistory[state.Field324]).Yaw };
        }

        host.BuildTransform();
        BuildArms();
        OckArms.Collide(state.ArmMasks, state.ArmBuffers, state.ArmHits, state.ArmPoints, body.Position, host.ArmSweepHitsPlayer);

        switch (state.AiState)
        {
            case 1: Initialise(); break;
            case 2: SelectAttack(); break;
            case 8: SweepAttack(); break;
            case 32: ThreeArmStrike(); break;
            case 128: SingleArmJabs(); break;
            case 512: SixPointJabs(); break;
            case 1024: HangAndGetBeaten(); break;
            case 0x800: ZeroArmStandardAttack(); break;
            case 0x1000: Recover(); break;
            case 0x2000: TakeHit(); break;
            case 0x4000: Dying(); break;
            case 0x8000:
                if (!host.AnimationFinished) break;
                state.AnimationSpeed = 0x10000;
                state.AiState = 2;
                state.AiSubstate = 0;
                PlayIdleOrGloatAnim();
                break;
            case 0x10000: Intro(); break;
        }
    }

    private void UpdateSwitches()
    {
        if (state.Field4EC == 1)
        {
            state.Field4F0 = unchecked(state.Field4F0 + (uint)host.ElapsedTicks);
            if (state.Field4F0 > 0x1E0 && state.Field554 > 0)
            {
                object current = RequireSwitch(state.Field4F4);
                if (host.SwitchState(current) == 1) host.FlickSwitch(current);
                state.Field4EC = 2;
            }
        }
        for (int index = 0; index < 4; index++)
        {
            object control = RequireSwitch(index);
            if (index == state.Field4F4)
            {
                if (state.Field4EC == 1)
                {
                    if (host.SwitchState(control) == 2) host.FlickSwitch(control);
                }
                else if (host.SwitchState(control) == 1)
                {
                    state.Field554 = unchecked(state.Field554 - 1);
                    state.Field4EC = 1;
                    state.Field4F0 = 0;
                    state.CombatFlags |= 8;
                    if (state.Field554 != 0) PlayTableSpeech(SwitchTaunts, 16);
                    else PlayTableSpeech(LastSwitchTaunts, 10);
                    int previous = state.Field4F4;
                    state.Field4F8 |= 1 << previous;
                    if (state.Field4F8 == 15)
                    {
                        state.Field4F8 = 0;
                        do state.Field4F4 = host.Random(4); while (state.Field4F4 == previous);
                    }
                    else
                    {
                        do state.Field4F4 = host.Random(4); while (((1 << state.Field4F4) & state.Field4F8) != 0);
                    }
                }
            }
            else if (host.SwitchState(control) == 2) host.FlickSwitch(control);
        }
    }

    private object RequireSwitch(int index) => (uint)index < 4 && state.Switches[index] is { } control ? control :
        throw new InvalidOperationException("CDocOc switch slots must hold the four ControlBaddyList CSwitches.");

    /// <summary>CDocOc_BuildArms (0x435E40).</summary>
    public void BuildArms()
    {
        OckArms.Build(state.ArmPoints, state.Claws, host.Body.Position, state.Field518, superOck: false, host.DynamicHookPosition);
        state.ArmsBuilt = true;
    }

    /// <summary>CDocOc::Initialise (0x436980), including the inlined ResolveSwitches.</summary>
    public void Initialise()
    {
        state.Field518 = 455;
        int count = 0;
        foreach (object control in host.ControlSwitches)
        {
            if (count == 4) throw new InvalidDataException("CDocOc::ResolveSwitches would overrun field_4FC with a fifth type-407 switch.");
            state.Switches[count++] = control;
        }
        state.Field4EC = 1;
        state.Field4F4 = host.Random(4);
        if (count != 4) throw new InvalidDataException("CDocOc::Initialise reads field_100 of exactly four type-407 switches.");
        state.AiState = 0x10000;
        state.AiSubstate = 0;
        ActorBodyMotion body = host.Body;
        state.ShadowY = host.GroundHeight(body.Position, 0, 0x2000);
        if (state.ShadowY != -1) body.Position = body.Position with { Y = unchecked(state.ShadowY - (state.Field21E << 12)) };
        CalculateStage();
    }

    /// <summary>The intro state 0x10000 (0x434E80).</summary>
    public void Intro()
    {
        if (state.AiSubstate == 0)
        {
            state.ScriptRunning = 1;
            state.ScriptReading = 1;
            state.AiSubstate = 1;
        }
        else if (state.AiSubstate != 1) return;
        if (state.ScriptRunning != 0)
        {
            RunScript();
            return;
        }
        host.BeginBossCamera();
        state.AiState = 2;
        state.AiSubstate = 0;
    }

    /// <summary>CDocOc command interpreter (0x4347F0).</summary>
    public void RunScript() => OckCommandScript.Run(scriptState, script.Span, host, superOck: false);

    /// <summary>CDocOc::PlaySounds (0x434F90).</summary>
    public void PlaySounds()
    {
        int frame = host.AnimationFrame;
        switch (unchecked((ushort)host.AnimationId))
        {
            case 10:
                if (Ready(1, 4)) Play(235, 3, 1);
                else if (Ready(2, 50)) Play(233, 2, 2);
                else if (Ready(4, 54)) Play(235, 3, 4);
                break;
            case 11:
                if (Ready(1, 8)) Play(235, 3, 1);
                break;
            case 12 or 13:
                if (Ready(1, 0)) Play(233, 2, 1);
                else if (Ready(2, 8)) Play(235, 3, 2);
                else if (Ready(4, 14)) Play(233, 2, 4);
                else if (Ready(8, 22)) Play(235, 3, 8);
                if (Ready(1, 4)) Play(235, 3, 1);
                break;
            case 16:
                if (Ready(1, 4)) Play(235, 3, 1);
                break;
            case 17 or 18:
                if (Ready(1, 0)) Play(230, 3, 1);
                else if (Ready(2, 8)) Play(235, 3, 2);
                else if (Ready(4, 16)) Play(230, 3, 4);
                else if (Ready(8, 24)) Play(235, 3, 8);
                break;
            case 36:
                if (Ready(1, 4)) Play(235, 3, 1);
                else if (Ready(2, 64)) Play(235, 3, 2);
                break;
            case 37 or 39:
                if (Ready(1, 4)) Play(235, 3, 1);
                else if (Ready(2, 34)) Play(235, 3, 2);
                else if (Ready(4, 54)) Play(235, 3, 4);
                else if (Ready(8, 84)) Play(235, 3, 8);
                break;
        }

        bool Ready(uint bit, int from) => (state.SoundFlags & bit) == 0 && frame >= from;
        void Play(int first, int choices, uint bit)
        {
            host.PlayPositionalSound((host.Random(choices) + first) | 0x8000);
            state.SoundFlags |= bit;
        }
    }

    /// <summary>CDocOc::PlaySingleAnim (field_4C4 = 0, then RunAnim).</summary>
    public void PlaySingleAnim(int animation)
    {
        state.SoundFlags = 0;
        host.RunAnimation(animation);
    }

    /// <summary>CDocOc::CalculateStage.</summary>
    public void CalculateStage() => state.Stage = state.Health > 400 ? 1 : state.Health > 200 ? 2 : 3;

    /// <summary>CDocOc::PlayIdleOrGloatAnim (0x436890).</summary>
    public void PlayIdleOrGloatAnim()
    {
        if ((state.CombatFlags & 8) != 0) return;
        if (state.Field554 == 0)
        {
            PlaySingleAnim(32);
            return;
        }
        CalculateStage();
        if (state.Field55C > 600 || host.PlayerHealth <= 0)
        {
            PlaySingleAnim(state.Stage == 1 ? 35 : 1);
            state.Field55C = 0;
            state.AiState = 0x8000;
            state.AiSubstate = 0;
        }
        else PlaySingleAnim(state.Stage == 1 ? 5 : 0);
    }

    /// <summary>CDocOc_SelectAttack (0x436AD0), state 2.</summary>
    public void SelectAttack()
    {
        CalculateStage();
        int elapsed = host.ElapsedTicks;
        if (state.Field558 > 0)
        {
            state.Field558 = unchecked(state.Field558 + elapsed);
            if (state.Field558 <= 60)
            {
                if (host.AnimationFinished) PlaySingleAnim(state.Stage == 1 ? 5 : 0);
                return;
            }
            state.Field558 = 0;
            state.AnimationSpeed = 0x10000;
            PlaySingleAnim(state.Stage == 1 ? 42 : 21);
            state.AiState = 0x1000;
            state.AiSubstate = 0;
            state.CombatFlags &= ~1u;
            return;
        }
        if ((state.CombatFlags & 8) != 0)
        {
            state.CombatFlags &= ~8u;
            if (state.Field554 == 0)
            {
                state.Field558 = elapsed;
                return;
            }
        }
        bool finished = host.AnimationFinished;
        if (finished)
        {
            state.AnimationSpeed = 0x10000;
            PlayIdleOrGloatAnim();
            if (state.AiState == 0x8000) return;
        }
        if (state.AiSubstate == 0)
        {
            if (state.Field554 == 0)
            {
                state.AiState = 1024;
                state.AiSubstate = 0;
                return;
            }
            state.CombatFlags |= 1;
            state.Registers[0] = unchecked((short)(host.Random(60) + 60));
            if (host.Difficulty == 0) state.Registers[0] = unchecked((short)(2 * state.Registers[0]));
            state.AiSubstate++;
        }
        else if (state.AiSubstate != 1) return;
        if (!finished && state.Registers[0] <= elapsed) state.Registers[0] = unchecked((short)(elapsed + 1));
        int remaining = unchecked(state.Registers[0] - elapsed);
        if (remaining > 0)
        {
            state.Registers[0] = unchecked((short)remaining);
            return;
        }
        switch (state.Stage)
        {
            case 1: state.AiState = 32; state.AiSubstate = 0; break;
            case 2: state.AiState = 128; state.AiSubstate = 0; break;
            case 3: state.AiState = 512; state.AiSubstate = 0; break;
        }
    }

    /// <summary>State 8 (0x436DD0): the two-arm sweep chain on animations 36..40.</summary>
    public void SweepAttack()
    {
        AttackPrologue();
        switch (state.AiSubstate)
        {
            case 0:
                PlaySingleAnim(36);
                state.Registers[0] = 36;
                state.Registers[2] = 999;
                state.Registers[3] = 0;
                Track(0, 6, 0x7E000);
                state.AiSubstate++;
                return;
            case 1:
                break;
            case 2:
                if (host.AnimationFinished)
                {
                    for (int arm = 0; arm < 4; arm++) Track(arm, 0, 0);
                    state.AiState = 2;
                    state.AiSubstate = 0;
                    PlayIdleOrGloatAnim();
                }
                return;
            default:
                return;
        }
        if (AnyArmHit())
        {
            HitPlayerWithArm(8);
            state.Registers[3] = 1;
            PlayTableSpeech(ArmHitTaunts, 4);
        }
        if (host.AnimationFinished)
        {
            if ((state.CombatFlags & 8) != 0 || state.Field55C > 600) state.Registers[3] = 1;
            switch (host.AnimationId)
            {
                case 36:
                    if (FarAndUnhurt()) { PlaySingleAnim(37); state.Registers[2] = unchecked((short)host.AnimationFrame); }
                    else { PlaySingleAnim(40); state.AiSubstate++; return; }
                    break;
                case 37:
                    if (FarAndUnhurt()) { PlaySingleAnim(39); state.Registers[2] = unchecked((short)host.AnimationFrame); }
                    else { PlaySingleAnim(38); state.AiSubstate++; return; }
                    break;
                case 39:
                    if (FarAndUnhurt()) { PlaySingleAnim(37); state.Registers[2] = unchecked((short)host.AnimationFrame); }
                    else { PlaySingleAnim(40); state.AiSubstate++; return; }
                    break;
            }
        }
        if (Frame < state.Registers[2]) return;
        switch (state.Registers[0])
        {
            case 36:
                Track(2, 6, 0x7E000);
                Track(3, 6, 0x7E000);
                state.Registers[0] = unchecked((short)host.AnimationId);
                state.Registers[2] = 999;
                break;
            case 37:
                Track(0, 6, 0x7E000);
                Track(1, 6, 0x7E000);
                Track(3, 0, 0);
                state.Registers[0] = unchecked((short)host.AnimationId);
                state.Registers[2] = 999;
                break;
            case 39:
                Track(2, 6, 0x7E000);
                Track(3, 6, 0x7E000);
                Track(1, 0, 0);
                state.Registers[0] = unchecked((short)host.AnimationId);
                state.Registers[2] = 999;
                break;
        }
    }

    /// <summary>State 32 (0x437430, IDB name FilterLag): the stage-one three-point strike on animation 10.</summary>
    public void ThreeArmStrike()
    {
        AttackPrologue();
        switch (state.AiSubstate)
        {
            case 0:
                state.Registers[1] = 30;
                state.Registers[2] = 52;
                PlaySingleAnim(10);
                state.AiSubstate++;
                return;
            case 1:
                if (Frame < state.Registers[1]) return;
                state.CombatFlags &= ~1u;
                for (int arm = 0; arm < 4; arm++) Track(arm, 3, 0x70000);
                state.AiSubstate++;
                return;
            case 2:
                if (state.Registers[2] != 0 && Frame >= state.Registers[2])
                {
                    for (int arm = 0; arm < 4; arm++) Track(arm, 0, 0);
                    state.Registers[2] = 0;
                    state.CombatFlags |= 2;
                }
                if (AnyArmHit())
                {
                    HitPlayerWithArm(10);
                    state.Registers[3] = 1;
                    PlayTableSpeech(ArmHitTaunts, 4);
                }
                if (host.AnimationFinished)
                {
                    state.AiState = 2;
                    state.CombatFlags = (state.CombatFlags & ~3u) | 1;
                    state.AiSubstate = 0;
                    PlayIdleOrGloatAnim();
                }
                return;
        }
    }

    /// <summary>State 128 (0x437870): single-arm jabs on animations 11..15.</summary>
    public void SingleArmJabs() => Jabs(11, 5, 1, 0x40000, 180, singleArm: true);

    /// <summary>State 512 (0x437EA0): six-point jabs on animations 16..20.</summary>
    public void SixPointJabs() => Jabs(16, 7, 6, 0x7E000, 180, singleArm: false);

    private void Jabs(int baseAnimation, int firstFrame, int count, uint mask, int gloatAfter, bool singleArm)
    {
        AttackPrologue();
        switch (state.AiSubstate)
        {
            case 0:
                PlaySingleAnim(baseAnimation);
                state.Registers[0] = 0;
                state.Registers[1] = unchecked((short)firstFrame);
                state.Registers[2] = 99;
                state.Registers[3] = 0;
                state.AiSubstate++;
                return;
            case 1:
                if (Frame >= state.Registers[1])
                {
                    Track(state.Registers[0], count, mask);
                    state.AiSubstate++;
                }
                return;
            case 2:
                break;
            case 3:
                if (host.AnimationFinished)
                {
                    state.AiState = 2;
                    state.AiSubstate = 0;
                    PlayIdleOrGloatAnim();
                }
                return;
            default:
                return;
        }
        if (state.ArmHits[ArmIndex(state.Registers[0])] != 0)
        {
            HitPlayerWithArm(8);
            state.Registers[3] = 1;
            PlayTableSpeech(ArmHitTaunts, 4);
        }
        if (host.AnimationFinished)
        {
            if ((state.CombatFlags & 8) != 0 || state.Field55C > gloatAfter) state.Registers[3] = 1;
            int animation = host.AnimationId;
            if (animation == baseAnimation)
            {
                PlaySingleAnim(baseAnimation + 1);
                state.Registers[2] = unchecked((short)host.AnimationFrame);
            }
            else if (animation == baseAnimation + 1 || animation == baseAnimation + 2)
            {
                Track(state.Registers[0], 0, 0);
                if (!FarAndUnhurt())
                {
                    PlaySingleAnim(animation == baseAnimation + 1 ? baseAnimation + 3 : baseAnimation + 4);
                    state.AiSubstate++;
                    return;
                }
                PlaySingleAnim(animation == baseAnimation + 1 ? baseAnimation + 2 : baseAnimation + 1);
                state.Registers[2] = unchecked((short)host.AnimationFrame);
            }
        }
        if (Frame < state.Registers[2]) return;
        state.AiSubstate--;
        Track(state.Registers[0], 0, 0);
        switch (state.Registers[0])
        {
            case 0:
                if (singleArm) SetJab(3, 3, 14); else SetJab(2, 10, 16);
                break;
            case 1:
                if (singleArm) SetJab(0, 17, 28); else SetJab(0, 26, 31);
                break;
            case 2:
                if (singleArm) SetJab(1, 3, 14); else SetJab(3, 26, 31);
                break;
            case 3:
                if (singleArm) SetJab(2, 17, 28); else SetJab(1, 10, 16);
                break;
        }

        void SetJab(short arm, short start, short end)
        {
            state.Registers[0] = arm;
            state.Registers[1] = start;
            state.Registers[2] = end;
        }
    }

    /// <summary>CDocOc::HangAndGetBeaten (0x4384E0), state 1024.</summary>
    public void HangAndGetBeaten()
    {
        if (host.AnimationFinished) PlaySingleAnim(host.AnimationId is 23 or 32 ? 23 : 32);
        if (state.AiSubstate == 0)
        {
            state.BodyFlags |= 0x10;
            state.MinorRadius = 100;
            state.AiSubstate = 1;
            return;
        }
        if (state.AiSubstate != 1 || state.Field4B8 != 0) return;
        state.BodyFlags &= ~0x10u;
        state.MinorRadius = 0;
        if (host.TrapWebHandleSet)
        {
            host.BurstTrapWeb();
            host.ReleaseTrapWebHandle();
        }
        PlaySingleAnim(24);
        state.AiState = 0x800;
        state.AiSubstate = 0;
    }

    /// <summary>CDocOc_ZeroArmStandardAttack (0x4385B0), state 0x800: the four-arm slam after a hang.</summary>
    public void ZeroArmStandardAttack()
    {
        switch (state.AiSubstate)
        {
            case 0:
                PlayTableSpeech(StandardAttackTaunts, 28);
                state.AiSubstate++;
                break;
            case 1:
                if (host.AnimationFrame >= 16)
                {
                    for (int arm = 0; arm < 4; arm++) Track(arm, 5, 0x7C000);
                    state.AiSubstate++;
                }
                break;
            case 2:
                if (AnyArmHit())
                {
                    HitPlayerWithArm(8);
                    PlayTableSpeech(ArmHitTaunts, 4);
                }
                if (!host.AnimationFinished) break;
                if (host.AnimationId == 24)
                {
                    PlaySingleAnim(25);
                    break;
                }
                CalculateStage();
                PlaySingleAnim(state.Stage == 1 ? 41 : 26);
                state.CombatFlags |= 1;
                for (int arm = 0; arm < 4; arm++) Track(arm, 0, 0);
                state.AiSubstate++;
                break;
            case 3:
                if (!host.AnimationFinished) break;
                state.Field554 = 4;
                state.Field568++;
                state.AiState = 2;
                state.AiSubstate = 0;
                PlayIdleOrGloatAnim();
                break;
        }
    }

    /// <summary>State 0x1000 (inline in AI): the last-switch stagger that costs 50 health and opens the hang.</summary>
    public void Recover()
    {
        short frame = unchecked((short)host.AnimationFrame);
        if (frame > 10 && state.AiSubstate == 0)
        {
            state.Health = state.Health <= 50 ? (short)1 : unchecked((short)(state.Health - 50));
            state.AiSubstate = 1;
        }
        if (frame > 38 && state.AiSubstate == 1)
        {
            state.BodyFlags |= 0x10;
            state.MinorRadius = 100;
            state.Field4B8 = 300;
            state.AiSubstate = 2;
        }
        if (!host.AnimationFinished) return;
        state.AiState = 2;
        state.AiSubstate = 0;
        PlayIdleOrGloatAnim();
    }

    /// <summary>CDocOc::TakeHit (0x4367E0), state 0x2000.</summary>
    public void TakeHit()
    {
        if (state.AiSubstate != 0)
        {
            if (state.AiSubstate == 1 && host.AnimationFinished)
            {
                PlayIdleOrGloatAnim();
                state.AiState = 1024;
                state.AiSubstate = 1;
            }
            return;
        }
        host.BurstTrapWeb();
        host.ReleaseTrapWebHandle();
        uint flags = state.CombatFlags;
        PlaySingleAnim((flags & 0x10) != 0 ? 28 : (flags & 0x20) != 0 ? 29 : (flags & 0x40) != 0 ? 30 : 27);
        state.AiSubstate++;
    }

    /// <summary>State 0x4000 (inline in AI): death after the fall animation and any playing XA.</summary>
    public void Dying()
    {
        if (state.AiSubstate == 0)
        {
            state.CombatFlags &= ~1u;
            if (!host.AnimationFinished) return;
            state.Registers[0] = 60;
            state.AiSubstate++;
            return;
        }
        if (state.AiSubstate != 1) return;
        int remaining = unchecked(state.Registers[0] - host.ElapsedTicks);
        if (remaining >= 0)
        {
            state.Registers[0] = unchecked((short)remaining);
            return;
        }
        if (host.SpeechBusy) return;
        host.Die();
        for (int node = 1; node < host.TriggerNodeCount; node++)
        {
            if (host.TriggerNodeType(node) != 1) continue;
            if (host.TriggerPosition(node) != default) continue;
            host.SendPulseToNode(node);
            return;
        }
    }

    /// <summary>CDocOc::Hit (0x4389A0).</summary>
    public int Hit(ActorHit hit)
    {
        if (state.Health < 0 || state.MinorRadius == 0) return 0;
        int current = state.AiState;
        if ((current & 0x3400) == 0) return 0;
        state.Field4BC = 30;
        state.Health = unchecked((short)(state.Health - hit.Damage));
        if (state.Health > 0)
        {
            if (current == 0x2000) return 1;
            state.CombatFlags &= 0xFFFFFF8F;
            if ((hit.Flags & 8) != 0)
            {
                ActorBodyMotion body = host.Body;
                int difference = FixedAim.Calculate(body.Position, body.Position + (hit.Direction << 12)).Yaw - body.Angles.Y;
                if (difference < -2048) difference += 4096;
                else if (difference > 2048) difference -= 4096;
                if (Math.Abs(difference) >= 1536) state.CombatFlags |= 0x40;
                else if (difference < -256) state.CombatFlags |= 0x10;
                else if (difference > 256) state.CombatFlags |= 0x20;
            }
            state.AiState = 0x2000;
            state.AiSubstate = 0;
            return 1;
        }
        PlaySingleAnim(31);
        state.AiState = 0x4000;
        state.AiSubstate = 0;
        if (host.Random(100) <= 100) host.PlayPositionSpeech(38, 13);
        return 1;
    }

    private void AttackPrologue()
    {
        if (state.Field324 < DocOckState.RestingHistoryLag) state.Field324++;
        else if (state.Field324 > DocOckState.RestingHistoryLag) state.Field324--;
        state.Field55C = unchecked(state.Field55C + host.ElapsedTicks);
    }

    private short Frame => unchecked((short)host.AnimationFrame);

    private bool AnyArmHit() => (state.ArmHits[0] | state.ArmHits[1] | state.ArmHits[2] | state.ArmHits[3]) != 0;

    private bool FarAndUnhurt() =>
        state.Registers[3] == 0 && OckCommandScript.XZDistance(host.Body.Position, RequirePlayerPosition()) > 450;

    /// <summary>The shared arm-contact SHitInfo: flags 12, kind 20, direction to the player in the XZ plane.</summary>
    private void HitPlayerWithArm(ushort damage)
    {
        FixedVector3 position = host.Body.Position, player = RequirePlayerPosition();
        var toward = new FixedVector3(unchecked(player.X - position.X) >> 12, 0, unchecked(player.Z - position.Z) >> 12);
        host.HitPlayer(new ActorHit(12, 0, 20, damage, FixedVectorMath.Normalize(toward)));
    }

    private void PlayTableSpeech(OckSpeech[] table, int bound)
    {
        OckSpeech speech = table[(host.Random(bound) & ~1) >> 1];
        if (host.Random(100) <= 60) host.PlayPositionSpeech(speech.Bank, speech.Slot);
    }

    private void Track(int arm, int count, uint mask) => OckArms.Track(state.ArmMasks, state.ArmBuffers, arm, count, mask);

    private static int ArmIndex(short register) => (uint)register < 4 ? register :
        throw new InvalidOperationException("Bad arm");

    private FixedVector3 RequirePlayerPosition() => host.PlayerPresent ? host.PlayerPosition :
        throw new InvalidOperationException("CDocOc::AI reads MechList without a null check.");

    private sealed class ScriptState(DocOckState state) : IOckCommandScriptState
    {
        public byte ScriptRunning { get => state.ScriptRunning; set => state.ScriptRunning = value; }
        public int ScriptClock { get => state.ScriptClock; set => state.ScriptClock = value; }
        public byte ScriptReading { get => state.ScriptReading; set => state.ScriptReading = value; }
        public int ScriptCursor { get => state.ScriptCursor; set => state.ScriptCursor = value; }
        public List<OckCommandBlock> CommandBlocks => state.CommandBlocks;
        public int Field4B0 { get => state.Field4B0; set => state.Field4B0 = value; }
        public int SkipNode { get => state.SkipNode; set => state.SkipNode = value; }
        public int Field21E => state.Field21E;
    }
}
