using OpenSpidey.Core.Actors.Cinematics;
using OpenSpidey.Core.Actors.DocOck;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.SuperOck;

public interface ISuperOckHost : IOckCommandHost
{
    int Difficulty { get; }
    int Random(int bound);
    /// <summary>SFX_PlayPos at this body.</summary>
    void PlayPositionalSound(int sound);
    /// <summary>SFX_PlayPos at another position (CreateExplosion's node).</summary>
    void PlayPositionalSound(int sound, FixedVector3 position);
    /// <summary>Redbook_XAPlayPos (0x479D30) at this body with priority 0.</summary>
    void PlayPositionSpeech(int bank, int slot);
    FixedVector3 PlayerPosition { get; }
    short PlayerHealth { get; }
    /// <summary>MechList-&gt;Hit (vtable+0xC).</summary>
    void HitPlayer(ActorHit hit);
    bool HasMessages { get; }
    /// <summary>CBaddy::CleanUpMessages(1, 0).</summary>
    void CleanUpMessages();
    /// <summary>M3d_BuildTransform (0x475F50).</summary>
    void BuildTransform();
    FixedVector3 DynamicHookPosition(int part);
    /// <summary>The 0x4D0BA0 subtractive shadow quad from hooks 3, 6, 16 and 13 projected to ShadowY.</summary>
    void UpdateShadow();
    /// <summary>The 0x53C4C8 CNonRenderedBit whose Move (0x4CBE80) emits CSkinGoo around this body.</summary>
    void CreateElectrifiedEffect();
    /// <summary>The trigger node type word.</summary>
    ushort TriggerNodeType(int node);
    /// <summary>The type-1002 node subtype word.</summary>
    short TriggerNodeSubtype(int node);
    /// <summary>The u16 six bytes after a node position (Trig_GetPosition's return pointer + 3).</summary>
    ushort TriggerNodeValue(int node);
    /// <summary>Trig_SendPulse(Trig_GetLinksPointer(node)).</summary>
    void PulseLinks(int node);
    /// <summary>CBaddy::Die(0).</summary>
    void Die();
    /// <summary>CPlayer::PriorToVenomDistanceAttack, PlaySingleAnim(183) and the MechList 0x554 update hook of the grab states.</summary>
    void BeginPlayerGrab(FixedVector3 direction, bool singleClaw) =>
        throw new NotSupportedException("CSuperDocOck grab states 16/64/256 need CPlayer::PriorToVenomDistanceAttack and the MechList 0x554 hook.");
    /// <summary>The grab release: restore 0x554, Hit {4, damage 20}, E1C = 0x800000, PlaySingleAnim(176) and a 256 push along the boss heading.</summary>
    void EndPlayerGrab(ActorAngles heading) =>
        throw new NotSupportedException("CSuperDocOck grab release needs the CPlayer distance-attack state.");
    /// <summary>The MechList 0x554 callbacks 0x4CE7D0/0x4CF270, which look for a type-308 body in BaddyList.</summary>
    void UpdatePlayerGrab(bool singleClaw) =>
        throw new NotSupportedException("CSuperDocOck grab callbacks search BaddyList for a type-308 CDocOc and read CSuperDocOck offsets from it.");
}

/// <summary>CSuperDocOck AI (0x4CCF80), its state leaves, DoPhysics (0x4CCDF0) and Hit (0x4D0860).</summary>
public sealed class SuperOckBrain(SuperOckState state, ISuperOckHost host, ReadOnlyMemory<byte> script)
{
    /// <summary>0x55799C: arm-contact taunts (Rnd(4)).</summary>
    public static readonly OckSpeech[] ArmHitTaunts = [new(0x45, 2), new(0x45, 3)];
    /// <summary>0x557984: slam taunts (Rnd(6)).</summary>
    public static readonly OckSpeech[] SlamTaunts = [new(0x44, 13), new(0x44, 14), new(0x44, 15)];

    private readonly ScriptState scriptState = new(state);
    private bool grabbing;

    /// <summary>CSuperDocOck::CSuperDocOck (0x4CBF40) countdown globals: gBombRelated, gBombAIRelated, gBombDieRelatedTwo, gBombDieTimerRelated.</summary>
    public static void ArmCountdown(Gameplay.MissionCountdown countdown, uint timer)
    {
        ArgumentNullException.ThrowIfNull(countdown);
        countdown.Rate = 4096;
        countdown.RemainingTicks = 0xFFFFFF;
        countdown.Running = 1;
        countdown.LastUpdateTick = timer;
    }

