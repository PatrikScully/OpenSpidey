using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Actors.Venom;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Mysterio;

/// <summary>CMysterio constructor (0x45C910) and AI (0x45EF10) with the leaves it dispatches.</summary>
public sealed partial class MysterioBrain(MysterioState state, IMysterioHost host)
{
    private short stateFlagsIndex;

    /// <summary>One SLinkInfo from Trig_GetLinkInfoList (0x4DFE70): the linked node and its type1002 waypoint word.</summary>
    public readonly record struct Link(ushort Node, int Type);

    /// <summary>The CMysterio(i16*, i32) body after InitItem, minus the model bounds and head-glow allocation.</summary>
    public static void Construct(MysterioState state, IMysterioHost host, IReadOnlyList<Link> links, Action<int> setSecondPhaseGlobal)
    {
        ArgumentNullException.ThrowIfNull(state); ArgumentNullException.ThrowIfNull(host); ArgumentNullException.ThrowIfNull(links);
        ArgumentNullException.ThrowIfNull(setSecondPhaseGlobal);
        setSecondPhaseGlobal(0);
        int random = host.Random(660);
        host.ItemFlags |= 0x480;
        state.SummonTimer = ((random - 1320) >> 2) + 1320;
        state.PlayerLevel = 2;
        state.AttackDelay = 10;
        state.BehaviorFlags |= 0x10200;
        host.RunAnimation(0, 0);
        state.XaIdleTimer = 1200;
        state.HasHeadGlow = true;
        state.Health = 10000;
        // Trig_GetLinkInfoList(.., 20): the slot pointer advances per link, not per soft-spot type.
        int count = Math.Min(links.Count, 20);
        for (int index = 0; index < count; index++)
        {
            Link link = links[index];
            if (link.Type == 0) continue;
            if (link.Type == 12) { state.DeathPulseNode = link.Node; continue; }
            int softSpot = link.Type - 1;
            if (softSpot < 8)
            {
                if (index >= MysterioState.SoftSpotSlots)
                    throw new InvalidDataException("CMysterio soft-spot links overrun the eleven source slots.");
                state.SoftSpots[index] = host.CreateSoftSpot(100, link.Node, softSpot);
                state.SoftSpotHealth += 100;
            }
            else if (softSpot <= 10) state.EyeNodes[softSpot - 8] = link.Node;
            else throw new InvalidDataException("CMysterio link type is outside the source soft-spot table.");
        }
    }

    /// <summary>CMysterio::AI (0x45EF10).</summary>
    public void Advance()
    {
        state.XaCooldown = RunTimer(state.XaCooldown);
        state.Field328 = RunTimer(state.Field328);
        if (state.SoftSpots[10] is { } finalSpot)
        {
            if (state.SoftSpots[8] is not null || state.SoftSpots[9] is not null) finalSpot.BodyFlags &= ~0x10u;
            else
            {
                finalSpot.BodyFlags |= 0x10;
                state.Field328 = 666;
                if (finalSpot.MinorRadius == 0)
                {
                    if (state.XaCooldown == 0 && host.PlayerCanTalk()) PlayAndAttach(35, 11, 100);
                    finalSpot.MinorRadius = 150;
                    if (state.HasHeadGlow) HeadGlowAngry();
                }
            }
        }
        host.DoPhysics();
        if ((host.InputFlags & 1) != 0) EnterSecondPhase();
        if (host.HasProcedures) host.ExecuteProcedures();
        CheckOnSpideyLevel();
        PlayXAPlease();
        state.Field35C = RunTimer(state.Field35C);
        if ((state.Flags218 & 4) == 0)
        {
            state.SummonTimer = RunTimer(state.SummonTimer);
            if (state.SummonTimer == 0)
            {
                state.Flags218 |= 0x10;
                state.SummonTimer = ((host.Random(660) - 1320) >> 2) + 1320;
            }
        }
        if ((state.Flags218 & 0x40) != 0)
        {
            if (state.PlayerAiReplaced) ThrowSpidey(false);
            state.AiState = 9; state.AiSubstate = 0;
            state.Flags218 &= ~0x40u;
        }
        ProcessMessages();
        switch (state.AiState)
        {
            case 0:
                if ((state.Flags218 & 1) == 0)
                {
                    host.BeginBossCamera();
                    state.Flags218 |= 1;
                }
                SetState(8);
                break;
            case 1: LookMenacing(); break;
            case 2: KickAttack(); break;
            case 3: StompAttack(); break;
            case 4: GrabAttack(); break;
            case 5: SwipeAttack(); break;
            case 6: FireBoobies(); break;
            case 7: SummonAttack(); break;
            case 8: EnterP2(); break;
            case 9: DieMyst(); break;
            default: break; // "Unknown state." through nullsub_1.
        }
        host.BuildTransform();
        PlaceAttachments();
    }

