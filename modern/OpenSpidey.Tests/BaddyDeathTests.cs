using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Scripting;

internal static class BaddyDeathTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(BaddyDeathTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.baddy-death.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int index = 0, pulses = 0, fades = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            int[] input = test.GetProperty("input").EnumerateArray().Select(value => value.GetInt32()).ToArray();
            long[] expected = test.GetProperty("expected").EnumerateArray().Select(value => value.GetInt64()).ToArray();
            var host = new Host(input);
            bool result = BaddyDeath.Die(host, input[0]);
            long[] actual =
            [
                result ? 1 : 0, host.BodyFlags, host.ItemFlags, host.ScriptState.DeathPulseSent ? 1 : 0, host.FadeCounter,
                host.TintColor, host.Transparency, host.Pulses, host.Pulses == 0 ? -1 : host.ScriptState.NodeId,
                host.ShadowDeletes, host.ShadowDeletes == 0 ? 0 : 1, host.HasShadow ? 1 : 0
            ];
            assert(actual.SequenceEqual(expected),
                $"Original PC CBaddy::Die case {index}: actual=[{string.Join(',', actual)}] expected=[{string.Join(',', expected)}].");
            pulses += host.Pulses; if (input[0] == 2) fades++;
            index++;
        }
        assert(index >= 50 && pulses > 0 && fades >= 8, "CBaddy::Die fixture covers stages 0-3, suppression, send-once, node 0xFFFF and the fade.");

        var script = new ActorScriptState { NodeId = 4 };
        int sent = 0;
        assert(BaddyDeath.SendDeathPulse(script, () => sent++) && !BaddyDeath.SendDeathPulse(script, () => sent++) && sent == 1,
            "The script fast-forward path and CBaddy::Die share one 0x211 send-once byte.");
        bool rejected = false;
        try { BaddyDeath.Die(new Host([4, 0x216, 0, 0, 0, 4, 0, 0, 0, 0]), 4); }
        catch (ArgumentOutOfRangeException) { rejected = true; }
        assert(rejected, "An unknown die stage stays explicit.");
    }

    private sealed class Host(int[] input) : IBaddyDeathHost
    {
        public ushort BodyFlags { get; set; } = (ushort)input[1];
        public ushort ItemFlags { get; set; } = (ushort)input[2];
        public uint DeathBehaviorFlags { get; } = (uint)input[3];
        public ActorScriptState ScriptState { get; } = new() { NodeId = (ushort)input[5], DeathPulseSent = input[4] != 0 };
        public int FadeCounter { get; set; } = input[6];
        public uint TintColor { get; set; } = (uint)input[7];
        public int Transparency { get; set; } = input[8];
        public bool HasShadow { get; private set; } = input[9] != 0;
        public int Pulses { get; private set; }
        public int ShadowDeletes { get; private set; }
        public void PulseLinks() => Pulses++;
        public void KillShadow()
        {
            if (!HasShadow) return;
            ShadowDeletes++; HasShadow = false;
        }
    }
}
