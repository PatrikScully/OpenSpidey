using OpenSpidey.Assets.Animation;
using OpenSpidey.Assets.Models;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Actors.Venom;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Player;
using OpenSpidey.Game.Player;

namespace OpenSpidey.Game.Actors;

/// <summary>CVenom combat boundaries: MechList player fields, trap/tug web contacts, world line probe and pose joints.</summary>
public partial class GodotVenomActor : IVenomCombatHost, IActorAttackMonitorHost
{
    private FixedJointTransform[] hookPose = [];
    private VenomPlayerAi heldAi;
    public IVenomCombatHost? Combat => this;
    private GodotPlayer RequirePlayer() =>
        registry.Player ?? throw new InvalidOperationException("CVenom combat states require MechList.");
    public uint PlayerActionState => RequirePlayer().Combat.State.ActionState;
    public short PlayerHealth => RequirePlayer().Combat.State.Health;
    public int PlayerField36C => RequirePlayer().Combat.State.Field36C;
    public bool PlayerCrawling => RequirePlayer().Combat.State.IsCrawling;
    public byte PlayerField8E8 => RequirePlayer().Combat.State.Field8E8;
    public byte PlayerField8E9 => RequirePlayer().Combat.State.Field8E9;
    public bool WhatIf => registry.Environment.WhatIf;
    public int PlayerAnimationId => RequirePlayer().Model.ClipId;
    public int PlayerAnimationFrame => RequirePlayer().Model.Playback.Frame;
    public bool PlayerAnimationFinished => RequirePlayer().Controller.AnimationFinished;
    public ushort PlayerItemFlags
    {
        get => RequirePlayer().ActorState.ItemFlags;
        set => RequirePlayer().ActorState.ItemFlags = value;
    }
    public void SetAnimationFrame(int frame) => Model.SetSourceAnimationFrame(frame);

    private IThugTrapWeb? Web(bool tug) => configuration.RecoverWeb(this, tug);
    public bool WebHeld(bool tug) => Web(tug) is not null;
    public void BurstWeb(bool tug) => Web(tug)?.Burst();
    public int TrapWebHookCount() => Web(false) switch
    {
        null => -1,
        TrapWebEffect web => web.HookCount,
        _ => throw new NotSupportedException("Venom trap webs must be CTrapWebEffect contacts.")
    };

    // Joints 16/17 (venom pose links at 0x55A3B4) and CVenomWrap ribbons are not posed/rendered yet.
    public void SetArmPose(FixedVector3 first, FixedVector3 second) { }

    public void SendSelfMessage(int code) => Messages.Enqueue(new ThugMessage(code, this));

    public VenomLineHit? LineToItem(FixedVector3 start, FixedVector3 end)
    {
        int length = VenomLineProbe.Length(start, end);
        if (length <= 0 || World.Trace(start, end) is not { } hit) return null;
        return new VenomLineHit(FixedVectorMath.OriginalDistance(start, hit.Position), length);
    }

    // CVenomElectrified spawns CSkinGoo particles (0x4E9540, 0x43A690); only the existence flag is tracked here.
    public void SetElectrified(bool present) { }

    // CWeb (0x4F5DA0) and CVenomWrap (0x4E8D90) are visual; WebHeld/WrapHeld on VenomState still advance the AI.
    public void DeleteWeb() { }

    public FixedVector3 DynamicHookPosition(ActorHook hook)
    {
        if (hook.PartIndex >= Model.SourcePartCount) return Body.Position;
        if (hookPose.Length != Model.SourcePartCount) hookPose = new FixedJointTransform[Model.SourcePartCount];
        for (int part = 0; part < hookPose.Length; part++) hookPose[part] = Model.GetSourcePartPose(part);
        return ActorHookPosition.Evaluate(Body.Position, Body.Position >> 12, SourceTransformBasis, hookPose, hook);
    }

    public void AttachAttackMonitor(int startFrame, uint hookMask, int frameCount, uint completionMask) =>
        Procedures.Attach(new ActorAttackMonitorProcedure(Actor, this, startFrame, hookMask, frameCount, completionMask));

    public int DomeCount => configuration.PlayerBinding?.Invoke().Web.Domes?.DomeCount ?? 0;
    public ushort AttackDamage => Variables.Damage;
    public FixedVector3 GetActorHookPosition(ActorHook hook) => DynamicHookPosition(hook);
    public bool CollideWithPlayer(FixedVector3 from, FixedVector3 to, int collisionScale, out ActorHook hitHook) =>
        RequirePlayer().Combat.CollideWithPlayer(from, to, collisionScale, out hitHook);
    public void CreateCombatImpactEffect(FixedVector3 position, int flags) { }
    public void PlayPositionSound(ushort sound, FixedVector3 position, int volume) =>
        registry.Sounds?.PlayAt(sound, position, registry.SoundListener());
    public void Victorious() { }

    public void BeginPlayerHold(VenomPlayerAi ai, FixedVector3 direction)
    {
        GodotPlayer player = RequirePlayer();
        GodotPlayerDistanceAttackPreparation prep = (configuration.PlayerBinding?.Invoke().Web.DistanceAttackPreparation)
            ?? throw new InvalidOperationException("CVenom grab requires PriorToVenomDistanceAttack (DistanceAttackPreparation).");
        FixedVector3 forward = player.Combat.State.ForwardDirection;
        FixedVector3 orient = direction != default ? direction
            : forward != default ? forward : player.Controller.Orientation.Forward;
        prep.Prepare(orient);
        player.Combat.PlaySingleAnimation(183, 0, -1);
        heldAi = ai;
        player.Combat.InstallPlayerAi(() => VenomPlayerHeldAi.Run(heldAi, State, this, this), savePrevious: true);
    }

    public void EndPlayerHold(ActorHit hit, uint actionState, int playerAnimation, FixedVector3 velocity)
    {
        GodotPlayer player = RequirePlayer();
        player.Combat.RestorePlayerAi();
        player.Combat.Hit(hit);
        player.Combat.State.ActionState = actionState;
        if (playerAnimation != 0) player.Combat.PlaySingleAnimation(unchecked((ushort)playerAnimation), 0, -1);
        player.Combat.State.Velocity = velocity;
        player.Controller.ApplyCombatState();
    }

    public void RestorePlayerAi() => RequirePlayer().Combat.RestorePlayerAi();
    public void HitPlayer(ActorHit hit) => RequirePlayer().Combat.Hit(hit);
    public void PlayPlayerSingleAnimation(int animation) =>
        RequirePlayer().Combat.PlaySingleAnimation(unchecked((ushort)animation), 0, -1);
    public void SetPlayerActionState(uint value)
    {
        GodotPlayer player = RequirePlayer();
        player.Combat.State.ActionState = value;
        player.Controller.ApplyCombatState();
    }
    public void SetPlayerPosition(FixedVector3 position)
    {
        GodotPlayer player = RequirePlayer();
        player.Combat.State.Position = position;
        player.Controller.ApplyCombatState();
    }
    public void SetPlayerVelocity(FixedVector3 velocity)
    {
        GodotPlayer player = RequirePlayer();
        player.Combat.State.Velocity = velocity;
        player.Controller.ApplyCombatState();
    }
    public void ApplyPlayerHeldFrame()
    {
        GodotPlayer player = RequirePlayer();
        if ((player.ActorState.ItemFlags & 4) != 0) player.Melee?.ApplyPlayerPose();
        else player.RefreshCombatTransform();
    }
    public void PlaySoundAt(int sound, FixedVector3 position) =>
        registry.Sounds?.PlayAt(unchecked((uint)sound), position, registry.SoundListener());
}