    /// <summary>CSuperDocOck_AI (0x4CCF80).</summary>
    public void Advance()
    {
        if (host.HasMessages) host.CleanUpMessages();
        if (!state.ElectrifiedEffectCreated)
        {
            host.CreateElectrifiedEffect();
            state.ElectrifiedEffectCreated = true;
        }
        PlaySounds();
        ActorBodyMotion body = host.Body;
        body.AngularVelocity = default;
        body.AngularAcceleration = default;
        int elapsed = host.ElapsedTicks;
        if (OckCommandScript.XZDistance(body.Position, host.PlayerPosition) > state.Field36C && (state.Field374 & ~0xFFF) < 143360)
            state.Field374 = unchecked(state.Field374 + (elapsed << 8));
        else if (state.Field374 > state.Field370) state.Field374 = unchecked(state.Field374 - (elapsed << 12));
        else if (state.Field374 < state.Field370) state.Field374 = unchecked(state.Field374 + (elapsed << 12));
        DoPhysics();
        host.BuildTransform();
        if (state.AiState == 2) WatchPlayerBehind();
        OckArms.Build(state.ArmPoints, state.Claws, body.Position, state.Field39C, superOck: true, host.DynamicHookPosition);
        state.ArmsBuilt = true;
        state.ShadowY = host.GroundHeight(body.Position, 0, 2048);
        host.UpdateShadow();

        switch (state.AiState)
        {
            case 1:
                state.Field39C = 455;
                state.AiState = 0x10000;
                state.Field368 = unchecked((ushort)state.SourceNode);
                state.AiSubstate = 0;
                return;
            case 2: FollowNodes(); return;
            case 4: return;
            case 8: SweepAttack(); return;
            case 16: Grab(6, 9, singleClaw: true); return;
            case 32: ThreePointStrike(); return;
            case 64 or 256: Grab(2, 12, singleClaw: false); return;
            case 128: Jabs(11, 1, 0x40000); return;
            case 512: Jabs(16, 6, 0x7E000); return;
            case 1024: HangAndGetBeaten(); return;
            case 2048: SlamAttack(); return;
            case 4096:
                if (host.AnimationFinished) PlayIdleOrGloatAnim();
                return;
            case 0x2000: Recoil(); return;
            case 0x4000: Dying(); return;
            case 0x8000:
                if (!host.AnimationFinished) return;
                state.AnimationSpeed = 0x10000;
                PlayIdleOrGloatAnim();
                return;
            case 0x10000: Intro(); return;
        }
    }

    private void WatchPlayerBehind()
    {
        ActorBodyMotion body = host.Body;
        FixedVector3 facing = FixedAim.Velocity(4096, new(body.Angles.X, body.Angles.Y)) >> 12;
        FixedVector3 toward = FixedVectorMath.Normalize((host.PlayerPosition - body.Position) >> 12);
        int dot = unchecked((facing.X * toward.X >> 12) + (facing.Y * toward.Y >> 12) + (facing.Z * toward.Z >> 12));
        if (dot >= -2048)
        {
            state.Field35C = 0;
            return;
        }
        state.Field35C = unchecked(state.Field35C + host.ElapsedTicks);
        int limit = host.Difficulty switch { 2 => 60, 0 or 1 => 180, _ => 0 };
        if (state.Field35C > limit && state.Field358 > 0) host.PulseLinks(state.Field358);
    }

    /// <summary>CSuperDocOck::DoPhysics (0x4CCDF0).</summary>
    public void DoPhysics()
    {
        ActorBodyMotion body = host.Body;
        if (state.ScriptRunning == 0)
        {
            if ((state.CombatFlags & 0x100) != 0)
            {
                AimAngles aim = FixedAim.Calculate(body.Position, state.TargetPosition);
                CinematicActorMotion.TurnTowards(body, new(0, aim.Yaw), 10);
                int turning = Math.Abs((int)body.AngularVelocity.Y);
                int speed = turning >= 64 ? 0 : (64 - turning) << 6;
                body.Velocity = FixedAim.Velocity(unchecked(speed * (state.Field374 >> 12)) >> 12, aim);
            }
            else
            {
                body.AngularVelocity = default;
                body.AngularAcceleration = default;
            }
        }
        short pitch = unchecked((short)(body.AngularVelocity.X + body.AngularAcceleration.X));
        short yaw = unchecked((short)(body.AngularVelocity.Y + body.AngularAcceleration.Y));
        body.AngularVelocity = (body.AngularVelocity with
        {
            X = unchecked((short)(pitch - (pitch >> 2))), Y = unchecked((short)(yaw - (yaw >> 2)))
        }).KillSmall();
        for (int tick = 0; tick < host.ElapsedTicks; tick++)
        {
            body.Position += body.Velocity;
            body.Angles += body.AngularVelocity;
        }
        body.Angles = body.Angles.Mask();
    }

