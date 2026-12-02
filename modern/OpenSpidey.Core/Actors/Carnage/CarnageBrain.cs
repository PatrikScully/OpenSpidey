using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Carnage;

/// <summary>CCarnage constructor (0x41BB10) and AI (0x41C7F0) with every state leaf it dispatches.</summary>
public sealed partial class CarnageBrain(CarnageState state, ICarnageHost host)
{
    /// <summary>CBaddy 0x31C state bits dispatched by AI.</summary>
    public const int Initialising = 1, Selecting = 2, AxeSlash = 4, DoubleAxeSlash = 8, Blades = 0x10, StretchAdvance = 0x20,
        StretchJump = 0x40, Trapped = 0x80, TugTrapped = 0x100, Yanked = 0x200, Hurt = 0x400, Dying = 0x800, Burning = 0x1000,
        Grabbed = 0x2000, Laughing = 0x4000;

    /// <summary>Aims use gCarnageVector (0x56F3F0), zeroed only by its static initializer (0x4199D0); the bubble/arena XZ distances use the
    /// global zero vector 0x60D9D0. Both are the origin.</summary>
    private static readonly FixedVector3 ArenaCentre = default;

    public CarnageState State => state;

    /// <summary>The CCarnage fields stored by 0x41BB10 after SquirtPos/SquirtAngles and InitItem("carnage").</summary>
    public static void Construct(CarnageState state, ushort firstLink)
    {
        ArgumentNullException.ThrowIfNull(state);
        state.Field330 = 0;
        state.Field334 = default;
        state.Field370 = default;
        state.HiddenParts = CarnageState.HandHiddenParts;
        state.AiState = Initialising;
        state.Health = 3000;
        state.MinorRadius = 160;
        state.Field21E = 100;
        state.Field35C = 1;
        state.Field354 = 241;
        state.Field358 = firstLink;
    }

    /// <summary>CCarnage::AI (0x41C7F0).</summary>
    public void Advance()
    {
        if (state.Field340 != 0)
        {
            state.Field340 = unchecked(state.Field340 - host.ElapsedTicks);
            if (state.Field340 < 0) state.Field340 = 0;
        }
        int current = state.AiState;
        state.HiddenParts = CarnageState.HandHiddenParts;
        host.SetBossCameraStationaryRadius(current == Grabbed ? 0 : 128);
        DoSonicBubbleProcessing();
        host.BuildTransform();
        DoPhysics();
        state.Field364 = unchecked(host.Actor.Body.Position.Y + (state.Field21E << 12));
        DoMGSShadow();
        ProcessMessages();
        if (host.Procedures.Count != 0) host.Procedures.Execute(host.ElapsedTicks);
        Dispatch();
        UpdateElectrified();
    }

    private void Dispatch()
    {
        switch (state.AiState)
        {
            case Trapped: GetTrapped(); break;
            case Initialising: Initialise(); break;
            case Selecting: SelectAttack(); break;
            case AxeSlash: AxeHandSlash(); break;
            case DoubleAxeSlash: DoubleAxeHandSlash(); break;
            case Blades: ThrowBlades(); break;
            case StretchAdvance: StretchJumpAdvance(); break;
            case StretchJump: StretchJumpFlow(); break;
            case Burning: BurnInBubble(); break;
            case Grabbed: GettingGrabbed(); break;
            case Laughing: Laugh(); break;
            case TugTrapped: TugWebTrapped(); break;
            case Yanked: GetYankedBySpidey(); break;
            case Hurt: TakeHit(); break;
            case Dying: DieCarnage(); break;
            default:
                // The original only prints "Unknown state" through nullsub_1.
                break;
        }
    }

    /// <summary>The AI message walk: codes 5 (trap), 6 (tug), 0xE and 0xF (burst the 0x104/0x10C web); all are consumed.</summary>
    private void ProcessMessages()
    {
        ThugMessageQueue messages = host.Messages;
        if (messages.Head is null) return;
        for (ThugMessage? message = messages.Head; message is not null; message = message.Next)
        {
            if (state.AiState != Dying)
            {
                switch (message.Code)
                {
                    case 5:
                        if (state.AiState != Trapped)
                        {
                            state.Field218 &= 0xFFFFFFF8;
                            StopMoving();
                            SetState(Trapped);
                        }
                        else
                        {
                            state.Field1F8 = 0;
                            state.AiSubstate = 2;
                        }
                        break;
                    case 6:
                        SetState(TugTrapped);
                        break;
                    case 0xE:
                    case 0xF:
                        bool tug = message.Code == 0xF;
                        if (host.WebHandleSet(tug))
                        {
                            host.BurstWeb(tug);
                            host.ClearWebHandle(tug);
                        }
                        break;
                }
            }
            message.Flags |= 1;
        }
        messages.Cleanup();
    }

