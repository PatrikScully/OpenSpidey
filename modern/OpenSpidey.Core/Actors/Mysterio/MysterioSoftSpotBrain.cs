using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Combat;

namespace OpenSpidey.Core.Actors.Mysterio;

public interface IMysterioSoftSpotHost
{
    ThugMessageQueue Messages { get; }
    /// <summary>CBody 0x80.</summary>
    int ElapsedTicks { get; }
    int Difficulty { get; }
    int Random(int bound);
    /// <summary>CItem::InitItem("softspot") or InitItem("softeyes") (0x460020).</summary>
    void InitializeModel(string name);
    /// <summary>M3d_BuildTransform (0x475F50).</summary>
    void BuildTransform();
    /// <summary>new CDamagedSoftSpotEffect(this, 120) with its CSmokeGenerator (0x412A30).</summary>
    void CreateDamageEffect();
    /// <summary>CBaddy::Die(0) (0x404320).</summary>
    void Die();
}

/// <summary>CSoftSpot constructor (0x45F700), AI (0x45FC10), Hit (0x45F940) and destructor slot clear (0x45F8C0).</summary>
public sealed class MysterioSoftSpotBrain(MysterioSoftSpotState spot, IMysterioSoftSpotHost host)
{
    public static void Construct(MysterioSoftSpotState spot, IMysterioSoftSpotHost host)
    {
        ArgumentNullException.ThrowIfNull(spot); ArgumentNullException.ThrowIfNull(host);
        host.InitializeModel(spot.ModelName);
        if (spot.Index < 6)
        {
            spot.ItemFlags |= 0x400;
            uint grey = unchecked((uint)(host.Random(110) + 20));
            spot.Colour = grey | ((grey | (grey << 8)) << 8);
            spot.PulseStep = host.Random(3) + 4;
            spot.Pulse = 100;
            spot.Field194 = 12;
        }
        else if (spot.Index == 10) spot.ItemFlags |= 1;
        spot.MinorRadius = 150;
        if (spot.Index == 10)
        {
            spot.BodyFlags &= ~0x10u;
            spot.MinorRadius = 0;
        }
        else spot.BodyFlags |= 0x10;
        if (host.Difficulty != 0) spot.BehaviorFlags |= 0x10000;
        spot.BehaviorFlags |= 0x200;
    }

    /// <summary>CSoftSpot::AI (0x45FC10).</summary>
    public void Advance()
    {
        if (spot.Index < 6)
        {
            int step = spot.PulseStep;
            int pulse = unchecked(step * host.ElapsedTicks + spot.Pulse);
            spot.Pulse = pulse;
            if (step <= 0)
            {
                if (pulse < 20)
                {
                    spot.PulseStep = host.Random(3) + 4;
                    spot.Pulse = 20;
                }
            }
            else if (pulse > 130)
            {
                spot.PulseStep = -step;
                spot.Pulse = 130;
            }
            int health = spot.Health;
            spot.Colour = unchecked((uint)(spot.Pulse | (((40 * health * ((40 * spot.Pulse * health) >> 12)) >> 12) << 8)));
        }
        if (host.Messages.Head is not null)
        {
            for (ThugMessage? message = host.Messages.Head; message is not null; message = message.Next)
            {
                if (message.Code == 5) Hit(new ActorHit(4, 0, 0, 100, default));
                message.Flags |= 1;
            }
            host.Messages.Cleanup();
        }
        host.BuildTransform();
    }

    /// <summary>CSoftSpot::Hit (0x45F940): damage moves from the spot to the owner's health and pool; always returns 0.</summary>
    public int Hit(ActorHit hit)
    {
        if ((hit.Flags & 4) == 0) return 0;
        MysterioState owner = spot.Owner ??
            throw new InvalidOperationException("CSoftSpot::Hit: Fire Matt after kicking him decidedly in the nutsack (no owner).");
        int divisor = spot.Index < 8 ? 600 : 390;
        if (spot.Health > hit.Damage)
        {
            owner.SoftSpotHealth = unchecked(owner.SoftSpotHealth - hit.Damage);
            owner.Health = unchecked((short)(owner.Health + -10000 * hit.Damage / divisor));
        }
        else
        {
            owner.SoftSpotHealth = unchecked(owner.SoftSpotHealth - spot.Health);
            owner.Health = unchecked((short)(owner.Health + -10000 * spot.Health / divisor));
            owner.Field35C = 60;
        }
        spot.Health = unchecked((short)(spot.Health - hit.Damage));
        owner.Field328 = 15;
        if (spot.Index < 6)
        {
            if (spot.Health <= 50) spot.Field194 = 6;
            else if (spot.Health < 100) spot.Field194 = 10;
        }
        if (spot.Health > 0)
        {
            host.CreateDamageEffect();
            return 0;
        }
        if ((owner.Flags218 & 4) != 0)
        {
            int remaining = 0;
            for (int slot = MysterioState.EyeSoftSpotFirst; slot < MysterioState.SoftSpotSlots; slot++)
                if (slot != spot.Index && owner.SoftSpots[slot] is not null) remaining++;
            if (remaining == 0)
            {
                owner.Field328 = 500;
                owner.Flags218 |= 0x40;
            }
        }
        host.Die();
        return 0;
    }

    /// <summary>~CSoftSpot (0x45F8C0): clears the owner's slot by index, not by the link-order slot it was stored in.</summary>
    public static void Destroy(MysterioSoftSpotState spot)
    {
        ArgumentNullException.ThrowIfNull(spot);
        if (spot.Owner is { } owner && (uint)spot.Index < MysterioState.SoftSpotSlots) owner.SoftSpots[spot.Index] = null;
    }
}