    /// <summary>State 0x10000: run the constructor script, then follow nodes.</summary>
    public void Intro()
    {
        if (state.AiSubstate == 0)
        {
            state.ScriptRunning = 1;
            state.ScriptReading = 1;
            state.AiSubstate = 1;
        }
        else if (state.AiSubstate != 1) return;
        if (state.ScriptRunning != 0) RunScript();
        else
        {
            state.AiState = 2;
            state.AiSubstate = 0;
        }
    }

    /// <summary>CSuperDocOck command interpreter (0x4CC1F0).</summary>
    public void RunScript() => OckCommandScript.Run(scriptState, script.Span, host, superOck: true);

    /// <summary>State 2: move between type-1002 nodes, switching posture where the next node asks for it.</summary>
    public void FollowNodes()
    {
        if (state.AiSubstate == 0)
        {
            GetNextTargetNode();
            if (state.Field354 == state.Field355) state.AiSubstate++;
            else if (state.AiState != 2) state.CombatFlags |= 0x200;
            return;
        }
        if (state.AiSubstate != 1) return;
        state.CombatFlags |= 0x100;
        if (host.AnimationFinished)
        {
            if (state.Field354 == state.Field355) PlaySingleAnim(state.Field354 != 0 ? 5 : 1);
            else
            {
                state.SoundFlags = 0;
                if (state.Field355 != 0)
                {
                    host.RunAnimation(4);
                    state.Field354 = 1;
                }
                else
                {
                    host.RunAnimation(6);
                    state.Field354 = 0;
                }
            }
        }
        if (unchecked((uint)FixedVectorMath.OriginalDistance(host.Body.Position, state.TargetPosition)) < 0x80) GetNextTargetNode();
    }

    /// <summary>CSuperDocOck_GetNextTargetNode (0x4CE180).</summary>
    public void GetNextTargetNode()
    {
        if (state.Field368 < 0) throw new InvalidOperationException("CSuperDocOck_GetNextTargetNode reads the links of node -1.");
        IReadOnlyList<ushort> links = host.TriggerLinks(state.Field368);
        state.Field368 = -1;
        foreach (ushort node in links)
        {
            if (host.TriggerNodeType(node) != 1002) continue;
            short subtype = host.TriggerNodeSubtype(node);
            switch (subtype)
            {
                case 512:
                    state.Field37C = host.TriggerNodeValue(node);
                    state.CombatFlags |= 0x400;
                    break;
                case 256: state.Field358 = node; break;
                case 64: CreateExplosion(node); break;
                case 4: host.PulseLinks(node); break;
                case 8: state.Field36C = host.TriggerNodeValue(node); break;
                case 16: state.Field370 = host.TriggerNodeValue(node) << 12; break;
                case 32: state.Field378 = host.TriggerNodeValue(node); break;
                default:
                    if (state.Field368 >= 0 || (subtype & 3) == 0) break;
                    state.Field368 = node;
                    state.TargetPosition = host.TriggerPosition(node);
                    if ((subtype & 1) != 0) state.Field355 = 0;
                    else
                    {
                        state.Field355 = 1;
                        int ground = host.GroundHeight(state.TargetPosition, 0, 4096);
                        if (ground != -1)
                            state.TargetPosition = state.TargetPosition with { Y = unchecked(ground - (state.Field21E << 12)) };
                    }
                    break;
            }
        }
    }

    /// <summary>CSuperDocOck::CreateExplosion (0x4CE3D0).</summary>
    public void CreateExplosion(int node)
    {
        FixedVector3 position = host.TriggerPosition(node);
        host.PlayPositionalSound(0x23, position);
        MarkHitSide(FixedAim.Calculate(host.Body.Position, position).Yaw);
        host.Body.Velocity = default;
        state.CombatFlags &= ~0x100u;
        state.AiSubstate = 0;
        state.AiState = 0x2000;
    }

