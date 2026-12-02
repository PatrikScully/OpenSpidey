using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Mysterio;

/// <summary>Scene services CMysterio::AI (0x45EF10) and its leaves reach through globals, the player and the item lists.</summary>
public interface IMysterioHost
{
    ActorBodyMotion Body { get; }
    ThugMessageQueue Messages { get; }
    /// <summary>CBody 0x80.</summary>
    int ElapsedTicks { get; }
    /// <summary>Attack clock 0x5FCCF4.</summary>
    int AttackClock { get; }
    /// <summary>gDifficulty 0x54D474.</summary>
    int Difficulty { get; }
    int AnimationId { get; }
    /// <summary>CItem 0x128.</summary>
    int AnimationFrame { get; }
    /// <summary>CItem 0x142.</summary>
    bool AnimationFinished { get; }
    /// <summary>CItem 4.</summary>
    ushort ItemFlags { get; set; }
    /// <summary>CBody 0x44 input flags; bit1 is the trigger signal that starts the second phase.</summary>
    ushort InputFlags { get; set; }
    /// <summary>CBaddy 0x288 AIProc completion bits.</summary>
    uint CompletionFlags { get; set; }
    bool HasProcedures { get; }
    void ExecuteProcedures();

    FixedVector3 PlayerPosition { get; set; }
    short PlayerHealth { get; }
    /// <summary>CPlayer 0xDC.</summary>
    ushort PlayerMinorRadius { get; }
    /// <summary>CPlayer 0xE1C.</summary>
    int PlayerActionState { get; set; }
    /// <summary>CPlayer::CanITalkRightNow (0x4B9730).</summary>
    bool PlayerCanTalk();
    /// <summary>MechList vtable slot3.</summary>
    void HitPlayer(ActorHit hit);
    /// <summary>Utils_CheckObjectCollision(start, end, .., MechList, 0, scale) (0x452C30) against the player only.</summary>
    bool PlayerSphereHit(FixedVector3 start, FixedVector3 end, int radiusScale);

    int Random(int bound);
    /// <summary>CSuper::RunAnim(animation, frame, -1) (0x460C10) and CycleAnim(animation, 1) (0x460D00).</summary>
    void RunAnimation(int animation, int frame);
    void CycleAnimation(int animation);
    /// <summary>CBaddy::Neutralize (0x4040E0).</summary>
    void Neutralize();
    /// <summary>CBaddy::DoPhysics(0) (0x404C50).</summary>
    void DoPhysics();
    /// <summary>M3d_BuildTransform (0x475F50).</summary>
    void BuildTransform();
    /// <summary>CAIProc_LookAt(this, MechList, 0, mask, rate, tolerance) (0x401180).</summary>
    void AttachPlayerLookAt(uint completionMask, int rate, int tolerance);
    /// <summary>CAIProc_LookAt(this, yaw, mask, rate, tolerance) (0x4012F0).</summary>
    void AttachLookAtYaw(int yaw, uint completionMask, int rate, int tolerance);
    /// <summary>CAIProc_StateSwitchSendMessage(this, message) (0x401E60).</summary>
    void AttachStateSwitchMessage(int message);
    /// <summary>M3dUtils_GetDynamicHookPosition (0x453EE0) and M3dUtils_GetPartAngles (0x454040) on this CSuper.</summary>
    FixedVector3 HookPosition(ActorHook hook);
    ActorAngles PartAngles(int part);
    /// <summary>Utils_GetGroundHeight(position, above, below, null) (0x4E6840).</summary>
    int GroundHeight(FixedVector3 position, int above, int below);
    /// <summary>Trig_SendPulse(Trig_GetLinksPointer(node)) (0x4DFD30, 0x4E3880).</summary>
    void SendPulse(int node);

    /// <summary>Redbook_XAPlay (0x479EE0), CBody::AttachXA (0x4603D0) on the player, Redbook_XASetVol (0x4798A0).</summary>
    bool PlayXA(int bank, int track, int priority);
    void AttachPlayerXA(int bank, int track);
    void SetXAVolume(int volume);
    /// <summary>SFX_PlayPos (0x471EA0), SFX_Play(id, 0x3FFF, 0) (0x471C50) and SFX_Stop (0x4723D0).</summary>
    int PlaySoundAt(int sound, FixedVector3 position);
    int PlaySound(int sound);
    void StopSound(int handle);
    /// <summary>CCamera::Shake(mPos, CAMERASHAKE_BIG) (0x416880) and the gSaveGame vibration pad pulses.</summary>
    void ShakeCamera(FixedVector3 position);
    bool VibrationEnabled { get; }
    int ActuatorTime(int controller, int actuator);
    void ActuatorOn(int controller, int duration, int actuator, int strength);
    /// <summary>CCamera::SetMode(17), BossCamSpinRate 511, SetTripodInterpolationMode(4, 8, 4), gBoss 0x56E998 = this.</summary>
    void BeginBossCamera();

    /// <summary>new CSoftSpot(this, health, node, index) (0x45F700) attached to the baddy list.</summary>
    MysterioSoftSpotState CreateSoftSpot(short health, ushort node, int index);
    /// <summary>Mem_RecoverPointer of the 0x360/0x368 CMystFoot handles, then the type413 foot item placement.</summary>
    bool FootPresent(int foot);
    void PlaceFoot(int foot, FixedVector3 position, ActorAngles angles);
    /// <summary>The 0x324 CMysterioHeadGlow anger: 0xA4 = 1 and SetRGB(255, 50, 0), then the 0x5C/0x7C section tables and goldfish/circle AngryMode.</summary>
    void BeginHeadGlowAnger();
    void HeadGlowAngry(ReadOnlySpan<int> firstTable, ReadOnlySpan<int> secondTable);
    void PlaceHeadGlow(FixedVector3 position);
    void DeleteHeadGlow();
    /// <summary>Mysterio_Stomp (0x45BAE0) sparks and rings.</summary>
    void StompEffect(FixedVector3 position);
    /// <summary>The shared CMysterioLaser 0 or 1 (handles 0x60D980/0x60D988), created on first use, then SetPos (0x45B5E0); true when it hit the player.</summary>
    bool FireLaser(int laser, FixedVector3 origin, ActorAngles direction);
    /// <summary>gSecondPhase 0x60D880.</summary>
    void SetSecondPhaseGlobal(int value);

    /// <summary>CPlayer::PlaySingleAnim(animation, 0, -1) (0x4C9130).</summary>
    void PlayerPlaySingleAnimation(int animation);
    /// <summary>CPlayer::PriorToVenomDistanceAttack(CPlayer 0xC6C) (0x4B9420).</summary>
    void PlayerPriorToDistanceAttack();
    /// <summary>CPlayer 0x194 flags.</summary>
    int PlayerFlags { get; set; }
    /// <summary>CPlayer 0x554: install SpideyAI_ThrownByMysterio (0x45E3B0), or restore the routine it replaced.</summary>
    void ReplacePlayerAi(bool thrownByMysterio);
    /// <summary>CPlayer 0x164..0x174 rotation matrix, written column by column (0x164/0x16A/0x170 is column0).</summary>
    void SetPlayerRotation(FixedVector3 column0, FixedVector3 column1, FixedVector3 column2);
}
