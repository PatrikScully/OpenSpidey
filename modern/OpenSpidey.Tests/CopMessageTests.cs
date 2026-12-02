using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Cops;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Actors.Thugs;
using OpenSpidey.Core.Mathematics;

internal static class CopMessageTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(CopMessageTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.cop-messages.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        string[] fields = document.RootElement.GetProperty("fields").EnumerateArray().Select(value => value.GetString()!).ToArray();
        int index = 0, ran = 0, paths = 0;
        foreach (JsonElement test in document.RootElement.GetProperty("cases").EnumerateArray())
        {
            long[] values = test.GetProperty("input").EnumerateArray().Select(value => value.GetInt64()).ToArray();
            int I(string name) => (int)values[Array.IndexOf(fields, name)];
            long[] expected = test.GetProperty("out").EnumerateArray().Select(value => value.GetInt64()).ToArray();
            long[][] expectedEvents = test.GetProperty("events").EnumerateArray()
                .Select(e => e.EnumerateArray().Select(value => value.GetInt64()).ToArray()).ToArray();

            var state = new CopState(9, 0x101, 0, 0)
            {
                State = I("state"), Substate = I("substate"), ActionCounter = I("counter"), CombatFlags = (uint)I("combat"),
                AlertTicks = I("alert"), YankOscillationTicks = I("yank")
            };
            state.SetCopType(I("type"));
            var other = new CopState(10, 0x101, 0, 0);
            var actor = new ActorProcedureState(new ActorBodyMotion
            {
                Position = new(I("x"), I("y"), I("z")), Angles = new(unchecked((short)I("pitch")), 0, 0)
            }) { BehaviorFlags = (uint)I("behavior") };
            var procedures = new ActorProcedureList();
            var combat = new CopCombatCoordinator(new ThugCombatCoordinator()) { FightOwner = I("copList") != 0 ? state : other };
            var messages = new ThugMessageQueue();
            var message = new ThugMessage(I("code"), I("hasSender") != 0 ? "sender" : null)
            { Age = I("age"), Vector0 = new(I("vx"), -4096, I("vz")) };
            messages.Enqueue(message);
            var host = new Host(actor, values, fields);
            CopMessageProcessor.Process(state, actor, procedures, combat, messages, host);
            if (procedures.Count != 0) { host.Events.Add([3, 40]); host.Events.Add([4, 1, 15]); }
            host.Events.Add([7, 0, 0]);
            long[] actual =
            [
                state.State, state.Substate, state.ActionCounter, state.CombatFlags, actor.BehaviorFlags, host.RouteFlags,
                state.AlertTicks, host.ItemFlags, actor.Body.Position.X, actor.Body.Position.Y, actor.Body.Position.Z,
                actor.Body.Angles.X, state.YankOscillationTicks, host.HasJoints ? 1 : 0, host.Roll(1), host.Roll(3), host.Roll(7),
                message.Age, message.Flags, ReferenceEquals(combat.FightOwner, state) ? 1 : combat.FightOwner is null ? 0 : 2
            ];
            bool events = host.Events.Count == expectedEvents.Length &&
                host.Events.Zip(expectedEvents).All(pair => pair.First.SequenceEqual(pair.Second));
            assert(actual.SequenceEqual(expected) && events,
                $"Original PC CCop::ProcessMessages case {index} (code {I("code")}): actual=[{string.Join(',', actual)}] " +
                $"expected=[{string.Join(',', expected)}]; events=[{string.Join(' ', host.Events.Select(e => string.Join(',', e)))}] " +
                $"expected=[{string.Join(' ', expectedEvents.Select(e => string.Join(',', e)))}].");
            if (state.State == 2 && I("state") != 2) ran++;
            paths += host.Events.Count(e => e[0] == 8);
            index++;
        }
        assert(index >= 200 && ran > 0 && paths > 20, "Cop message fixture covers every handled code and RunToWhereTheActionIs paths.");
    }

    private sealed class Host(ActorProcedureState actor, long[] values, string[] fields) : ICopMessageHost
    {
        private int I(string name) => (int)values[Array.IndexOf(fields, name)];
        private readonly short[] rolls = new short[16];
        private int pathCalls, addCalls;
        private bool joints = Init(values, fields);
        private static bool Init(long[] values, string[] fields) => values[Array.IndexOf(fields, "hasJoints")] != 0;
        public List<long[]> Events { get; } = [];
        public ushort ItemFlags { get; set; } = (ushort)values[Array.IndexOf(fields, "itemFlags")];
        public uint RouteFlags { get; set; } = (uint)values[Array.IndexOf(fields, "route")];
        public FixedVector3 PlayerPosition => new(I("playerX"), -8192, I("playerZ"));
        public int PlayerUnavailableFlag => I("unavailable");
        public bool HasJoints => joints;
        public short Roll(int index) => Seeded()[index];
        private bool seeded;
        private short[] Seeded()
        {
            if (seeded) return rolls;
            seeded = true;
            rolls[1] = (short)I("roll1"); rolls[3] = (short)I("roll3"); rolls[7] = (short)I("roll7");
            return rolls;
        }
        public void Neutralize() => Events.Add([1]);
        public void PlayPositionSound(ushort sound, FixedVector3 position, int pitch) =>
            Events.Add([2, sound, position.X, position.Y, position.Z, pitch]);
        public void SendSelfMessage(int code) => throw new InvalidOperationException("The procedure only sends on a later update.");
        public bool TryGetMessageSenderPosition(ThugMessage message, out FixedVector3 position)
        {
            position = new(I("senderX"), -12288, I("senderZ"));
            return message.SenderHandle is not null;
        }
        public void ApplyFallPose(bool police)
        {
            Events.Add([6, police ? 0x549264 : 0x549344, joints ? 0 : 1]);
            joints = true;
        }
        public short GetJointRoll(int index) => joints ? Seeded()[index] : throw new InvalidOperationException("Null 0x188.");
        public void SetJointRoll(int index, short roll)
        {
            if (!joints) throw new InvalidOperationException("Null 0x188.");
            Seeded()[index] = roll;
        }
        public void BurstTrapWeb() { if (I("trap") != 0) Events.Add([5, 1]); }
        public void BurstTugWeb() { if (I("tug") != 0) Events.Add([5, 2]); }
        public void ClearLaser() { if (I("laser") != 0) Events.Add([10, 1]); }
        public ActorPathCheckResult CheckMessagePath(FixedVector3 from, FixedVector3 to, bool wantHitPoint, int clearance, FixedVector3 initialHit)
        {
            int code = ((I("pathMask") >> pathCalls++) & 1) != 0 ? I("pathCode") : 0;
            Events.Add([8, from.X, from.Y, from.Z, to.X, to.Y, to.Z, wantHitPoint ? 1 : 0, wantHitPoint ? initialHit.X : 0,
                wantHitPoint ? initialHit.Z : 0, clearance, (actor.BehaviorFlags & 0x2000) != 0 ? 1 : 0, code]);
            return new(code, wantHitPoint && code != 0 ? new(I("hitX"), 777, I("hitZ")) : initialHit);
        }
        public bool AddPointToPath(FixedVector3 point, int argument)
        {
            int result = (I("addMask") >> addCalls++) & 1;
            Events.Add([9, point.X, point.Y, point.Z, argument, result]);
            return result != 0;
        }
    }
}
