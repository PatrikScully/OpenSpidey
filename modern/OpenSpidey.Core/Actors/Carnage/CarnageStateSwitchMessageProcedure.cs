using OpenSpidey.Core.Actors.Procedures;

namespace OpenSpidey.Core.Actors.Carnage;

/// <summary>Source persistent CAIProc_StateSwitchSendMessage (0x401E60) on CCarnage, retiring once 0x31C changes.</summary>
public sealed class CarnageStateSwitchMessageProcedure : IActorProcedure
{
    private readonly CarnageState state;
    private readonly int initialState;
    private readonly int message;
    private readonly Action<int> send;
    public int SourceType => 0x60601;
    public int Flags { get; set; }
    public Action? ExecuteNext { get; set; }

    public CarnageStateSwitchMessageProcedure(CarnageState state, int message, Action<int> send)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(send);
        this.state = state;
        initialState = state.AiState;
        this.message = message;
        this.send = send;
    }

    public void Execute(int elapsedTicks)
    {
        if (state.AiState != initialState)
        {
            send(message);
            Flags |= 1;
        }
        ExecuteNext?.Invoke();
    }
}
