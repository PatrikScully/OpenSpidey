using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Mysterio;

public sealed partial class MysterioBrain
{
    private const int StompSound = 0x8136;

    /// <summary>The inlined CMysterio::LookMenacing (state 1).</summary>
    public void LookMenacing()
    {
        switch (state.AiSubstate)
        {
            case 0:
                host.Neutralize();
                host.AttachPlayerLookAt(1, 60, 341);
                host.RunAnimation(8, 0);
                state.AiSubstate++;
                break;
            case 1:
                if (host.AnimationFinished) host.RunAnimation(8, 0);
                break;
        }
    }

    /// <summary>The inlined CMysterio::SummonAttack (state 7): pulse this node's links at frame 58.</summary>
    public void SummonAttack()
    {
        switch (state.AiSubstate)
        {
            case 0: BeginReveal(); break;
            case 1:
                if (host.AnimationFrame >= 58)
                {
                    host.SendPulse(state.SourceNode);
                    state.AiSubstate++;
                }
                break;
            case 2:
                if (host.AnimationFinished) SetState(1);
                break;
        }
    }

    /// <summary>The inlined CMysterio::EnterP2 (state 8).</summary>
    public void EnterP2()
    {
        switch (state.AiSubstate)
        {
            case 0: BeginReveal(); break;
            case 1:
                if (host.AnimationFinished) SetState(1);
                break;
        }
    }

    private void BeginReveal()
    {
        host.Neutralize();
        host.RunAnimation(10, 0);
        state.AiSubstate++;
    }

    /// <summary>CMysterio::KickAttack (0x45D630), player height band 1.</summary>
    public void KickAttack()
    {
        switch (state.AiSubstate)
        {
            case 0:
                host.Neutralize();
                state.Flags218 &= ~8u;
                if (host.Random(2) != 0)
                {
                    host.RunAnimation(0, 0);
                    RotateToOptimalAttackAngle(-270, 40);
                    state.Field1F8 = 14;
                }
                else
                {
                    host.RunAnimation(1, 0);
                    RotateToOptimalAttackAngle(270, 40);
                    state.Field1F8 = 17;
                }
                state.AiSubstate++;
                return;
            case 1:
                if (host.AnimationFrame < 35) return;
                state.AiSubstate = 2;
                goto case 2;
            case 2:
                if ((state.Flags218 & 8) == 0 && host.AnimationFrame >= 40)
                {
                    host.ShakeCamera(host.Body.Position);
                    ShakePad();
                    state.Flags218 |= 8;
                    FixedVector3 impact = host.HookPosition(Hook(MysterioTables.StompHook, state.Field1F8));
                    host.StompEffect(impact);
                    host.PlaySoundAt(StompSound, impact);
                    int action = host.PlayerActionState;
                    if (action != 2 && action != 4 && CrapDistance(impact, host.PlayerPosition) < 0x109)
                    {
                        state.Field390 = 150;
                        state.AiSubstate++;
                        host.HitPlayer(new ActorHit(6, 0, 9, 20, default));
                        if (state.XaCooldown == 0) PlayHitTaunt();
                    }
                }
                goto case 3;
            case 3:
                if (host.AnimationFinished) SetState(1);
                return;
            default: return; // "Unknown substate."
        }
    }

    /// <summary>CMysterio::StompAttack (0x45CFF0), player height band 0.</summary>
    public void StompAttack()
    {
        switch (state.AiSubstate)
        {
            case 0:
                host.Neutralize();
                host.RunAnimation(host.Random(2) != 0 ? 7 : 6, 0);
                state.AiSubstate++;
                return;
            case 1:
                if (host.AnimationFrame >= 41)
                {
                    FixedVector3 impact = host.HookPosition(Hook(MysterioTables.StompHook, host.AnimationId != 7 ? 17 : 14));
                    host.StompEffect(impact);
                    host.PlaySoundAt(StompSound, impact);
                    if (state.PlayerLevel == 0)
                    {
                        int action = host.PlayerActionState;
                        if (action != 2 && action != 4)
                        {
                            state.Field390 = 150;
                            host.HitPlayer(new ActorHit(6, 0, 9, 25, default));
                            host.ShakeCamera(host.Body.Position);
                            ShakePad();
                            if (state.XaCooldown == 0) PlayHitTaunt();
                        }
                    }
                    state.AiSubstate++;
                }
                break;
            case 2: break;
            default: return; // "Unknown substate."
        }
        if (host.AnimationFinished) SetState(1);
    }

