using OpenSpidey.Core.Actors.Scripting;

namespace OpenSpidey.Core.Actors;

/// <summary>Fields of one CBaddy that CBaddy::Die (0x404320) reads and writes.</summary>
public interface IBaddyDeathHost
{
    /// <summary>CBody 0x46; bit 0x40 is IsDead (0x460700).</summary>
    ushort BodyFlags { get; set; }
    /// <summary>CItem 0x04.</summary>
    ushort ItemFlags { get; set; }
    /// <summary>CBaddy 0x2A8; bit 0x4000 suppresses the death pulse.</summary>
    uint DeathBehaviorFlags { get; }
    /// <summary>CBaddy 0x211 and node 0xDE.</summary>
    ActorScriptState ScriptState { get; }
    /// <summary>CItem 0x24.</summary>
    uint TintColor { get; set; }
    /// <summary>CItem 0x30.</summary>
    int Transparency { get; set; }
    /// <summary>CBaddy 0x1F8.</summary>
    int FadeCounter { get; set; }
    /// <summary>Trig_SendPulse(Trig_GetLinksPointer(node)).</summary>
    void PulseLinks();
    /// <summary>CSuper::KillShadow (0x460570) after it cleared BodyFlags bit 8.</summary>
    void KillShadow();
}

/// <summary>CBaddy::Die (0x404320) with its inlined CBaddy::SendDeathPulse (0x4048B0).</summary>
public static class BaddyDeath
{
    /// <summary>Byte 0x211 sends once and node 0xFFFF has no links.</summary>
    public static bool SendDeathPulse(ActorScriptState script, Action pulseLinks)
    {
        ArgumentNullException.ThrowIfNull(script); ArgumentNullException.ThrowIfNull(pulseLinks);
        if (!script.TryMarkDeathPulseSent()) return false;
        pulseLinks();
        return true;
    }

    /// <summary>Returns the original's result: 1 only when the stage-2 fade has run out.</summary>
    public static bool Die(IBaddyDeathHost host, int stage)
    {
        ArgumentNullException.ThrowIfNull(host);
        if ((host.BodyFlags & 0x40) != 0) return false;
        switch (stage)
        {
            case 0:
                if ((host.DeathBehaviorFlags & 0x4000) == 0) SendDeathPulse(host.ScriptState, host.PulseLinks);
                goto case 3;
            case 3:
                host.BodyFlags |= 0x40;
                host.ItemFlags |= 1;
                return false;
            case 1:
                if ((host.DeathBehaviorFlags & 0x4000) == 0) SendDeathPulse(host.ScriptState, host.PulseLinks);
                host.ItemFlags |= 0x800;
                host.Transparency = 128;
                host.BodyFlags = unchecked((ushort)(host.BodyFlags & ~8));
                host.KillShadow();
                host.ItemFlags |= 0x400;
                host.TintColor = 0x404040;
                host.FadeCounter = 0;
                return false;
            case 2:
            {
                int previous = host.FadeCounter;
                host.FadeCounter = unchecked(previous + 1);
                if (previous >= 40) return true;
                int brightness = unchecked(6553 * (40 - host.FadeCounter)) >> 12;
                host.TintColor = unchecked((uint)(brightness | ((brightness | (brightness << 8)) << 8)));
                return false;
            }
            default: throw new ArgumentOutOfRangeException(nameof(stage), stage, "Unknown die state.");
        }
    }
}
