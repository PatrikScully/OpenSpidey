using System.Text.Json;
using OpenSpidey.Core.Actors;
using OpenSpidey.Core.Actors.Cops;
using OpenSpidey.Core.Actors.Procedures;
using OpenSpidey.Core.Mathematics;

internal static class CopWebTugTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(CopWebTugTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.cop-web-tug.json")!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int index = 0, launched = 0, refused = 0, whipped = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            long[] i = test.GetProperty("input").EnumerateArray().Select(value => value.GetInt64()).ToArray();
            long[] expected = test.GetProperty("out").EnumerateArray().Select(value => value.GetInt64()).ToArray();
            long[][] expectedEvents = test.GetProperty("events").EnumerateArray()
                .Select(e => e.EnumerateArray().Select(value => value.GetInt64()).ToArray()).ToArray();
            var state = new CopState(5, 0x101, 0, 0)
            {
                SurfaceClearance = (short)i[8], Health = (short)i[9], CombatFlags = (uint)i[10], State = (int)i[12],
                Substate = (int)i[13], ActionCounter = (int)i[14]
            };
            var actor = new ActorProcedureState(new ActorBodyMotion
            {
                Position = new((int)i[0], (int)i[1], (int)i[2]), Velocity = new(-7, -8, -9)
            }) { BehaviorFlags = (uint)i[11] };
            var host = new Host((int)i[15], new((int)i[16], 123456, (int)i[17]), (int)i[18], i[7] != 0);
            bool result = CopWebTug.TugImpulse(state, actor, new((int)i[3], (int)i[4], (int)i[5]),
                i[6] != 0 ? new FixedVector3[8] : null, host);
            long[] actual =
            [
                result ? 1 : 0, state.State, state.Substate, state.CombatFlags, actor.BehaviorFlags, state.Health,
                state.ActionCounter, actor.Body.Velocity.X, actor.Body.Velocity.Y, actor.Body.Velocity.Z, host.Points
            ];
            bool events = host.Events.Count == expectedEvents.Length &&
                host.Events.Zip(expectedEvents).All(pair => pair.First.SequenceEqual(pair.Second));
            assert(actual.SequenceEqual(expected) && events,
                $"Original PC CCop::TugImpulse case {index}: actual=[{string.Join(',', actual)}] expected=[{string.Join(',', expected)}]; " +
                $"events=[{string.Join(' ', host.Events.Select(e => string.Join(',', e)))}] expected=[{string.Join(' ', expectedEvents.Select(e => string.Join(',', e)))}].");
            if (expected[1] == 14 && result) launched++;
            if (!result) refused++;
            if (expected[1] == 16) whipped++;
            index++;
        }
        assert(launched > 20 && refused > 5 && whipped > 0, "Cop web-tug fixture covers launch, refusal and the whip path.");
    }

    private sealed class Host(int code, FixedVector3 hit, int addMask, bool hadPoints) : ICopWebTugHost
    {
        private int adds;
        public List<long[]> Events { get; } = [];
        public int Points { get; private set; } = hadPoints ? 1 : 0;
        public int PathCheckWithHit(FixedVector3 from, FixedVector3 to, int clearance, bool globalCollisionFlag, out FixedVector3 hitPoint)
        {
            Events.Add([1, from.X, from.Y, from.Z, to.X, to.Y, to.Z, 1, clearance, globalCollisionFlag ? 1 : 0, code]);
            hitPoint = hit;
            return code;
        }
        public bool AddPointToPath(FixedVector3 point, int argument)
        {
            int result = (addMask >> adds++) & 1;
            Events.Add([2, point.X, point.Y, point.Z, argument, result]);
            return result != 0;
        }
        public void Neutralize() => Events.Add([3]);
        public void LookAtPoint(FixedVector3 point, uint completionMask, int rate, int tolerance)
        {
            Events.Add([4, 64]);
            Events.Add([5, 1, 0, point.X, point.Y, point.Z, completionMask, rate, tolerance]);
        }
        public void ReplaceThrowPoints(IReadOnlyList<FixedVector3> points)
        {
            if (points.Count != 8) throw new InvalidOperationException("Eight throw points.");
            if (Points != 0) Events.Add([6, 1]);
            Points = 2;
        }
    }
}