    /// <summary>CMysterio::SwipeAttack (0x45D8E0), player height band 2.</summary>
    public void SwipeAttack()
    {
        switch (state.AiSubstate)
        {
            case 0:
                host.Neutralize();
                state.Flags218 &= ~8u;
                if (host.Random(2) != 0)
                {
                    host.RunAnimation(5, 0);
                    state.Field1F8 = 8;
                    RotateToOptimalAttackAngle(-185, 50);
                }
                else
                {
                    host.RunAnimation(4, 0);
                    state.Field1F8 = 5;
                    RotateToOptimalAttackAngle(185, 50);
                }
                state.AiSubstate++;
                return;
            case 1:
                if (host.AnimationFrame < 40) return;
                if (MonitorAttack(state.Field1F8, MysterioTables.SwipeHook, 75))
                {
                    state.Field390 = 150;
                    host.HitPlayer(new ActorHit(6, 0, 9, 20, default));
                    if (state.XaCooldown == 0) PlayHitTaunt();
                    state.AiSubstate++;
                }
                else if (host.AnimationFrame - 40 > 8) state.AiSubstate++;
                break;
            case 2: break;
            default: return; // "Unknown substate."
        }
        if ((state.Flags218 & 8) == 0 && host.AnimationFrame >= 47)
        {
            host.ShakeCamera(host.Body.Position);
            ShakePad();
            state.Flags218 |= 8;
            FixedVector3 impact = host.HookPosition(Hook(MysterioTables.SwipeHook, state.Field1F8));
            host.StompEffect(impact);
            host.PlaySoundAt((312 - (host.Random(2) != 0 ? 1 : 0)) | 0x8000, impact);
        }
        if (host.AnimationFinished) SetState(1);
    }

    /// <summary>CMysterio::FireBoobies (0x45D200): the eye lasers, player height band 3 with an eye spot alive.</summary>
    public void FireBoobies()
    {
        switch (state.AiSubstate)
        {
            case 0:
            {
                host.Neutralize();
                state.Field1F8 = host.Random(2);
                if (state.LaserSound != 0) host.StopSound(state.LaserSound);
                state.LaserSound = 0;
                if (state.Field1F8 == 0) state.Field1F8 = -1;
                host.CycleAnimation(9);
                int rate = Difficulty(50, 65, 75, 75);
                int spread = host.Random(158);
                RotateToOptimalAttackAngle(state.Field1F8 * (spread + 717), rate);
                state.AiSubstate++;
                return;
            }
            case 1:
            {
                if ((host.CompletionFlags & 1) == 0) return;
                host.CompletionFlags &= ~1u;
                bool bothEyes = state.SoftSpots[8] is not null && state.SoftSpots[9] is not null;
                int rate = host.Difficulty switch
                {
                    0 => bothEyes ? 2 : 5,
                    1 => bothEyes ? 3 : 9,
                    _ => bothEyes ? 5 : 12
                };
                int spread = host.Random(158);
                RotateToOptimalAttackAngle(-(state.Field1F8 * (spread + 432)), rate);
                state.AiSubstate++;
                state.LaserTimer = 6;
                if (state.LaserSound == 0) state.LaserSound = host.PlaySound(0x813F);
                host.AttachStateSwitchMessage(17);
                return;
            }
            case 2:
                state.LaserTimer = RunTimer(state.LaserTimer);
                if (state.LaserTimer == 0)
                {
                    int delta = FixedAim.Calculate(host.Body.Position, host.PlayerPosition).Yaw - host.Body.Angles.Y;
                    if (delta < -2056) delta += 4096;
                    else if (delta > 2056) delta -= 4096;
                    if (Math.Abs(delta) > 910) { SetState(1); return; }
                    state.LaserTimer = 6;
                }
                if ((host.CompletionFlags & 1) != 0)
                {
                    host.CompletionFlags &= ~1u;
                    SetState(1);
                    return;
                }
                if ((state.SoftSpots[8] is null && state.SoftSpots[9] is null) || state.PlayerLevel != 3) { SetState(1); return; }
                for (int eye = 0; eye < 2; eye++)
                {
                    if (state.SoftSpots[8 + eye] is not { } spot) continue;
                    ActorAngles angles = spot.Angles;
                    if (host.FireLaser(eye, spot.Position, angles with { X = unchecked((short)(angles.X + 420)) }))
                    {
                        SetState(1);
                        return;
                    }
                }
                return;
            default: return; // "Unknown substate."
        }
    }

