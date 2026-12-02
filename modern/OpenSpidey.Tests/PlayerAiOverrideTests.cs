using OpenSpidey.Core.Player;

/// <summary>CPlayer field_554 install/restore used by Mysterio/Simby/SuperOck/Venom hold leaves.</summary>
internal static class PlayerAiOverrideTests
{
    public static void Run(Action<bool, string> assert)
    {
        var state = new PlayerAiOverrideState();
        int calls = 0;
        void First() => calls += 1;
        void Second() => calls += 10;

        PlayerAiOverride.Set(state, First);
        assert(state.Current == First && state.HasSaved && state.Saved is null,
            "First install saves the previous null SpideyAI0 slot.");
        state.Current!();
        assert(calls == 1, "Installed field_554 runs.");

        PlayerAiOverride.Set(state, Second, saveIfUnset: true);
        assert(state.Current == Second && state.HasSaved && state.Saved is null,
            "A second install with saveIfUnset does not overwrite an already-saved slot.");
        state.Current!();
        assert(calls == 11, "The latest field_554 replaces the previous callback.");

        PlayerAiOverride.Restore(state);
        assert(state.Current is null && !state.HasSaved && state.Saved is null,
            "Restore clears back to SpideyAI0 when the saved slot was null.");

        PlayerAiOverride.Set(state, First);
        PlayerAiOverride.Set(state, Second, saveIfUnset: false);
        assert(state.Current == Second && state.HasSaved && state.Saved is null,
            "saveIfUnset false still keeps the first saved null without nesting Second over First.");
        PlayerAiOverride.Restore(state);

        var held = new HeldHost();
        PlayerBossHeldAi.ThrownByMysterio(held);
        assert((held.ItemFlags & 0x800) == 0 && held.Played == 151 && held.Posed && held.Shadowed,
            "ThrownByMysterio clears item 0x800, replays clip 151 when finished, poses and updates the ground shadow.");

        held = new HeldHost { Finished = false, ItemFlags = 0x800 };
        PlayerBossHeldAi.ThrownByMysterio(held);
        assert((held.ItemFlags & 0x800) == 0 && held.Played == 0,
            "ThrownByMysterio does not restart clip 151 while the current animation is still playing.");
    }

    private sealed class HeldHost : IPlayerBossHeldAiHost
    {
        public ushort ItemFlags { get; set; } = 0x800;
        public bool Finished { get; set; } = true;
        public bool AnimationFinished => Finished;
        public int Played { get; private set; }
        public bool Posed { get; private set; }
        public bool Shadowed { get; private set; }
        public void PlaySingleAnimation(ushort animation) => Played = animation;
        public void ApplyHeldPoseOrTransform() => Posed = true;
        public void UpdateHeldGroundShadow() => Shadowed = true;
    }
}