    /// <summary>The CBody 0x44 bit1 branch of AI: three eye soft spots (130 each) and the second-phase restart.</summary>
    private void EnterSecondPhase()
    {
        if (state.PlayerAiReplaced) ThrowSpidey(false);
        host.InputFlags &= unchecked((ushort)~1);
        state.Flags218 |= 4;
        state.Field328 = 60;
        for (int slot = MysterioState.EyeSoftSpotFirst; slot < MysterioState.SoftSpotSlots; slot++)
        {
            int node = state.EyeNodes[slot - MysterioState.EyeSoftSpotFirst];
            state.SoftSpots[slot] = host.CreateSoftSpot(130, node == 0 ? ushort.MaxValue : unchecked((ushort)node), slot);
            state.SoftSpotHealth += 130;
        }
        state.Health = 10000;
        SetState(8);
        host.SetSecondPhaseGlobal(1);
    }

    /// <summary>The 0x324 AngryMode block: per section Rnd(4096) into 0x7C and Rnd(0)+550 into 0x5C.</summary>
    private void HeadGlowAngry()
    {
        host.BeginHeadGlowAnger();
        Span<int> phase = stackalloc int[8], period = stackalloc int[8];
        for (int section = 0; section < 8; section++)
        {
            period[section] = host.Random(4096);
            phase[section] = host.Random(0) + 550;
        }
        host.HeadGlowAngry(phase, period);
    }

    /// <summary>Messages: code 17 stops the laser loop; every message is consumed.</summary>
    private void ProcessMessages()
    {
        if (host.Messages.Head is null) return;
        for (Thugs.ThugMessage? message = host.Messages.Head; message is not null; message = message.Next)
        {
            if ((state.AiState != 9 || message.Code >= 11) && message.Code == 17)
            {
                if (state.LaserSound != 0) host.StopSound(state.LaserSound);
                state.LaserSound = 0;
            }
            message.Flags |= 1;
        }
        host.Messages.Cleanup();
    }

    /// <summary>The AI tail: head glow, the eleven soft-spot mounts and both CMystFoot items.</summary>
    private void PlaceAttachments()
    {
        if (state.HasHeadGlow) host.PlaceHeadGlow(host.HookPosition(new ActorHook(0, -11000, -2500, 1)));
        for (int slot = 0; slot < MysterioState.SoftSpotSlots; slot++)
        {
            if (state.SoftSpots[slot] is not { } spot) continue;
            MysterioSoftSpotMount mount = MysterioTables.SoftSpotMounts[slot];
            spot.Position = host.HookPosition(new ActorHook(unchecked((short)mount.X), unchecked((short)mount.Y),
                unchecked((short)mount.Z), unchecked((ushort)mount.Part)));
            ActorAngles angles = host.PartAngles(mount.Part);
            spot.Angles = new(unchecked((short)((angles.X + mount.PitchOffset) & 0xFFF)),
                unchecked((short)((angles.Y + mount.YawOffset) & 0xFFF)), unchecked((short)((angles.Z + mount.RollOffset) & 0xFFF)));
        }
        if (host.FootPresent(0)) host.PlaceFoot(0, host.HookPosition(new ActorHook(400, 2550, -1000, 14)), host.Body.Angles);
        if (host.FootPresent(1)) host.PlaceFoot(1, host.HookPosition(new ActorHook(-400, 2550, -1000, 17)), host.Body.Angles);
    }

