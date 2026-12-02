using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Scripting;

namespace OpenSpidey.Game.Actors;

/// <summary>One scene actor's CBaddy fields for CBaddy::Die (0x404320); 0x211 is the actor's ActorScriptState byte.</summary>
public sealed class GodotBaddyDeathHost(GodotActorRegistry registry, GodotScriptActor actor) : IBaddyDeathHost
{
    public required Func<uint> GetBodyFlags { get; init; }
    public required Action<uint> SetBodyFlags { get; init; }
    public required Func<ushort> GetItemFlags { get; init; }
    public required Action<ushort> SetItemFlags { get; init; }
    /// <summary>The actor's CBaddy 0x2A8 copy.</summary>
    public required Func<uint> BehaviorFlags2A8 { get; init; }
    public Func<uint> GetTint { get; init; } = () => throw Fade();
    public Action<uint> SetTint { get; init; } = _ => throw Fade();
    public Func<int> GetTransparency { get; init; } = () => throw Fade();
    public Action<int> SetTransparency { get; init; } = _ => throw Fade();
    public Func<int> GetFadeCounter { get; init; } = () => throw Fade();
    public Action<int> SetFadeCounter { get; init; } = _ => throw Fade();
    public Action OnKillShadow { get; init; } = () => throw Fade();

    public ushort BodyFlags
    {
        get => unchecked((ushort)GetBodyFlags());
        set => SetBodyFlags((GetBodyFlags() & 0xFFFF0000u) | value);
    }
    public ushort ItemFlags { get => GetItemFlags(); set => SetItemFlags(value); }
    public uint DeathBehaviorFlags => BehaviorFlags2A8();
    public ActorScriptState ScriptState => actor.ScriptState;
    public uint TintColor { get => GetTint(); set => SetTint(value); }
    public int Transparency { get => GetTransparency(); set => SetTransparency(value); }
    public int FadeCounter { get => GetFadeCounter(); set => SetFadeCounter(value); }
    /// <summary>Trig_SendPulse over the actor's authored links, in file order.</summary>
    public void PulseLinks() { foreach (ushort link in actor.Definition.Links) registry.ReceivePulse(link); }
    public void KillShadow() => OnKillShadow();
    /// <summary>CBaddy::SendDeathPulse (0x4048B0) for brains that call it outside Die.</summary>
    public void SendDeathPulse() => BaddyDeath.SendDeathPulse(actor.ScriptState, PulseLinks);

    private static NotSupportedException Fade() =>
        new("CBaddy::Die stages 1/2 need the actor's source fade fields (0x24/0x30/0x1F8) and shadow owner.");
}
