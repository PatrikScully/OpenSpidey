using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.Cops;

public interface ICopWebTugHost
{
    /// <summary>CBaddy::PathCheck (0x403310) with a hit point; 0x2A8 bit 0x2000 selects baddy collision.</summary>
    int PathCheckWithHit(FixedVector3 from, FixedVector3 to, int clearance, bool globalCollisionFlag, out FixedVector3 hit);
    bool AddPointToPath(FixedVector3 point, int argument);
    void Neutralize();
    /// <summary>new CAIProc_LookAt(this, 0, point, mask, rate, tolerance) (0x401180).</summary>
    void LookAtPoint(FixedVector3 point, uint completionMask, int rate, int tolerance);
    /// <summary>Mem_Delete of the old CCop 0x384 mpThrowPoints, then store the player's eight points.</summary>
    void ReplaceThrowPoints(IReadOnlyList<FixedVector3> points);
}

/// <summary>CCop::TugImpulse (0x429710), CCop::GetLaunched (0x4295D0) and CCop::WallHitCheck (0x4292C0).</summary>
public static class CopWebTug
{
    public static bool TugImpulse(CopState state, ActorProcedureState actor, FixedVector3 direction,
        IReadOnlyList<FixedVector3>? path, ICopWebTugHost host)
    {
        ArgumentNullException.ThrowIfNull(state); ArgumentNullException.ThrowIfNull(actor); ArgumentNullException.ThrowIfNull(host);
        actor.BehaviorFlags &= ~8u;
        if (path is not null)
        {
            state.State = 16; state.Substate = 0;
            host.ReplaceThrowPoints(path);
            return true;
        }
        int launched = GetLaunched(state, actor, direction, false, 80, host);
        if (launched == 0) return false;
        if (state.Health <= 50)
            actor.BehaviorFlags = launched == 1 ? actor.BehaviorFlags | 0x10u : actor.BehaviorFlags & ~0x10u;
        state.State = 14;
        state.CombatFlags |= 0x4000;
        state.Substate = 0;
        return true;
    }

    /// <summary>Returns the WallHitCheck code (1 clear, 2 short wall), or 0 when the launch is refused.</summary>
    public static int GetLaunched(CopState state, ActorProcedureState actor, FixedVector3 direction,
        bool keepFacing, int duration, ICopWebTugHost host)
    {
        FixedVector3 position = actor.Body.Position;
        FixedVector3 end = new(unchecked(position.X + (duration + 1) * direction.X), position.Y,
            unchecked(position.Z + (duration + 1) * direction.Z));
        int wall = WallHitCheck(state, actor, end, direction, duration, host);
        if (wall == 3) return 0;
        host.Neutralize();
        actor.Body.Velocity = direction with { Y = 0 };
        if (!keepFacing || wall == 2) host.LookAtPoint(end, 0, 80, 200);
        return wall;
    }

    public static int WallHitCheck(CopState state, ActorProcedureState actor, FixedVector3 end,
        FixedVector3 direction, int duration, ICopWebTugHost host)
    {
        FixedVector3 position = actor.Body.Position;
        int adjustedY = unchecked(position.Y + ((state.SurfaceClearance - 20) << 12));
        state.CombatFlags &= ~0x500u;
        int code = host.PathCheckWithHit(position with { Y = adjustedY }, end with { Y = adjustedY }, 55,
            (actor.BehaviorFlags & 0x2000) != 0, out FixedVector3 hit);
        if (code == 4) { state.ActionCounter = 0; return 3; }
        int result = 1;
        FixedVector3 destination = end;
        if (code == 2)
        {
            int x = Abs(unchecked(hit.X - position.X)), z = Abs(unchecked(hit.Z - position.Z));
            int divisor = Abs(x <= z ? direction.Z : direction.X);
            if (divisor == 0)
                throw new InvalidOperationException("CCop::WallHitCheck (0x4292C0) divides the wall distance by a zero tug speed component.");
            state.ActionCounter = (x <= z ? z : x) / divisor;
            if (state.ActionCounter <= duration) result = 2;
            else state.ActionCounter = duration;
            destination = new(unchecked(position.X + state.ActionCounter * direction.X), position.Y,
                unchecked(position.Z + state.ActionCounter * direction.Z));
            state.CombatFlags |= 0x400;
        }
        else
        {
            state.CombatFlags |= 0x100;
            state.ActionCounter = unchecked(duration - 1);
        }
        if (state.Health > 0)
        {
            if (host.AddPointToPath(position, 0) && host.AddPointToPath(destination, 0)) actor.BehaviorFlags &= ~0x10000000u;
            else state.Health = 0;
        }
        return result;
    }

    private static int Abs(int value) => value < 0 ? unchecked(-value) : value;
}