    /// <summary>CMysterio::CheckOnSpideyLevel (0x45E450).</summary>
    public void CheckOnSpideyLevel()
    {
        int playerY = host.PlayerPosition.Y;
        int previous = state.PlayerLevel;
        if (playerY > -3112960) state.PlayerLevel = 0;
        else if (playerY > -5652480) state.PlayerLevel = 1;
        else state.PlayerLevel = (playerY <= -8192000 ? 1 : 0) + 2;
        if (previous != state.PlayerLevel)
        {
            if (state.PlayerLevel is >= 0 and <= 3) state.AttackDelay = 15;
            if (host.Difficulty == 0) state.AttackDelay = (30000 * state.AttackDelay) >> 12;
            else if (host.Difficulty == 1) state.AttackDelay = (20000 * state.AttackDelay) >> 12;
            for (int slot = 0; slot < MysterioState.SoftSpotSlots; slot++)
            {
                if (state.SoftSpots[slot] is not { } spot) continue;
                if (MysterioTables.SoftSpotMounts[slot].Level == state.PlayerLevel) spot.BodyFlags |= 0x10;
                else spot.BodyFlags &= ~0x10u;
            }
        }
        if (state.Field390 != 0) state.Field390 = RunTimer(state.Field390);
        else if (state.AttackDelay != 0 && (CheckStateFlags() & 2) == 0)
        {
            state.AttackDelay = RunTimer(state.AttackDelay);
            if (state.AttackDelay == 0) state.Flags218 |= 2;
        }
        if ((CheckStateFlags() & 1) == 0) return;
        if ((state.Flags218 & 0x10) != 0)
        {
            state.Flags218 &= ~0x10u;
            if ((state.Flags218 & 4) == 0) SetState(7);
        }
        else if ((state.Flags218 & 2) != 0)
        {
            state.Flags218 &= ~2u;
            switch (state.PlayerLevel)
            {
                case 0: SetState(3); break;
                case 1: SetState(2); break;
                case 2: SetState(5); break;
                case 3: SetState(state.SoftSpots[8] is not null || state.SoftSpots[9] is not null ? 6 : 4); break;
                default: break; // "Now how, I said how in the hell did this happen?"
            }
            state.PlayerLevel = 666;
        }
    }

    /// <summary>CMysterio::PlayXAPlease (0x45E8A0): delayed responses, then the idle taunt table.</summary>
    public void PlayXAPlease()
    {
        int mask = state.XaPlayedMask;
        if (state.XaResponseTimer != 0)
        {
            state.XaResponseTimer = RunTimer(state.XaResponseTimer);
            if (state.XaResponseTimer != 0) return;
            if (state.XaResponseKind == 0)
            {
                if (!host.PlayerCanTalk()) return;
                int track = host.Random(2) != 0 ? 8 : 10;
                PlayAndAttach(35, track, 100);
            }
            else if (state.XaResponseKind == 1)
            {
                if (state.AiState != 4) return;
                if (host.Random(2) != 0) PlayAndAttach(65, 2, 100);
                else PlayAndAttach(35, 9, 100);
            }
            return; // "Unknown xa response" otherwise.
        }
        if (mask == 0x1FFF) return;
        state.XaIdleTimer = RunTimer(state.XaIdleTimer);
        if (state.XaCooldown != 0 || state.XaIdleTimer != 0) return;
        if ((CheckStateFlags() & 4) == 0 || !host.PlayerCanTalk()) return;
        int choice = host.Random(13);
        int search = mask;
        if (((1 << choice) & state.XaPlayedMask) != 0)
        {
            for (search = 0; search < 13; search++)
            {
                if (++choice == 13) choice = 0;
                if (((1 << choice) & state.XaPlayedMask) == 0) search = 666;
            }
        }
        if (search == 13) return;
        switch (choice)
        {
            case 0:
                if (state.PlayerLevel != 0) break;
                PlayAndAttach(65, 0, 100); return;
            case 1: case 2: case 3:
                if (state.Field35C == 0) break;
                PlayAndAttach(65, choice + 4, 100); return;
            case 4: PlayAndAttach(65, 10, 100); return;
            case 5:
                int track = host.Random(4) + 11;
                PlayAndAttach(65, track, 100); return;
            case 6: PlayAndAttach(65, 15, 100); return;
            case 7: case 8: case 9: case 10: case 11:
                PlayAndAttach(35, choice - 4, 100); return;
            case 12:
                if (!host.PlayXA(57, 0, 100)) return;
                state.XaCooldown = 480;
                state.XaPlayedMask |= 0x1000;
                state.XaResponseTimer = 110;
                state.XaResponseKind = 0;
                break;
        }
        if (mask != state.XaPlayedMask) state.XaIdleTimer = ((host.Random(600) - 1200) >> 2) + 1200;
    }

