namespace OpenSpidey.Core.Actors.Scorpion;

public static partial class ScorpionBehavior
{
    /// <summary>PC487740. Substate 0 falls through into the taunt. A spent hold replays the current frame, then loops the idle clip or returns to idle AI.</summary>
    public static void Gloat(ScorpionTargetState state, IScorpionBehaviorHost host, int elapsedTicks)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        ScorpionBrainState brain = state.Brain;
        ScorpionDamageState damage = brain.Damage;
        ScorpionState body = damage.Body;
        switch (body.Substate)
        {
            case 0:
                if ((brain.SignalFlags & 0x1000) == 0)
                    host.PlayPositionSound(0x80A7, damage.Actor.Body.Position, 0);
                body.Substate = unchecked(body.Substate + 1);
                goto case 1;
            case 1:
                damage.Actor.Neutralize(damage.Procedures);
                damage.SlideUpdates = 0;
                host.RunAnimation(14, 0, -1);
                body.Substate = unchecked(body.Substate + 1);
                break;
            case 2:
                if (body.Animation.Finished != 0)
                    host.CycleAnimation(unchecked((byte)body.IdleAnimations), 1);
                damage.SlideUpdates = RunTimer(damage.SlideUpdates, elapsedTicks);
                if (damage.SlideUpdates == 0)
                {
                    host.RunAnimation(body.Animation.ClipId, body.Animation.Frame, -1);
                    body.Substate = unchecked(body.Substate + 1);
                }
                break;
            case 3:
                if (body.Animation.Finished != 0)
                {
                    if (brain.GloatSuppressionUpdates != 0)
                        host.RunAnimation(unchecked((byte)body.IdleAnimations), 0, -1);
                    else
                    {
                        host.DetermineTarget();
                        body.State = 2;
                        body.Substate = 0;
                    }
                }
                break;
            default:
                host.SourceDiagnostic("Unknown substate!");
                break;
        }
    }
}
