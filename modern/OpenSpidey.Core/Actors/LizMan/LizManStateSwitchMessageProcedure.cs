using OpenSpidey.Core.Actors.Procedures;

namespace OpenSpidey.Core.Actors.LizMan;

/// <summary>Source persistent CAIProc_StateSwitchSendMessage (0x401E60), retiring after a changed AI state.</summary>
public sealed class LizManStateSwitchMessageProcedure(LizManState state, int message, Action<int> send) : IActorProcedure
{
    private readonly int initialState = state.State;
    public int SourceType => 0x60601;
    public int Flags { get; set; }
    public Action? ExecuteNext { get; set; }

    public void Execute(int elapsedTicks)
    {
        if (state.State != initialState)
        {
            send(message);
            Flags |= 1;
        }
        ExecuteNext?.Invoke();
    }
}
