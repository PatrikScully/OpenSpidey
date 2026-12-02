namespace OpenSpidey.Core.Player;

/// <summary>CPlayer field_554: the per-frame SpideyAI callback. Null means the default SpideyAI0 path.</summary>
public sealed class PlayerAiOverrideState
{
    public Action? Current { get; set; }
    public Action? Saved { get; set; }
    public bool HasSaved { get; set; }
}

/// <summary>Install and restore CPlayer field_554 without nesting unless requested.</summary>
public static class PlayerAiOverride
{
    /// <summary>Replace field_554. When <paramref name="saveIfUnset"/> is true, keep the previous callback once.</summary>
    public static void Set(PlayerAiOverrideState state, Action ai, bool saveIfUnset = true)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(ai);
        if (saveIfUnset && !state.HasSaved)
        {
            state.Saved = state.Current;
            state.HasSaved = true;
        }
        state.Current = ai;
    }

    /// <summary>Restore the saved field_554, or clear it back to SpideyAI0 when nothing was saved.</summary>
    public static void Restore(PlayerAiOverrideState state)
    {
        ArgumentNullException.ThrowIfNull(state);
        state.Current = state.HasSaved ? state.Saved : null;
        state.Saved = null;
        state.HasSaved = false;
    }
}
