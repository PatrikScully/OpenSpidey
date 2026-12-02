using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.LizMan;

public interface ILizManWebTugHost
{
    /// <summary>CBaddy::PathCheck (0x403310) with a hit point output.</summary>
    int PathCheckWithHit(FixedVector3 from, FixedVector3 to, int clearance, out FixedVector3 hit);
    bool AddPointToPath(FixedVector3 point, int argument);
    void Neutralize();
    /// <summary>new CAIProc_LookAt(this, 0, point, mask, rate, tolerance) (0x401180).</summary>
    void LookAtPoint(FixedVector3 point, uint completionMask, int rate, int tolerance);
    /// <summary>Mem_Delete of CLizMan 0x388 mpThrowPoints, then store the player's eight points.</summary>
    void ReplaceThrowPoints(IReadOnlyList<FixedVector3> points);
}

/// <summary>CLizMan::TugImpulse (0x44B4F0), GetLaunched (0x44B3B0) and WallHitCheck (0x44B200).</summary>
public static class LizManWebTug
{
    public static bool TugImpulse(LizManState state, ActorProcedureState actor, FixedVector3 direction,
        IReadOnlyList<FixedVector3>? path, ILizManWebTugHost host)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(actor);
        ArgumentNullException.ThrowIfNull(host);
        state.CombatFlags &= ~8u;
        actor.BehaviorFlags = state.CombatFlags;
        if (path is not null)
        {
            state.State = 12;
            state.Substate = 0;
            host.ReplaceThrowPoints(path);
            state.Health = unchecked((short)(state.Health - 50));
            return true;
        }
        int launched = GetLaunched(state, actor, direction, false, 80, host);
        if (launched == 0) return false;
        state.Health = unchecked((short)(state.Health - 50));
        if (state.Health <= 0)
        {
            state.CombatFlags = launched == 1
                ? state.CombatFlags | 0x10u
                : state.CombatFlags & ~0x10u;
            actor.BehaviorFlags = state.CombatFlags;
        }
        state.State = 10;
        state.Substate = 0;
        return true;
    }

    /// <summary>Returns WallHitCheck code (1 clear, 2 short wall), or 0 when refused.</summary>
    public static int GetLaunched(LizManState state, ActorProcedureState actor, FixedVector3 direction,
        bool keepFacing, int duration, ILizManWebTugHost host)
    {
        FixedVector3 position = actor.Body.Position;
        FixedVector3 end = new(unchecked(position.X + (duration + 1) * direction.X), position.Y,
            unchecked(position.Z + (duration + 1) * direction.Z));
        int wall = WallHitCheck(state, actor, end, direction, duration, host);
        if (wall == 3) return 0;
        host.Neutralize();
        actor.Body.Velocity = direction with { Y = 0 };
        actor.Body.LinearDamping = new(31, 31, 31);
        if (!keepFacing || wall == 2) host.LookAtPoint(end, 0, 80, 200);
        return wall;
    }

    public static int WallHitCheck(LizManState state, ActorProcedureState actor, FixedVector3 end,
        FixedVector3 direction, int duration, ILizManWebTugHost host)
    {
        FixedVector3 position = actor.Body.Position;
        int code = host.PathCheckWithHit(position, end, 55, out FixedVector3 hit);
        if (code == 4)
        {
            state.Field1F8 = 0;
            return 3;
        }
        int result = 1;
        FixedVector3 destination = end;
        if (code == 2)
        {
            int x = Abs(unchecked(hit.X - position.X)), z = Abs(unchecked(hit.Z - position.Z));
            int divisor = Abs(x <= z ? direction.Z : direction.X);
            if (divisor == 0)
                throw new InvalidOperationException("CLizMan::WallHitCheck (0x44B200) divides the wall distance by a zero tug speed component.");
            int steps = (x <= z ? z : x) / divisor;
            state.Field1F8 = steps;
            if (steps >= 2) state.Field1F8 = unchecked(steps - 2);
            if (state.Field1F8 <= duration) result = 2;
            else state.Field1F8 = duration;
            destination = new(unchecked(position.X + state.Field1F8 * direction.X), position.Y,
                unchecked(position.Z + state.Field1F8 * direction.Z));
            if (state.Health > 0)
            {
                if (host.AddPointToPath(position, 0) && host.AddPointToPath(destination, 0))
                {
                    state.CombatFlags &= ~0x10000000u;
                    actor.BehaviorFlags = state.CombatFlags;
                }
                else state.Health = 0;
            }
            return result;
        }

        state.Field1F8 = 666;
        if (state.Health <= 0) return result;
        if (host.AddPointToPath(position, 0) && host.AddPointToPath(end, 0))
        {
            state.CombatFlags &= ~0x10000000u;
            actor.BehaviorFlags = state.CombatFlags;
            return result;
        }
        state.Health = 0;
        return 1;
    }

    private static int Abs(int value) => value < 0 ? unchecked(-value) : value;
}