    /// <summary>CSuperDocOck::PlaySounds (0x4CCC50).</summary>
    public void PlaySounds()
    {
        int frame = host.AnimationFrame;
        switch (unchecked((ushort)host.AnimationId))
        {
            case 1:
                if (Ready(1, 0)) Play(1);
                else if (Ready(2, 20)) Play(2);
                break;
            case 4:
                if (Ready(1, 0)) Play(1);
                break;
            case 6:
                if (Ready(1, 20)) Play(1);
                break;
        }

        bool Ready(uint bit, int from) => (state.SoundFlags & bit) == 0 && frame >= from;
        void Play(uint bit)
        {
            host.PlayPositionalSound((host.Random(3) + 230) | 0x8000);
            state.SoundFlags |= bit;
        }
    }

    /// <summary>The 0x4CCC20 PlaySingleAnim (field_364 = 0, RunAnim).</summary>
    public void PlaySingleAnim(int animation)
    {
        state.SoundFlags = 0;
        host.RunAnimation(animation);
    }

    /// <summary>CSuperDocOck::PlayIdleOrGloatAnim (0x4CE0D0).</summary>
    public void PlayIdleOrGloatAnim()
    {
        if ((state.CombatFlags & 0x10) != 0) return;
        if (state.Field3D8 == 0)
        {
            PlaySingleAnim(22);
            return;
        }
        if (state.Field3E0 > 600 || host.PlayerHealth <= 0)
        {
            PlaySingleAnim(state.Field3D4 == 1 ? 35 : 1);
            state.Field3E0 = 0;
            state.AiState = 0x8000;
            state.AiSubstate = 0;
        }
        else PlaySingleAnim(1);
    }