    /// <summary>CMysterio::GrabAttack (0x45DDE0), player height band 3 without eye spots.</summary>
    public void GrabAttack()
    {
        switch (state.AiSubstate)
        {
            case 0:
                host.Neutralize();
                host.RunAnimation(11, 0);
                RotateToOptimalAttackAngle(200, 60);
                state.AiSubstate++;
                return;
            case 1:
                if (host.AnimationFrame < 22) return;
                if (host.PlayerHealth <= 0) { state.AiSubstate = 2; return; }
                if (MonitorAttack(5, MysterioTables.GrabHook, 90))
                {
                    state.AiSubstate = 5;
                    if (state.XaCooldown == 0) { GrabTaunt(); return; }
                }
                if (host.AnimationFinished || host.AnimationFrame - 22 > 50) state.AiSubstate++;
                goto case 2;
            case 2:
                if (host.AnimationFinished)
                {
                    host.RunAnimation(21, 0);
                    state.AiSubstate++;
                }
                return;
            case 3: case 12: goto Finish;
            case 5:
                state.Field1F8 = 0;
                host.PlayerPlaySingleAnimation(151);
                host.PlayerPriorToDistanceAttack();
                host.ReplacePlayerAi(true);
                state.PlayerAiReplaced = true;
                state.SavedPlayerFlags = host.PlayerFlags;
                host.PlayerFlags = 0x3F001;
                state.AiSubstate++;
                goto case 6;
            case 6:
                if (host.AnimationFinished) { host.RunAnimation(22, 0); state.AiSubstate++; }
                break;
            case 7:
                if (host.AnimationFinished) { host.RunAnimation(12, 0); state.AiSubstate++; }
                break;
            case 8:
                if (host.AnimationFinished) { host.RunAnimation(13, 0); state.AiSubstate++; }
                break;
            case 9:
                if (host.AnimationFrame >= 25)
                {
                    state.AiSubstate = 10;
                    host.PlaySoundAt(0x8141, host.PlayerPosition);
                }
                goto case 10;
            case 10:
                state.Field1F8 = SnapSpideyToHand() ? 1 : 0;
                if (host.AnimationFrame < 41) return;
                state.AiSubstate++;
                ThrowSpidey(false);
                goto case 11;
            case 11:
                if (host.PlayerActionState != 4)
                {
                    state.AiSubstate++;
                    host.PlaySoundAt(0x813B, host.PlayerPosition);
                }
                goto Finish;
            default: return; // "Unknown substate!" (including 4).
        }
        state.Field1F8 = SnapSpideyToHand() ? 1 : 0;
        return;
    Finish:
        if (host.AnimationFinished) SetState(1);
    }

    /// <summary>The 0x3BC/0x3C0 grab taunt pair played when the grab hook lands with no XA cooling down.</summary>
    private void GrabTaunt()
    {
        int taunt = host.Random(3);
        if (state.GrabTaunt == taunt && ++taunt >= 3) taunt -= 3;
        state.GrabTaunt = taunt;
        (int bank, int track, int response)[] answers = [(57, 6, 150), (58, 9, 0), (58, 10, 110)];
        (int bank, int track, int priority) opening = taunt switch { 0 => (65, 2, 200), 1 => (65, 3, 200), _ => (65, 4, 200) };
        if (state.TauntAlternate == 0)
        {
            PlayTaunt(opening.bank, opening.track, opening.priority);
            state.TauntAlternate = 1;
            return;
        }
        (int bank, int track, int response) answer = answers[taunt];
        PlayTaunt(answer.bank, answer.track, 200);
        state.TauntAlternate = 0;
        if (answer.response != 0)
        {
            state.XaResponseKind = 1;
            state.XaResponseTimer = answer.response;
        }
    }

