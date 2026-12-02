using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Carnage;

/// <summary>SLineInfo after M3dColij_InitLineInfo (Length at 0x44) and M3dZone_LineToItem mode 1 (Distance at 0x40).</summary>
public readonly record struct CarnageLineHit(int Distance, int Length);

/// <summary>The engine boundaries CCarnage::AI (0x41C7F0), Hit, Grab and TugImpulse reach.</summary>
public interface ICarnageHost
{
    /// <summary>Body motion, CBaddy 0x288 completion flags and 0x2A8 behavior flags.</summary>
    ActorProcedureState Actor { get; }
    ActorProcedureList Procedures { get; }
    ThugMessageQueue Messages { get; }
    /// <summary>CItem 0x4 mFlags.</summary>
    ushort ItemFlags { get; }
    int ElapsedTicks { get; }
    /// <summary>CSuper 0x12A, 0x128 and 0x142 (TakeHit forces the finished byte).</summary>
    int AnimationId { get; }
    int AnimationFrame { get; }
    bool AnimationFinished { get; set; }
    /// <summary>CSuper::RunAnim(animation, 0, -1) (0x460C10).</summary>
    void RunAnimation(int animation);
    /// <summary>gDifficulty for Utils_GetValueFromDifficultyLevel (0x4E5DF0).</summary>
    int Difficulty { get; }
    /// <summary>gWhatIf (0x60CFC5) selects the alternative XA tables.</summary>
    bool WhatIf { get; }
    /// <summary>Rnd (0x4E5DA0).</summary>
    int Random(int bound);

    /// <summary>MechList: CBody 0x8 position, 0x60 velocity, 0xE0 collision flags, 0xE2 health, angle Y at 0x16.</summary>
    FixedVector3 PlayerPosition { get; }
    FixedVector3 PlayerVelocity { get; }
    ushort PlayerCollisionFlags { get; }
    short PlayerHealth { get; }
    short PlayerYaw { get; }
    /// <summary>CPlayer 0xE1C mActionState, 0xAD4 mIsCrawling and the wall/ceiling bytes 0x8E8/0x8E9.</summary>
    uint PlayerActionState { get; }
    bool PlayerIsCrawling { get; }
    bool PlayerOnWall { get; }
    bool PlayerOnCeiling { get; }
    /// <summary>MechList-&gt;Hit (vtable+0xC).</summary>
    void HitPlayer(ActorHit hit);
    /// <summary>CPlayer::GrabUpdate (0x4BB810) carrying this body's position and yaw.</summary>
    bool PlayerGrabUpdate(ref FixedVector3 position, ref short yaw);
    /// <summary>M3dColij_LineToSphere (0x452C30) against MechList at scale 4096.</summary>
    bool SweepHitsPlayer(FixedVector3 from, FixedVector3 to);

    /// <summary>Utils_GetGroundHeight(position, 0, 0x2000, 0); -1 when no ground is found.</summary>
    int GroundHeight(FixedVector3 position);
    /// <summary>Utils_LineOfSight(from, to, 0, 0).</summary>
    bool LineOfSight(FixedVector3 from, FixedVector3 to);
    /// <summary>M3dColij_InitLineInfo plus M3dZone_LineToItem(info, 1); null when pItem stays empty.</summary>
    CarnageLineHit? LineToItem(FixedVector3 start, FixedVector3 end);
    /// <summary>M3dUtils_GetDynamicHookPosition (0x4E5040) on this body.</summary>
    FixedVector3 GetHookPosition(ActorHook hook);
    /// <summary>M3d_BuildTransform (0x475F50), called by AI before DoPhysics.</summary>
    void BuildTransform();

    /// <summary>SFX_PlayPos(sound, &amp;mPos, 0) (0x471EA0).</summary>
    void PlayPositionalSound(int sound);
    /// <summary>Redbook_XAPlayPos(bank, slot, &amp;mPos, 0) (0x479D30).</summary>
    void PlayXa(int bank, int slot);
    /// <summary>gCarnageXaRelated (0x550D81): set while no XA is playing.</summary>
    bool XaIdle { get; }
    /// <summary>gCarnageXaRelatedTwo (0x68276C): post-XA countdown.</summary>
    int XaCooldown { get; }

    /// <summary>CAIProc_MonitorAttack (0x401C40).</summary>
    void AttachAttackMonitor(int startFrame, uint hookMask, int frames, uint completionMask);
    /// <summary>CAIProc_StateSwitchSendMessage (0x401E60) messaging this Carnage.</summary>
    void AttachStateSwitchMessage(CarnageState state, int message);

    /// <summary>CBaddy 0x104 trap (false) or 0x10C tug (true) web handle is non-null.</summary>
    bool WebHandleSet(bool tug);
    /// <summary>Mem_RecoverPointer on the handle then CTrapWebEffect::Burst (0x4F8600); false when nothing was recovered.</summary>
    bool BurstWeb(bool tug);
    /// <summary>pWhatever = 0 on the 0x104/0x10C handle.</summary>
    void ClearWebHandle(bool tug);
    /// <summary>mNumSegs of the recovered 0x104 web's line (field_44), or null when it cannot be recovered.</summary>
    int? TrapWebSegmentCount();

    /// <summary>new CSonicBubble (0xF8 bytes) with SetScale(0), its handle stored at 0x348.</summary>
    void CreateSonicBubble();
    /// <summary>CSonicBubble::SetScale on the recovered 0x348 handle; false when the bubble cannot be recovered.</summary>
    bool SetSonicBubbleScale(int scale);
    /// <summary>SendSignalToNode(ControlBaddyList, node) (0x4DFFB0).</summary>
    void SignalControlNode(int node);
    /// <summary>NumNodes (0x6B4670) and the node kind word / Trig_GetPosition (0x4E3940) / Trig_SendPulseToNode (0x4DFC20).</summary>
    int TriggerNodeCount { get; }
    ushort TriggerNodeKind(int node);
    FixedVector3 TriggerPosition(int node);
    void SendPulseToNode(int node);
    /// <summary>Initialise's boss setup: ExitLookaroundMode, CAMERAMODE 16, BossCamSpinRate 63, BossCamStationaryRadius 128, SetTripodInterpolation(4, 8, 4), gBossRelated = this.</summary>
    void EnterBossCamera();
    /// <summary>CameraList 0x2A8 BossCamStationaryRadius, written every AI frame.</summary>
    void SetBossCameraStationaryRadius(int radius);
    /// <summary>new CSymbioteBlade(start, MechList-&gt;mPos) (0x41AE40).</summary>
    void ThrowBlade(FixedVector3 start, FixedVector3 target);
    /// <summary>CCarnageElectrified created (0x4088A0(72)) or deleted for the 0x328 timer.</summary>
    void SetElectrified(bool present);
    /// <summary>CCarnage::DoMGSShadow (0x420010): footprint quad at the ground Y, or removal when null.</summary>
    void UpdateShadow(int? groundY);
}