    /// <summary>State 8 (0x4CE970).</summary>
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
                    PlayIdleOrGloatAnim();
                }
                return;
            default:
                return;
        }
        if (AnyArmHit())
        {
            HitPlayerWithArm(10);
            state.Registers[3] = 1;
            PlayTableSpeech(ArmHitTaunts, 4);
        }
        if (host.AnimationFinished)
        {
            if ((state.CombatFlags & 0x10) != 0 || state.Field3E0 > 600) state.Registers[3] = 1;
            switch (host.AnimationId)
            {
                case 36:
                    if (FarAndUnhurt()) { PlaySingleAnim(37); state.Registers[2] = Frame; }
                    else { PlaySingleAnim(40); state.AiSubstate++; return; }
                    break;
                case 37:
                    if (FarAndUnhurt()) { PlaySingleAnim(39); state.Registers[2] = Frame; }
                    else { PlaySingleAnim(38); state.AiSubstate++; return; }
                    break;
                case 39:
                    if (FarAndUnhurt()) { PlaySingleAnim(37); state.Registers[2] = Frame; }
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
                break;
            case 37:
                Track(0, 6, 0x7E000);
                Track(1, 6, 0x7E000);
                Track(3, 0, 0);
                break;
            case 39:
                Track(2, 6, 0x7E000);
                Track(3, 6, 0x7E000);
                Track(1, 0, 0);
                break;
            default:
                return;
        }
        state.Registers[0] = unchecked((short)host.AnimationId);
        state.Registers[2] = 999;
    }

    /// <summary>States 16 (0x4CEFA0) and 64/256 (0x4CE4C0): claw grab and throw of the player.</summary>
    public void Grab(int firstAnimation, int grabFrame, bool singleClaw)
    {
        int distance = OckCommandScript.XZDistance(host.Body.Position, host.PlayerPosition);
        state.AnimationSpeed = state.AiSubstate >= 2 || distance >= 1024 ? 0x10000 : DistanceSpeed(distance);
        switch (state.AiSubstate)
        {
            case 0:
                PlaySingleAnim(firstAnimation);
                state.AiSubstate++;
                break;
            case 1:
                if (host.AnimationFrame >= grabFrame)
                {
                    state.CombatFlags &= ~1u;
                    AimAngles aim = FixedAim.Calculate(host.Body.Position, host.PlayerPosition);
                    host.BeginPlayerGrab(FixedAim.Velocity(4096, new(0, aim.Yaw)) >> 12, singleClaw);
                    grabbing = true;
                    state.AiSubstate++;
                }
                if (host.AnimationFinished)
                {
                    PlaySingleAnim(firstAnimation + 1);
                    state.AiSubstate++;
                }
                break;
            case 2:
                if (host.AnimationFinished)
                {
                    PlaySingleAnim(firstAnimation + 1);
                    state.AiSubstate++;
                }
                break;
            case 3:
                if (host.AnimationFinished)
                {
                    PlaySingleAnim(firstAnimation + 2);
                    state.AiSubstate++;
                }
                break;
            case 4:
                if (host.AnimationFrame >= 12)
                {
                    host.EndPlayerGrab(host.Body.Angles);
                    grabbing = false;
                    state.AiSubstate++;
                }
                break;
            case 5:
                if (host.AnimationFinished) PlayIdleOrGloatAnim();
                break;
        }
        if (grabbing) host.UpdatePlayerGrab(singleClaw);
    }

    /// <summary>State 32 (0x4CF360).</summary>
    public void ThreePointStrike()
    {
        AttackPrologue();
        switch (state.AiSubstate)
        {
            case 0:
                state.Registers[1] = 28;
                state.Registers[2] = 40;
                PlaySingleAnim(10);
                state.AiSubstate++;
                return;
            case 1:
                if (Frame < state.Registers[1]) return;
                for (int arm = 0; arm < 4; arm++) Track(arm, 3, 0x70000);
                state.AiSubstate++;
                return;
            case 2:
                if (state.Registers[2] != 0 && Frame >= state.Registers[2])
                {
                    for (int arm = 0; arm < 4; arm++) Track(arm, 0, 0);
                    state.Registers[2] = 0;
                }
                if (state.ArmHits[ArmIndex(state.Registers[0])] != 0)
                {
                    HitPlayerWithArm(10);
                    state.Registers[3] = 1;
                    PlayTableSpeech(ArmHitTaunts, 4);
                }
                if (host.AnimationFinished) PlayIdleOrGloatAnim();
                return;
        }
    }

    /// <summary>States 128 (0x4CF720) and 512 (0x4CFDB0).</summary>
    public void Jabs(int baseAnimation, int count, uint mask)
    {
        AttackPrologue();
        switch (state.AiSubstate)
        {
            case 0:
                PlaySingleAnim(baseAnimation);
                state.Registers[0] = 0;
                state.Registers[1] = 7;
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
                if (host.AnimationFinished) PlayIdleOrGloatAnim();
                return;
            default:
                return;
        }
        if (state.ArmHits[ArmIndex(state.Registers[0])] != 0)
        {
            HitPlayerWithArm(10);
            state.Registers[3] = 1;
            PlayTableSpeech(ArmHitTaunts, 4);
        }
        if (host.AnimationFinished)
        {
            if ((state.CombatFlags & 0x10) != 0 || state.Field3E0 > 600) state.Registers[3] = 1;
            int animation = host.AnimationId;
            if (animation == baseAnimation)
            {
                PlaySingleAnim(baseAnimation + 1);
                state.Registers[2] = Frame;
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
                state.Registers[2] = Frame;
            }
        }
        if (Frame < state.Registers[2]) return;
        state.AiSubstate--;
        Track(state.Registers[0], 0, 0);
        switch (state.Registers[0])
        {
            case 0: SetJab(3, 8, 14); break;
            case 1: SetJab(0, 22, 28); break;
            case 2: SetJab(1, 8, 14); break;
            case 3: SetJab(2, 22, 28); break;
        }

        void SetJab(short arm, short start, short end)
        {
            state.Registers[0] = arm;
            state.Registers[1] = start;
            state.Registers[2] = end;
        }
    }

    /// <summary>CSuperDocOck::HangAndGetBeaten (0x4D03E0), state 1024.</summary>
    public void HangAndGetBeaten()
    {
        if (state.AiSubstate == 0)
        {
            state.Registers[0] = unchecked((short)(host.Random(120) + 120));
            state.BodyFlags |= 0x10;
            state.MinorRadius = 100;
            state.AiSubstate++;
            return;
        }
        if (state.AiSubstate != 1) return;
        int elapsed = host.ElapsedTicks;
        if (state.Registers[0] > elapsed)
        {
            state.Registers[0] = unchecked((short)(state.Registers[0] - elapsed));
            return;
        }
        state.Registers[0] = 0;
        state.BodyFlags &= ~0x10u;
        state.MinorRadius = 0;
        PlaySingleAnim(24);
        state.AiSubstate = 0;
        state.AiState = 2048;
    }

    /// <summary>State 2048 (0x4D04C0): the four-arm slam.</summary>
    public void SlamAttack()
    {
        switch (state.AiSubstate)
        {
            case 0:
                PlayTableSpeech(SlamTaunts, 6);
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
                    HitPlayerWithArm(40);
                    PlayTableSpeech(ArmHitTaunts, 4);
                }
                if (!host.AnimationFinished) break;
                if (host.AnimationId == 24)
                {
                    PlaySingleAnim(25);
                    break;
                }
                PlaySingleAnim(state.Field3D4 == 1 ? 41 : 26);
                state.CombatFlags |= 1;
                for (int arm = 0; arm < 4; arm++) Track(arm, 0, 0);
                state.AiSubstate++;
                break;
            case 3:
                if (!host.AnimationFinished) break;
                state.Field3D8 = 4;
                state.Field3EC++;
                PlayIdleOrGloatAnim();
                break;
        }
    }

    /// <summary>State 0x2000 (inline in AI): explosion/hit recoil, then resume node following at substate 1.</summary>
    public void Recoil()
    {
        if (state.AiSubstate != 0)
        {
            if (state.AiSubstate == 1 && host.AnimationFinished)
            {
                state.AiState = 2;
                state.AiSubstate = 1;
            }
            return;
        }
        PlaySingleAnim(state.Field354 != 0 ? 16 : 17);
        state.AiSubstate++;
    }

    /// <summary>State 0x4000 (inline in AI).</summary>
    public void Dying()
    {
        if (state.AiSubstate == 0)
        {
            state.CombatFlags &= ~1u;
            if (!host.AnimationFinished) return;
            state.Registers[0] = 120;
            state.AiSubstate++;
            return;
        }
        if (state.AiSubstate != 1) return;
        int remaining = unchecked(state.Registers[0] - host.ElapsedTicks);
        if (remaining >= 0) state.Registers[0] = unchecked((short)remaining);
        else host.Die();
    }

    /// <summary>CSuperDocOck::Hit (0x4D0860).</summary>
    public int Hit(ActorHit hit)
    {
        if (state.Health < 0 || state.MinorRadius == 0 || state.AiState != 1024) return 0;
        state.CombatFlags &= 0xFFFFFF1F;
        state.Health = unchecked((short)(state.Health - hit.Damage));
        if (state.Health <= 0)
        {
            PlaySingleAnim(31);
            state.AiState = 0x4000;
            state.AiSubstate = 0;
            return 1;
        }
        if ((hit.Flags & 8) != 0)
        {
            ActorBodyMotion body = host.Body;
            MarkHitSide(FixedAim.Calculate(body.Position, body.Position + (hit.Direction << 12)).Yaw);
        }
        state.AiState = 0x2000;
        state.AiSubstate = 0;
        return 1;
    }

    private void MarkHitSide(short yaw)
    {
        int difference = yaw - host.Body.Angles.Y;
        if (difference < -2048) difference += 4096;
        else if (difference > 2048) difference -= 4096;
        if (Math.Abs(difference) >= 1536) state.CombatFlags |= 0x80;
        else if (difference < -256) state.CombatFlags |= 0x20;
        else if (difference > 256) state.CombatFlags |= 0x40;
    }

    private void AttackPrologue()
    {
        int distance = OckCommandScript.XZDistance(host.Body.Position, host.PlayerPosition);
        if (distance < 1024) state.AnimationSpeed = DistanceSpeed(distance);
        state.Field3E0 = unchecked(state.Field3E0 + host.ElapsedTicks);
    }

    private static int DistanceSpeed(int distance) => ((1024 - distance) << 16 >> 10) + 0x10000;

    private short Frame => unchecked((short)host.AnimationFrame);

    private bool AnyArmHit() => (state.ArmHits[0] | state.ArmHits[1] | state.ArmHits[2] | state.ArmHits[3]) != 0;

    private bool FarAndUnhurt() =>
        state.Registers[3] == 0 && OckCommandScript.XZDistance(host.Body.Position, host.PlayerPosition) > 450;

    private void HitPlayerWithArm(ushort damage)
    {
        FixedVector3 position = host.Body.Position, player = host.PlayerPosition;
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
        throw new InvalidOperationException("CSuperDocOck indexes its arm hits with a register outside 0..3.");

    private sealed class ScriptState(SuperOckState state) : IOckCommandScriptState
    {
        public byte ScriptRunning { get => state.ScriptRunning; set => state.ScriptRunning = value; }
        public int ScriptClock { get => state.ScriptClock; set => state.ScriptClock = value; }
        public byte ScriptReading { get => state.ScriptReading; set => state.ScriptReading = value; }
        public int ScriptCursor { get => state.ScriptCursor; set => state.ScriptCursor = value; }
        public List<OckCommandBlock> CommandBlocks => state.CommandBlocks;
        public int Field4B0 { get => state.Field34C; set => state.Field34C = value; }
        public int SkipNode { get => state.SkipNode; set => state.SkipNode = value; }
        public int Field21E => state.Field21E;
    }
}