    /// <summary>The 0x328 tail: a CCarnageElectrified wrap exists while the timer outlasts this update.</summary>
    private void UpdateElectrified()
    {
        if (state.Field328 <= host.ElapsedTicks)
        {
            state.Field328 = 0;
            if (state.ElectrifiedPresent)
            {
                host.SetElectrified(false);
                state.ElectrifiedPresent = false;
            }
            return;
        }
        state.Field328 = unchecked(state.Field328 - host.ElapsedTicks);
        if (!state.ElectrifiedPresent)
        {
            host.SetElectrified(true);
            state.ElectrifiedPresent = true;
        }
    }

    /// <summary>AI's inlined 0x800 case (CCarnage::DieCarnage with PulseL8A5Node).</summary>
    public void DieCarnage()
    {
        switch (state.AiSubstate)
        {
            case 0:
                StopMoving();
                state.Field218 &= 0xFFFFFFF8;
                host.RunAnimation(36);
                state.AiSubstate++;
                break;
            case 1:
                if (!host.AnimationFinished) return;
                PulseL8A5Node();
                state.AiSubstate++;
                break;
        }
    }

    /// <summary>Pulses the first kind-1 trigger node authored at the origin; "Node not found" otherwise.</summary>
    private void PulseL8A5Node()
    {
        for (int node = 1; node < host.TriggerNodeCount; node++)
        {
            if (host.TriggerNodeKind(node) != 1 || host.TriggerPosition(node) != default) continue;
            host.SendPulseToNode(node);
            return;
        }
    }

    /// <summary>CCarnage::DoMGSShadow (0x420010) guard; the footprint quad itself is the host's.</summary>
    private void DoMGSShadow() =>
        host.UpdateShadow((host.ItemFlags & 1) != 0 || state.Field364 == -1 ? null : state.Field364);

    private void SetState(int value)
    {
        state.AiState = value;
        state.AiSubstate = 0;
    }

    private void StopMoving() => host.Actor.Body.Velocity = default;

    /// <summary>CCarnage::PlayXA, inlined: Redbook_XAPlayPos only when Rnd(100) &lt;= chance.</summary>
    private void PlayXA(ReadOnlySpan<int> table, int index, int chance)
    {
        if (host.Random(100) <= chance) host.PlayXa(table[index], table[index + 1]);
    }

    /// <summary>Picks an even Rnd(count) pair from the normal or WhatIf XA table.</summary>
    private void PlayRandomXA(ReadOnlySpan<int> normal, ReadOnlySpan<int> whatIf, int count, int chance)
    {
        ReadOnlySpan<int> table = host.WhatIf ? whatIf : normal;
        int index = host.Random(count) & ~1;
        PlayXA(table, index, chance);
    }

    /// <summary>The swing sound SFX_PlayPos((Rnd(6) + 0x1DC) | 0x8000).</summary>
    private void PlaySwingSound() => host.PlayPositionalSound((host.Random(6) + 0x1DC) | 0x8000);

    /// <summary>Utils_GetValueFromDifficultyLevel (0x4E5DF0).</summary>
    private int DifficultyValue(int easy, int normal, int hard, int alternative) => host.Difficulty switch
    {
        0 => easy,
        1 => normal,
        2 => hard,
        _ => alternative
    };

    /// <summary>Utils_XZDist (0x4E61A0).</summary>
    private static int XZDistance(FixedVector3 first, FixedVector3 second)
    {
        int x = unchecked(first.X - second.X) >> 12;
        int z = unchecked(first.Z - second.Z) >> 12;
        return FixedVectorMath.OriginalSquareRoot(unchecked(x * x + z * z));
    }

    private static int Abs(int value) => value < 0 ? unchecked(-value) : value;
}