    /// <summary>CMysterio::SnapSpideyToHand (0x45DB60): hand basis from three part5 hook probes; true once within 30 units.</summary>
    public bool SnapSpideyToHand()
    {
        (short X, short Y, short Z) hand = MysterioTables.HandHook;
        FixedVector3 origin = host.HookPosition(new ActorHook(hand.X, hand.Y, hand.Z, 5));
        FixedVector3 forward = (host.HookPosition(new ActorHook(hand.X, hand.Y, unchecked((short)(hand.Z + 1024)), 5)) - origin) >> 6;
        FixedVector3 up = (host.HookPosition(new ActorHook(hand.X, unchecked((short)(hand.Y - 1024)), hand.Z, 5)) - origin) >> 6;
        FixedVector3 side = (host.HookPosition(new ActorHook(unchecked((short)(hand.X - 1024)), hand.Y, hand.Z, 5)) - origin) >> 6;
        host.SetPlayerRotation(Short(up), Short(forward), Short(side));
        if (state.Field1F8 != 0)
        {
            host.PlayerPosition = origin;
            return true;
        }
        FixedVector3 player = host.PlayerPosition;
        player = new(player.X + ((origin.X - player.X) >> 1), player.Y + ((origin.Y - player.Y) >> 1), player.Z + ((origin.Z - player.Z) >> 1));
        host.PlayerPosition = player;
        return CrapDistance(player, origin) < 0x1E;
    }

    /// <summary>CMysterio::ThrowSpidey (0x45E2A0); a nonzero argument zeroes the damage.</summary>
    public void ThrowSpidey(bool harmless)
    {
        host.PlayerFlags = state.SavedPlayerFlags;
        host.SetPlayerRotation(new(-4096, 0, 0), new(0, 4096, 0), new(0, 0, -4096));
        host.ReplacePlayerAi(false);
        state.PlayerAiReplaced = false;
        host.PlayerActionState = 4;
        state.Field390 = 150;
        host.HitPlayer(new ActorHit(6, 0, 9, (ushort)(harmless ? 0 : 25), default));
    }

    /// <summary>CMysterio::DieMyst (0x45E700, state 9).</summary>
    public void DieMyst()
    {
        switch (state.AiSubstate)
        {
            case 0:
                host.Neutralize();
                host.RunAnimation(16, 0);
                int ground = host.GroundHeight(host.Body.Position, 0, 5000);
                state.DeathStartY = host.Body.Position.Y;
                state.DeathGroundY = ground;
                if (state.HasHeadGlow) host.DeleteHeadGlow();
                state.HasHeadGlow = false;
                state.AiSubstate++;
                break;
            case 1:
                if (!host.AnimationFinished) break;
                host.CycleAnimation(17);
                host.ItemFlags |= 0x200;
                state.AiSubstate++;
                break;
            case 2:
            {
                int sine = GameAngle.Heading(unchecked(100 * (ushort)host.AttackClock) & 0xFFF).Sine;
                int term = unchecked(((160 * state.ScaleX) >> 12) * sine) >> 12;
                short scale = unchecked((short)(state.ScaleZ - (term < 0 ? -term : term)));
                state.ScaleZ = scale; state.ScaleY = scale; state.ScaleX = scale;
                host.Body.Position = host.Body.Position with
                {
                    Y = unchecked(state.DeathGroundY + scale * ((state.DeathStartY - state.DeathGroundY) >> 12))
                };
                if (scale <= 310)
                {
                    state.ScaleX = state.ScaleY = state.ScaleZ = 310;
                    host.RunAnimation(17, host.AnimationFrame);
                    state.AiSubstate++;
                }
                break;
            }
            case 3:
                if (!host.AnimationFinished) break;
                host.SendPulse(state.DeathPulseNode);
                state.AiSubstate++;
                host.SetXAVolume(0);
                break;
            case 4: break;
            default: break; // "Unknown substate!"
        }
    }

    private void PlayHitTaunt() => PlayTaunt(57, 5 - (host.Random(2) != 0 ? 1 : 0), 120);

    private int Difficulty(int easy, int normal, int hard, int other) => host.Difficulty switch
    {
        0 => easy, 1 => normal, 2 => hard, _ => other
    };

    private static ActorHook Hook((short X, short Y, short Z) offset, int part) =>
        new(offset.X, offset.Y, offset.Z, unchecked((ushort)part));

    private static FixedVector3 Short(FixedVector3 value) =>
        new(unchecked((short)value.X), unchecked((short)value.Y), unchecked((short)value.Z));
}
