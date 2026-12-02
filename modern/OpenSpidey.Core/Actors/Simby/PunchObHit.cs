using OpenSpidey.Core.Actors.Scripting;
using OpenSpidey.Core.Combat;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Simby;

/// <summary>Body, script latch and effect calls CPunchOb::Hit (0x4A74F0) needs beyond <see cref="PunchObState"/>.</summary>
public interface IPunchObHitHost
{
    ActorBodyMotion Body { get; }
    ushort ItemFlags { get; set; }
    /// <summary>CBaddy byte 0x211 and node 0xDE. Die(0) refuses node 0xFFFF; the PunchOb latch does not.</summary>
    ActorScriptState DeathScript { get; }
    /// <summary>Trig_SendPulse(Trig_GetLinksPointer(node)).</summary>
    void PulseLinks();
    /// <summary>Simby_SplattyExplosion (0x4A6D50).</summary>
    void SplattyExplosion(FixedVector3 position, FixedVector3 direction, int count);
}

/// <summary>CPunchOb::Hit (0x4A74F0).</summary>
public static class PunchObHit
{
    /// <summary>Returns the original non-zero result. Kind 7 with flag 2 writes the current health back into <paramref name="hit"/>.</summary>
    public static bool Apply(PunchObState state, IPunchObHitHost host, ref ActorHit hit)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        if (state.Health <= 0) return false;
        if ((hit.Flags & 2) != 0 && hit.AttackKind == 7)
            hit = hit with { Damage = unchecked((ushort)state.Health) };
        if ((hit.Flags & 4) == 0) return true;
        state.Health = unchecked((short)(state.Health - (short)hit.Damage));
        int count = 8;
        FixedVector3 direction = FixedAim.Velocity(4096, new(host.Body.Angles.X, host.Body.Angles.Y)) >> 12;
        if (state.Health <= 0)
        {
            count = 16;
            if (state.DeathPulseSent == 0)
            {
                state.DeathPulseSent = 1;
                host.PulseLinks();
            }
            BaddyDeath.Die(new Death(state, host), 0);
        }
        host.SplattyExplosion(host.Body.Position, direction, count);
        return true;
    }

    /// <summary>The SHitInfo CPunchOb::AI builds when input flag 1 is set, then Hit.</summary>
    public static bool FromInput(PunchObState state, IPunchObHitHost host, short health)
    {
        var hit = new ActorHit(4, 0, 0, unchecked((ushort)health), default);
        return Apply(state, host, ref hit);
    }

    private sealed class Death(PunchObState state, IPunchObHitHost host) : IBaddyDeathHost
    {
        public ushort BodyFlags
        {
            get => unchecked((ushort)state.BodyFlags);
            set => state.BodyFlags = value;
        }
        public ushort ItemFlags { get => host.ItemFlags; set => host.ItemFlags = value; }
        public uint DeathBehaviorFlags => state.CombatFlags;
        public ActorScriptState ScriptState => host.DeathScript;
        public uint TintColor { get; set; }
        public int Transparency { get; set; }
        public int FadeCounter { get; set; }
        public void PulseLinks() => host.PulseLinks();
        public void KillShadow() { }
    }
}