    /// <summary>CMysterio::PlayAndAttachXAPlease with the player as the attached body.</summary>
    private void PlayAndAttach(int bank, int track, int priority)
    {
        if (!host.PlayXA(bank, track, priority)) return;
        state.XaResponseTimer = 0;
        state.XaCooldown = 480;
        host.AttachPlayerXA(bank, track);
    }

    /// <summary>CMysterio::MystRedbook_XAPlayPos without attaching (taunts heard as Mysterio's voice).</summary>
    private void PlayTaunt(int bank, int track, int priority)
    {
        if (!host.PlayXA(bank, track, priority)) return;
        state.XaResponseTimer = 0;
        state.XaCooldown = 480;
    }

    /// <summary>CMysterio::MonitorAttack (0x45CDA0).</summary>
    public bool MonitorAttack(int part, (short X, short Y, short Z) offset, int extraRadius)
    {
        var hook = new ActorHook(offset.X, offset.Y, offset.Z, unchecked((ushort)part));
        if (state.PreviousHookClock == unchecked(host.AttackClock - 1))
        {
            FixedVector3 current = host.HookPosition(hook);
            int radius = host.PlayerMinorRadius;
            bool hit = host.PlayerSphereHit(state.PreviousHook, current, ((radius + extraRadius) << 12) / radius);
            state.PreviousHook = current;
            state.PreviousHookClock = host.AttackClock;
            return hit;
        }
        state.PreviousHook = host.HookPosition(hook);
        state.PreviousHookClock = host.AttackClock;
        return false;
    }

    /// <summary>CMysterio::RotateToOptimalAttackAngle (0x45CF10).</summary>
    public void RotateToOptimalAttackAngle(int offset, int rate)
    {
        int yaw = host.Body.Angles.Y;
        int delta = Wrap(FixedAim.Calculate(host.Body.Position, host.PlayerPosition).Yaw - yaw);
        delta = Wrap(delta - offset);
        host.AttachLookAtYaw(delta + yaw, 1, rate, 200);
    }

    private static int Wrap(int delta)
    {
        if (delta < -2056) return delta + 4096;
        return delta > 2056 ? delta - 4096 : delta;
    }

    /// <summary>CBaddy::CheckStateFlags (0x403160) on the 0x54DEE0 table, cached in CBaddy 0x314.</summary>
    private ushort CheckStateFlags()
    {
        (ushort State, ushort Flags)[] entries = MysterioTables.StateFlags;
        int current = state.AiState;
        if (stateFlagsIndex < 0)
        {
            if (unchecked((ushort)current) == -stateFlagsIndex) return 0;
        }
        else if (unchecked((ushort)current) == entries[stateFlagsIndex].State) return entries[stateFlagsIndex].Flags;
        for (int index = 0; index < entries.Length; index++)
        {
            if (unchecked((ushort)current) != entries[index].State) continue;
            stateFlagsIndex = unchecked((short)index);
            return entries[index].Flags;
        }
        stateFlagsIndex = unchecked((short)-unchecked((ushort)current));
        return 0;
    }

    /// <summary>CBaddy::RunTimer (0x402BE0).</summary>
    private int RunTimer(int timer)
    {
        timer = unchecked(timer - host.ElapsedTicks);
        return timer < 0 ? 0 : timer;
    }

    private void SetState(int value)
    {
        state.AiState = value;
        state.AiSubstate = 0;
    }

    /// <summary>The inlined CMysterio::ShakePad.</summary>
    private void ShakePad()
    {
        if (!host.VibrationEnabled) return;
        if (unchecked((ushort)host.ActuatorTime(0, 0)) <= 2) host.ActuatorOn(0, 6, 0, 1);
        if (unchecked((ushort)host.ActuatorTime(0, 1)) <= 2) host.ActuatorOn(0, 10, 1, 200);
    }

    private static uint CrapDistance(FixedVector3 first, FixedVector3 second) =>
        unchecked((uint)VenomNodeStates.CrapDistance(first, second));
}
